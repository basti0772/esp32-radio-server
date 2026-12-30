const strings={
installer:['Firmware flashen →','Flash firmware →'],closeUSB:['Zum Flashen USB trennen','Disconnect USB to flash'],
guide:['Anleitung','Guide'],title:['WLAN einrichten','WiFi configuration'],
intro:['Schließe den ESP32 mit einem USB-Datenkabel an und wähle seinen Anschluss aus.','Connect your ESP32 with a USB data cable and select its port.'],
network:['Netzwerk · 2,4 GHz','Network · 2.4 GHz'],name:['Netzwerkname (SSID)','Network name (SSID)'],scan:['Suchen','Scan'],pass:['WLAN-Passwort','WiFi password'],show:['Anzeigen','Show'],hide:['Verbergen','Hide'],
hint:['8–63 UTF-8-Bytes. Der Verbindungstest startet den ESP32 neu.','8–63 UTF-8 bytes. The connection test restarts the ESP32.'],
save:['Speichern & verbinden','Save & connect'],privacy:['Die Zugangsdaten gehen nur per USB an dein Gerät.','Credentials go only to your device over USB.'],
info:['Gerätestatus','Device status'],wifi:['WLAN','WiFi'],current:['Aktive SSID','Current SSID'],profile:['Profil','Profile'],ip:['IP-Adresse','IP address'],mac:['MAC-Adresse','MAC address'],signal:['Empfang','Signal'],
refresh:['Aktualisieren','Refresh'],restart:['Neustart','Restart'],reset:['WLAN zurücksetzen','Reset WiFi'],
expert:['Expertenbereich · SCPI-Terminal','Advanced · SCPI terminal'],send:['Senden','Send'],clear:['Löschen','Clear'],copy:['Diagnose kopieren','Copy diagnostics'],
safe:['Nur Diagnoseabfragen wie *IDN?, SYST:HEAP? und PLAY:STAT?. Private Werte sind maskiert.','Diagnostic queries only, such as *IDN?, SYST:HEAP? and PLAY:STAT?. Private values are masked.'],
connect:['USB verbinden','Connect USB'],disconnect:['USB trennen','Disconnect USB'],on:['Verbunden','Connected'],off:['Getrennt','Disconnected'],
idle:['Schließe andere serielle Programme. Beim Öffnen kann der ESP32 neu starten.','Close other serial tools. Opening the port may reboot your board.'],
unsupported:['Bitte Chrome oder Edge am Desktop mit HTTPS oder localhost verwenden.','Use desktop Chrome or Edge over HTTPS or localhost.'],
opening:['Gerät wird erkannt …','Identifying device …'],ready:['Gerät bereit. Netzwerk suchen oder SSID eingeben.','Ready. Scan or enter an SSID.'],
old:['Ältere Firmware. Manuelle Eingabe möglich. Für Scan, MAC und Testbestätigung bitte 0.16.0 installieren.','Older firmware. Enter SSID manually. Install 0.16.0 for scanning, MAC and test confirmation.'],
lost:['USB getrennt. Bitte denselben Anschluss erneut verbinden und den Status prüfen.','USB disconnected. Reconnect the same port and check status.'],
timeout:['Keine Antwort. Anschluss und Firmware prüfen und neu verbinden.','No response. Check port and firmware, then reconnect.'],
invalid:['SSID 1–32 und Passwort 8–63 UTF-8-Bytes, keine Steuerzeichen.','SSID 1–32 and password 8–63 UTF-8 bytes, no control characters.'],
search:['Suche nach 2,4-GHz-Netzen …','Scanning 2.4 GHz networks …'],choose:['Netz auswählen','Select a network'],empty:['Kein WLAN gefunden. SSID manuell eingeben.','No networks found. Enter the SSID manually.'],
confirm:['Gespeicherte WLAN-Profile entfernen und ESP32 neu starten? Die Firmware-Vorgabe bleibt erhalten.','Remove saved WiFi profiles and reboot? Firmware defaults remain.'],
testing:['Neustart und WLAN-Test laufen. USB angeschlossen lassen.','Restarting and testing WiFi. Keep USB connected.'],
failed:['Profiltest fehlgeschlagen. Passwort und Empfang prüfen. Der ESP32 versucht das bisherige Profil.','Profile test failed. Check password and signal. The ESP32 tries the previous profile.'],
success:['WLAN verbunden und Profil bestätigt.','WiFi connected and profile confirmed.'],
legacy:['Verbunden. Bitte SSID am Router prüfen. Diese Firmware bestätigt keinen Profilwechsel.','Connected. Check the SSID on the router. This firmware cannot confirm a profile change.'],
denied:['Anschluss nicht verfügbar. Andere Programme schließen und ESP32 auswählen.','Port unavailable. Close other serial tools and select the ESP32.'],
copied:['Diagnose kopiert.','Diagnostics copied.'],blocked:['Nur unterstützte Diagnoseabfragen sind zulässig.','Only supported diagnostic queries are allowed.'],
'-1200':['Profil gesperrt oder Speicherfehler.','Profile busy or storage error.'],'-1201':['Scan momentan nicht verfügbar. Bitte erneut versuchen.','Scan unavailable. Please retry.']
}
let en=navigator.language.startsWith('de')?0:1
export const t=k=>strings[k]?.[en]||strings.denied[en]
export function translate(toggle=false){
 if(toggle)en=1-en
 document.documentElement.lang=en?'en':'de'
 document.querySelectorAll('[data-t]').forEach(el=>el.textContent=t(el.dataset.t))
 document.querySelector('#lang').textContent=en?'DE':'EN'
}
