# Read-only USB sampling. Never record arbitrary serial text or station data.
param(
    [Parameter(Mandatory)][string]$Port,
    [ValidateRange(1,86400)][int]$Seconds = 3600
)
$ErrorActionPreference = 'Stop'
$serial = [IO.Ports.SerialPort]::new($Port,115200)
$serial.ReadTimeout = 1000
$serial.WriteTimeout = 1500
$clock = [Diagnostics.Stopwatch]::new()
$dir = Join-Path $PSScriptRoot '..\captures\raw'
[IO.Directory]::CreateDirectory($dir) | Out-Null
$path = Join-Path $dir ("memory-" + [guid]::NewGuid() + ".csv")
$log = [IO.StreamWriter]::new($path,$false,[Text.Encoding]::ASCII)
$log.AutoFlush = $true
function Read-MeasurementLine {
    try { $line = $serial.ReadLine().Trim() }
    catch [TimeoutException] { return '' }
    $ms = $clock.ElapsedMilliseconds
    if ($line -match 'TIMING.*progress elapsed=(\d+) rx_low=(\d+)') {
        $log.WriteLine("$ms,progress,$($Matches[1]),$($Matches[2])")
    } elseif ($line -match 'TIMING.*(http_done|http_failed|stream_failed|slim_failed|slim_rx_idle|loop_gap) ms=(\d+)') {
        $log.WriteLine("$ms,$($Matches[1]),$($Matches[2])")
    } elseif ($line -match 'Logitech client disconnected \((BYE!|socket closed|send failed|Protokollfehler|rx timeout)\)') {
        $log.WriteLine("$ms,player_disconnected,$($Matches[1])")
    } elseif ($line -match 'STA disconnected reason (\d+)') {
        $log.WriteLine("$ms,wifi_disconnected,$($Matches[1])")
    } elseif ($line -match 'DSCO reason=(\d+)') {
        $log.WriteLine("$ms,stream_disconnected,$($Matches[1])")
    } elseif ($line -match 'TX-Pause (\d+) ms, Puffer=(\d+) errno=(-?\d+)') {
        $log.WriteLine("$ms,proxy_stall,$($Matches[1]),$($Matches[2]),$($Matches[3])")
    } elseif ($line -match 'CometD streaming client disconnected') {
        $log.WriteLine("$ms,comet_disconnected")
    } elseif ($line -match 'Discovery requests: (\d+).*disconnects: (\d+).*HTTP requests: (\d+)') {
        $log.WriteLine("$ms,session,$($Matches[1]),$($Matches[2]),$($Matches[3])")
    }
    return $line
}
function Read-Metric([string]$query,[string]$pattern) {
    $serial.WriteLine($query)
    $start = $clock.ElapsedMilliseconds
    do {
        $value = Read-MeasurementLine
        if ($value -cmatch $pattern) { return $value }
    } while ($clock.ElapsedMilliseconds - $start -lt 5000)
    throw "Timeout $query"
}
try {
    $serial.Open()
    Start-Sleep -Milliseconds 300
    $serial.DiscardInBuffer()
    $clock.Start()
    Write-Output ([IO.Path]::GetFileName($path))
    $log.WriteLine('ms,event,uptime,connected,state,free,minFree,largest,stack,reserve,peak,used,capacity,rx,tx,reconnects')
    $failures = 0
    do {
        try {
            $values = @(
                Read-Metric 'SYST:UPT?' '^\d+$'
                Read-Metric 'PLAY:CONN?' '^[01]$'
                Read-Metric 'PLAY:STAT?' '^(IDLE|START_SENT|RESOLVING|CONNECTING|BUFFERING|PLAYING|RECONNECTING|STOPPED|ERROR|FAILED)$'
                Read-Metric 'SYST:HEAP?' '^\d+,\d+,\d+$'
                Read-Metric 'SYST:STACK?' '^\d+,\d+,\d+$'
                Read-Metric 'PLAY:BUF?' '^\d+,\d+$'
                Read-Metric 'PLAY:RX?' '^\d+$'
                Read-Metric 'PLAY:TX?' '^\d+$'
                Read-Metric 'PLAY:RECON?' '^\d+$'
            )
            $ms = $clock.ElapsedMilliseconds
            $log.WriteLine("$ms,sample," + ($values -join ','))
            $failures = 0
        } catch {
            if ($_.Exception.Message -notlike 'Timeout *') { throw }
            $ms = $clock.ElapsedMilliseconds
            $log.WriteLine("$ms,timeout")
            $failures++
            if ($failures -ge 3) { throw }
            $serial.DiscardInBuffer()
        }
        if ($ms -ge $Seconds * 1000) { break }
        while ($clock.ElapsedMilliseconds -lt $ms + 15000) { $null = Read-MeasurementLine }
    } while ($true)
} finally {
    $serial.Dispose()
    $log.Dispose()
}
