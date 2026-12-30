import {Transport,wait,available} from './serial.js'
import {Scpi,credentials,decode} from './scpi.js'
import {scan,outcome} from './wifi.js'
import {translate,t} from './i18n.js'

const $=id=>document.getElementById(id)
const supported=available(navigator.serial,isSecureContext)
let busy=false,linked=false,modern=false,rebooting=false,online=null
let message=supported?'idle':'unsupported'
function log(line){
 const el=$('log')
 el.textContent=(el.textContent+new Date().toLocaleTimeString()+' '+line+'\n').split('\n').slice(-150).join('\n')
 el.scrollTop=el.scrollHeight
}
const io=new Transport(()=>{
 scpi.cancel?.()
 if(!rebooting){clear();notice('lost',true)}
 void io.close()
})
const scpi=new Scpi(io,log)
const ask=scpi.ask.bind(scpi)
function notice(key,error=false){
 message=key
 $('msg').textContent=t(key)
 $('msg').classList.toggle('error',error)
}
function render(){
 $('installer').textContent=linked||busy?t('closeUSB'):t('installer')
 if(linked||busy)$('installer').removeAttribute('href')
 else $('installer').href='flash.html'
 $('connect').disabled=!supported||busy
 $('connect').textContent=t(linked?'disconnect':'connect')
 $('status').textContent='USB · '+t(linked?'on':'off')
 $('wifi').textContent=online===null?'—':t(online?'on':'off')
 $('show').textContent=t($('key').type==='password'?'show':'hide')
 for(const id of ['config','actions','terminal'])$(id).disabled=!linked||busy
 $('scan').disabled=!modern
 document.querySelector('progress').hidden=!busy
 $('msg').textContent=t(message)
 if($('list').length)$('list').options[0].textContent=t('choose')
}
function clear(){
 linked=modern=false
 online=null
 $('board').textContent='ESP32'
 $('version').textContent='115200 baud · USB'
 for(const id of ['current','profile','ip','mac','signal'])$(id).textContent='—'
 for(const id of ['key','ssid','cmd'])$(id).value=''
 $('key').type='password'
 $('list').replaceChildren()
 $('list').hidden=true
 render()
}
async function run(task){
 if(busy)return
 busy=true
 render()
 try{await task()}catch(e){
   if(!linked||rebooting||['timeout','lost'].includes(e.message)){
     clear()
     await io.close()
   }
   notice(e.name==='NotFoundError'?'idle':e.message,true)
 }finally{busy=rebooting=false;render()}
}
async function identify(){
 const [name,,version]=(await ask('*IDN?',2200)).split(',')
 $('board').textContent=name
 $('version').textContent='Firmware '+version
 const [major,minor]=version.split('.').map(Number)
 modern=major>0||minor>=16
 linked=true
}
async function handshake(){
 for(let n=0;n<7;n++){
   if(!io.reader)throw Error('lost')
   try{return await identify()}catch(e){if(e.message!=='timeout')throw e}
 }
 throw Error('timeout')
}
async function refresh(){
 const profile=await ask('NET:WIFI?')
 const ip=await ask('NET:IP?')
 const power=await ask('NET:RSSI?')
 online=ip!=='0.0.0.0'
 $('ip').textContent=online?ip:'—'
 $('profile').textContent=profile
 $('signal').textContent=online?power+' dBm':'—'
 let result,name
 if(modern){
   name=decode((await ask('NET:SSID?')).slice(5))
   $('current').textContent=name||'—'
   $('mac').textContent=await ask('NET:MAC?')
   result=await ask('NET:RESULT?')
 }
 render()
 return {profile,ip,result,name}
}
async function update(){
 const {result}=await refresh()
 if(result==='FAILED'||result==='SAVE_FAILED')notice('failed',true)
 else if(result==='TESTING')notice('testing')
 else if(result==='PASSED'&&online)notice('success')
 else notice(modern?'ready':'old')
}
$('connect').onclick=()=>run(async()=>{
 if(linked){clear();await io.close();notice('idle');return}
 notice('opening')
 const port=await navigator.serial.requestPort()
 await io.open(port)
 await wait(1200)
 await handshake()
 await update()
})
$('refresh').onclick=()=>run(update)
$('scan').onclick=()=>run(async()=>{
 notice('search')
 const list=$('list')
 list.hidden=true
 const aps=await scan(ask)
 list.replaceChildren(new Option(t('choose'),''))
 for(const [name,db] of aps)list.add(new Option(name+' · '+db+' dBm',name))
 list.hidden=!aps.length
 notice(aps.length?'choose':'empty')
})
$('list').onchange=()=>{if($('list').value)$('ssid').value=$('list').value}
$('show').onclick=()=>{$('key').type=$('key').type==='password'?'text':'password';render()}
async function restart(target){
 rebooting=true
 const port=io.port
 notice('testing')
 await ask('*RST').catch(e=>{if(!['lost','timeout'].includes(e.message))throw e})
 await wait(3500)
 for(let i=0;i<32;i++){
   try{
     if(!io.reader){
       await io.close()
       await io.open(port)
       await wait(900)
     }
     await identify()
     const {profile,ip,result,name}=await refresh()
     if(!target){rebooting=false;notice(modern?'ready':'old');return}
     if(modern){
       if(outcome(profile,ip,result)&&name===target){notice('success');return}
     }else if(profile==='SAVED'&&online){notice('legacy');return}
   }catch(e){
     if(e.message==='failed'){rebooting=false;throw e}
     if(!io.reader&&i>8)throw Error('lost')
   }
   await wait(1600)
 }
 throw Error('timeout')
}
$('save').onclick=()=>run(async()=>{
 const name=$('ssid').value
 const line=credentials(name,$('key').value)
 $('key').value=''
 $('key').type='password'
 await ask(line)
 if(await ask('NET:WIFI?')!=='PENDING')throw Error('failed')
 await restart(name)
})
$('restart').onclick=()=>run(()=>restart())
$('reset').onclick=()=>run(async()=>{
 if(!confirm(t('confirm')))return
 await ask('NET:WIFI:DEFAULT')
 $('key').value=$('ssid').value=''
 await restart()
})
$('send').onclick=()=>run(async()=>{
 const cmd=$('cmd').value.trim().toUpperCase()
 $('cmd').value=''
 if(!/^(\*IDN|SYST:(ERR|UPT|HEAP(:MIN|:MAXBLOCK)?)|PLAY:(VOL|CONN|STAT)|NET:(IP|MAC|RSSI|WIFI|SSID|RESULT))\?$/.test(cmd))throw Error('blocked')
 await ask(cmd)
})
$('cmd').onkeydown=e=>{if(e.key==='Enter')$('send').click()}
$('clear').onclick=()=>{$('log').textContent=''}
$('copy').onclick=()=>run(async()=>{await navigator.clipboard.writeText($('log').textContent);notice('copied')})
$('lang').onclick=()=>{translate(true);render()}
$('theme').onclick=()=>document.documentElement.classList.toggle('dark')
document.documentElement.classList.toggle('dark',matchMedia('(prefers-color-scheme: dark)').matches)
window.addEventListener('pagehide',()=>{clear();void io.close()})
translate()
render()
