# Passive USB monitoring. Keep only allowlisted event labels and numbers.
param([string]$Port='COM5')
$ErrorActionPreference='Stop'
$root=Join-Path $PSScriptRoot '..\captures\raw'
[void][IO.Directory]::CreateDirectory($root)
$stop=Join-Path $root "stop-radio-$Port-$PID.flag"
$serial=[IO.Ports.SerialPort]::new($Port,115200)
$serial.ReadTimeout=800
$serial.ReadBufferSize=32768
$day=''
$writer=$null
function Write-RadioSample($event,$deviceMs='',$values='') {
    $time=[DateTimeOffset]::Now
    $today=$time.ToString('yyyyMMdd')
    if($script:day -ne $today) {
        if($script:writer){$script:writer.Dispose()}
        $file=Join-Path $root "radio-$Port-$today-timing.csv"
        $empty=!(Test-Path -LiteralPath $file) -or (Get-Item -LiteralPath $file).Length -eq 0
        $script:writer=[IO.StreamWriter]::new($file,$true,[Text.Encoding]::UTF8)
        $script:writer.AutoFlush=$true
        if($empty){$script:writer.WriteLine('local_time,device_ms,event,metrics')}
        $script:day=$today
    }
    $script:writer.WriteLine($time.ToString('o')+",$deviceMs,$event,$values")
}
function Read-RadioLogLine([string]$line) {
    if($line -notmatch '^\[(\d+)\] \[(SYSTEM|TCP|WIFI|SLIMPROTO|PLAY|BOOT|HTTP|PROXY|TIMING)\] (.*)$'){return}
    $ms=$Matches[1]
    $tag=$Matches[2]
    $message=$Matches[3]
    switch -Regex ("$tag $message") {
        '^TIMING progress elapsed=(\d+) rx_low=(\d+)$' {
            Write-RadioSample 'progress' $ms "elapsed=$($Matches[1]) rx_low=$($Matches[2])"
        }
        '^TIMING (loop_gap|slim_handler|slim_drain|slim_failed|slim_rx_idle|http_done|http_failed|stream_drain|stream_failed) ms=(\d+)$' {
            Write-RadioSample $Matches[1] $ms "ms=$($Matches[2])"
        }
        '^PLAY Resume after HELO' {Write-RadioSample 'resume_attempt' $ms}
        '^SYSTEM Free heap: (\d+) bytes, min: (\d+) bytes \| WLAN (connected|down) RSSI (-?\d+) dBm' {
            Write-RadioSample 'health' $ms "heap=$($Matches[1]) min=$($Matches[2]) wifi=$($Matches[3]) rssi=$($Matches[4])"
            if($null -ne $script:prevMs){
                $gap=[long]$ms-$script:prevMs
                if($gap -gt 5500){Write-RadioSample 'status_gap' $ms "interval_ms=$gap"}
            }
            $script:prevMs=[long]$ms
        }
        '^SYSTEM Discovery requests: (\d+) \| SlimProto RX/TX frames: (\d+)/(\d+), disconnects: (\d+) \| HTTP requests: (\d+)' {
            Write-RadioSample 'frames' $ms "discovery=$($Matches[1]) rx=$($Matches[2]) tx=$($Matches[3]) disconnects=$($Matches[4]) http=$($Matches[5])"
        }
        '^SYSTEM Playback: ([A-Z_]{1,24}) \|' {
            $state=$Matches[1]
            $fault=if($message.EndsWith(' | Fehler: -')){'none'}elseif($message.EndsWith(' | Fehler: Player-Verbindung verloren')){'player_lost'}else{'other'}
            Write-RadioSample 'playback' $ms "state=$state last_error=$fault"
        }
        '^TCP Logitech client connected from' {Write-RadioSample 'player_connected' $ms}
        '^TCP Schreiben an Radio unvollstaendig \((\d+)/(\d+) bytes\)' {
            Write-RadioSample 'slim_write_short' $ms "sent=$($Matches[1]) expected=$($Matches[2])"
        }
        '^HTTP CometD streaming client disconnected' {Write-RadioSample 'comet_disconnected' $ms}
        '^HTTP CometD streaming-Verbindung geschlossen' {Write-RadioSample 'comet_closed' $ms}
        '^HTTP CometD streaming-Verbindung aktiv' {Write-RadioSample 'comet_open' $ms}
        '^HTTP CometD /slim/(request|subscribe) command=' {Write-RadioSample 'comet_command' $ms "type=$($Matches[1])"}
        '^HTTP client timeout' {Write-RadioSample 'http_idle_timeout' $ms}
        '^HTTP .*Speicher knapp' {Write-RadioSample 'http_low_memory' $ms}
        '^PROXY TX-Pause (\d+) ms, Puffer=(\d+) errno=(-?\d+)' {
            Write-RadioSample 'proxy_stall' $ms "pause_ms=$($Matches[1]) buffer=$($Matches[2]) errno=$($Matches[3])"
        }
        '^PROXY Radio hat Proxy-Verbindung geschlossen' {Write-RadioSample 'proxy_closed' $ms}
        '^SLIMPROTO STAT (STMs|STMu|STMn|STMf|STMp|STMr|STMd) ' {Write-RadioSample 'player_stat' $ms "code=$($Matches[1])"}
        '^TCP Logitech client disconnected' {
            $reason=switch -Regex ($message) {
                '\(BYE!\)' {'bye'}
                '\(Verbindung vom Radio geschlossen\)' {'socket_closed'}
                '\(socket closed\)' {'socket_closed'}
                '\(send failed\)' {'send_failed'}
                '\(rx timeout\)' {'rx_timeout'}
                '\(Protokollfehler\)' {'protocol_error'}
                default {'unknown'}
            }
            Write-RadioSample 'player_disconnected' $ms "reason=$reason"
        }
        '^WIFI STA disconnected reason (\d+)' {Write-RadioSample 'wifi_disconnected' $ms "reason=$($Matches[1])"}
        '^WIFI Connected$' {Write-RadioSample 'wifi_connected' $ms}
        '^WIFI Connection lost' {Write-RadioSample 'wifi_lost' $ms}
        '^SLIMPROTO DSCO reason=(\d+)' {Write-RadioSample 'stream_disconnected' $ms "reason=$($Matches[1])"}
        '^PLAY Wiederverbindung' {Write-RadioSample 'retry' $ms}
        '^BOOT Firmware ' {Write-RadioSample 'boot' $ms}
    }
}
try {
    Write-RadioSample 'monitor_started' '' "pid=$PID"
    while(!(Test-Path -LiteralPath $stop)) {
        try {
            if(!$serial.IsOpen){
                $serial.Open()
                Write-RadioSample 'usb_open'
                $last=[DateTime]::UtcNow
            }
            $line=$serial.ReadLine().TrimEnd()
            $last=[DateTime]::UtcNow
            Read-RadioLogLine $line
        } catch [TimeoutException] {
            if(([DateTime]::UtcNow-$last).TotalSeconds -gt 20){
                Write-RadioSample 'usb_silent'
                $serial.Close()
            }
        } catch {
            Write-RadioSample 'usb_unavailable'
            try {$serial.Close()} catch {}
            Start-Sleep -Seconds 5
        }
    }
} finally {
    $serial.Dispose()
    Write-RadioSample 'monitor_stopped'
    if($writer){$writer.Dispose()}
}
