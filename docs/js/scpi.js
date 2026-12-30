export function credentials(name,key){
  const size=s=>new TextEncoder().encode(s).length
  if(!name||size(name)>32||size(key)<8||size(key)>63||/[\x00-\x1f\x7f]/.test(name+key)) throw Error('invalid')
  const quote=s=>'"'+s.replaceAll('"','""')+'"'
  return 'NET:WIFI '+quote(name)+','+quote(key)
}
export function decode(hex){
  if(!/^(?:[\da-f]{2}){0,32}$/i.test(hex))throw Error('invalid')
  return new TextDecoder('utf-8',{fatal:true}).decode(Uint8Array.from(hex.match(/../g)||[],s=>parseInt(s,16)))
}
const replies={
  '*IDN?':/^[^,]+,ESP32RadioServer,[\w.-]+,0001$/,
  'NET:WIFI?':/^(DEFAULT|PENDING|DEFAULT_PENDING|TESTING|SAVED|SAVE_FAILED)$/,
  'NET:RESULT?':/^(NONE|PASSED|FAILED|SAVE_FAILED|TESTING)$/,
  'NET:SSID?':/^SSID,(?:[\dA-F]{2}){0,32}$/,
  'NET:MAC?':/^([\dA-F]{2}:){5}[\dA-F]{2}$/i,
  'NET:IP?':/^(\d{1,3}\.){3}\d{1,3}$/,
  'NET:RSSI?':/^-?\d{1,3}$/,
  'NET:SCAN?':/^SCANNING$/,
  'NET:SCAN:READ?':/^(SCANNING|END)$/,
  'PLAY:STAT?':/^[A-Z_]{4,16}$/,
  'SYST:ERR?':/^0,"No error"$/
}
export class Scpi {
  constructor(io,log){this.io=io;this.log=log}
  ask(cmd,ms=3500,ap=()=>{}){
    if(this.cancel)throw Error('busy')
    const verb=cmd.split(' ')[0]
    const rule=replies[verb]||(/^(SYST:HEAP|SYST:UPT|PLAY:VOL|PLAY:CONN)/.test(verb)&&verb.endsWith('?')?/^\d+(,\d+){0,2}$/:/^OK$/)
    this.log('› '+(/^[A-Z*:]+\??$/.test(verb)?verb:'…'))
    return new Promise((resolve,reject)=>{
      const finish=(error,s)=>{
        clearTimeout(timer)
        this.io.line=this.cancel=null
        if(error){this.log('‹ '+error);reject(Error(error))}
        else {
          const hide=/^NET:(SSID|MAC|IP)|^\*IDN/.test(verb)
          this.log('‹ '+(hide?'•••':s))
          resolve(s)
        }
      }
      const timer=setTimeout(()=>finish('timeout'),ms)
      this.cancel=()=>finish('lost')
      this.io.line=s=>{
        if(/^-\d+[, ]/.test(s)) return finish(s.split(/[, ]/)[0])
        if(verb==='NET:SCAN:READ?'&&/^AP,-?\d+,[A-F0-9]+$/.test(s))ap(s)
        if(rule.test(s))finish(null,s)
      }
      const abort=this.cancel
      this.io.send(cmd).catch(()=>{if(this.cancel===abort)abort()})
    })
  }
}
