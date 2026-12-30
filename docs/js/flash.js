import {validate,verify,plan} from './flash-plan.js'
const words={
 back:['← WLAN einrichten','← Set up WiFi'],title:['Firmware flashen','Flash firmware'],
 intro:['Aktualisiere deinen Radio Server oder installiere ihn auf einem neuen Board.','Update your radio server or install it on a new board.'],
 target:['Installation','Installation'],board:['Controller · 4 MiB Flash','Controller · 4 MiB flash'],
 mode:['Vorgang','Operation'],update:['Update · Einstellungen behalten','Update · keep settings'],
 install:['Neuinstallation · alles löschen','New installation · erase all'],
 keep:['Schreibt nur die App. Partitionstabelle und Startslot müssen zum Projekt passen.','Only writes the app. Partition table and boot slot must match the project.'],
 wipe:['Die Neuinstallation löscht den gesamten Flash, auch fremde Firmware.','Installation erases the entire flash, including other firmware.'],
 erase:['Ich möchte alle Daten auf diesem ESP32 löschen, einschließlich WLAN, Sendern, Favoriten und Kopplungen.','Erase all data on this ESP32, including WiFi, stations, favorites and pairings.'],
 start:['USB auswählen und prüfen','Select USB and check'],before:['Vor dem Flashen','Before flashing'],
 one:['Chrome oder Edge am Desktop verwenden. Andere USB-Terminals und WLAN-Dialoge schließen.','Use desktop Chrome or Edge. Close serial terminals and WiFi setup tabs.'],
 two:['Datenkabel anschließen. Der ESP32 startet neu und die Wiedergabe stoppt.','Connect a USB data cable. The ESP32 will reboot and playback will stop.'],
 auto:['NodeMCU startet normalerweise automatisch in den Bootloader. Falls nötig BOOT halten, RESET kurz drücken, dann BOOT loslassen. CP210x-Treiber prüfen.','NodeMCU normally enters the bootloader automatically. If needed hold BOOT, tap RESET and release BOOT. Check the CP210x driver.'],
 manual:['S2 zuerst in den Bootloader bringen. BOOT halten, RESET kurz drücken, BOOT loslassen. Dann den neu erschienenen USB-Port wählen.','Enter the S2 bootloader first. Hold BOOT, tap RESET and release BOOT. Then select the newly appeared port.'],
 four:['Nach der Prüfung den Schreibvorgang bestätigen. Bis zum Abschluss das Kabel nicht abziehen.','Confirm the write after checks. Keep the cable connected until completion.'],
 warning:['Nur für unverschlüsselte Entwicklerboards ohne Secure Boot. S2-Unterstützung experimentell.','Only for unencrypted development boards without Secure Boot. S2 support is experimental.'],
 next:['Firmware prüfen und WLAN einrichten →','Check firmware and set up WiFi →'],
 loading:['Lade geprüfte Builddaten …','Loading build data …'],invalid:['Builddaten fehlen oder sind ungültig. Seite neu laden.','Missing or invalid build data. Reload the page.'],
 browser:['Web Serial benötigt HTTPS und Chrome oder Edge am Desktop.','Web Serial requires HTTPS and desktop Chrome or Edge.'],
 port:['USB nicht erreichbar. Andere Programme schließen und BOOT/RESET prüfen.','Cannot reach USB. Close other tools and check BOOT/RESET.'],
 cancel:['Abgebrochen. Keine Daten geschrieben.','Cancelled. No data written.'],
 reading:['Chip, Flash und Startslot werden geprüft …','Checking chip, flash and boot slot …'],
 download:['Lade Firmware und prüfe SHA-256 …','Downloading firmware and verifying SHA-256 …'],
 wrong:['Anderer Chip erkannt. Auswahl prüfen.','Chip mismatch. Check board selection.'],
 unsupported:['Bootloader oder Verifikation nicht unterstützt.','Unsupported bootloader or verification.'],
 size:['Exakt 4 MiB Flash erforderlich.','Exactly 4 MiB flash required.'],
 layout:['Partitionen oder Startslot passen nicht. Update abgebrochen. Daten zuerst sichern.','Partition or boot slot mismatch. Update stopped. Back up your data first.'],
 confirmUpdate:['App jetzt aktualisieren?','Update application now?'],
 confirmErase:['ALLE Daten unwiderruflich löschen und Firmware installieren?','Permanently ERASE ALL data and install firmware?'],
 writing:['Schreiben und Verifizieren …','Writing and verifying …'],
 failure:['Schreiben oder Verifikation fehlgeschlagen. Verbindung prüfen und denselben Vorgang wiederholen.','Write or verification failed. Check USB and retry the same operation.'],
 done:['Firmware verifiziert. Bei Bedarf RESET drücken und die Version im WLAN-Dialog über USB prüfen.','Firmware verified. Press RESET if needed and check the version in WiFi setup via USB.']
}
const $=id=>document.getElementById(id)
let english=navigator.language.startsWith('de')?0:1
const t=k=>words[k][english]
let manifest,driver,busy=false,status='loading'
function say(k,error=false){
 status=k
 $('msg').textContent=t(k)
 $('msg').classList.toggle('error',error)
}
function render(){
 document.documentElement.lang=english?'en':'de'
 $('lang').textContent=english?'DE':'EN'
 document.querySelectorAll('[data-i]').forEach(x=>x.textContent=t(x.dataset.i))
 const erase=$('mode').value==='install'
 $('info').textContent=t(erase?'wipe':'keep')
 $('eraseRow').hidden=!erase
 $('start').disabled=erase&&!$('erase').checked
 $('boot').textContent=t($('chip').value==='ESP32'?'auto':'manual')
 $('msg').textContent=status?t(status):''
 $('config').disabled=!driver||busy
 $('lang').disabled=busy
}
async function get(path){
 const r=await fetch('firmware/'+path,{cache:'no-store',redirect:'error',credentials:'omit'})
 if(!r.ok)throw Error('invalid')
 return r
}
async function init(){
 render()
 if(!navigator.serial?.requestPort||!isSecureContext){say('browser',true);return}
 try{
   manifest=await (await get('manifest.json')).json()
   if(!/^\d+\.\d+\.\d+[\w.-]*$/.test(manifest.version))throw Error('invalid')
   for(const name of ['ESP32','ESP32-S2'])validate(manifest.targets[name])
   $('version').textContent='Firmware '+manifest.version
   driver=(await import('../firmware/driver.js')).driver
   status=''
   render()
 }catch{say('invalid',true)}
}
async function flash(){
 if(busy||!driver)return
 const mode=$('mode').value, chip=$('chip').value
 const erase=mode==='install'
 if(erase&&!$('erase').checked)return
 let device,connected=false,stage='port',written=false
 busy=true
 $('next').hidden=true
 render()
 try{
   const port=await navigator.serial.requestPort()
   say('download')
   const bar=$('bar')
   bar.hidden=false
   bar.removeAttribute('value')
   stage='invalid'
   const parts=manifest.targets[chip]
   const files=await Promise.all(parts.map(async p=>{
     const response=await get(chip+'/'+p.file)
     return verify(p,new Uint8Array(await response.arrayBuffer()),chip)
   }))
   say('reading')
   stage='port'
   device=driver(port)
   const actual=await device.start(chip==='ESP32-S2')
   connected=true
   const selection=await plan(device,actual,chip,files,mode)
   if(!confirm(chip+' · '+manifest.version+'\n'+t(erase?'confirmErase':'confirmUpdate'))){
     say('cancel')
     return
   }
   stage='failure'
   say('writing')
   await device.write(selection,erase,(i,n,total)=>{
     if(total>0)bar.value=Math.min(99,100*(i+n/total)/selection.length)
   })
   written=true
   bar.value=100
   say('done')
   $('next').hidden=false
 }catch(e){
   const code=['invalid','wrong','size','layout','unsupported'].includes(e.message)?e.message:stage
   say(e.name==='NotFoundError'&&!device?'cancel':code,true)
 }finally{
   if(connected&&(stage!=='failure'||written))await device.reset().catch(()=>{})
   if(device)await device.close().catch(()=>{})
   $('erase').checked=false
   $('bar').hidden=!written
   busy=false
   render()
 }
}
window.addEventListener('beforeunload',e=>{if(busy){e.preventDefault();e.returnValue=true}})
$('start').onclick=flash
$('chip').onchange=$('mode').onchange=()=>{$('erase').checked=false;$('next').hidden=$('bar').hidden=true;status='';render()}
$('erase').onchange=render
$('lang').onclick=()=>{english=1-english;render()}
$('theme').onclick=()=>document.documentElement.classList.toggle('dark')
document.documentElement.classList.toggle('dark',matchMedia('(prefers-color-scheme: dark)').matches)
init()
