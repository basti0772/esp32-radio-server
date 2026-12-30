import {wait} from './serial.js'
import {decode} from './scpi.js'
export async function scan(ask){
  await ask('NET:SCAN?')
  const list=new Map()
  for(let i=0;i<30;i++){
    await wait(500)
    const result=await ask('NET:SCAN:READ?',4000,row=>{
      const [,power,hex]=row.split(',')
      try{
        const name=decode(hex)
        if(name&&!list.has(name))list.set(name,Number(power))
      }catch{}
    })
    if(result==='END')return [...list].sort((a,b)=>b[1]-a[1])
  }
  throw Error('timeout')
}
export function outcome(profile,ip,result){
  if(result==='FAILED'||profile==='SAVE_FAILED')throw Error('failed')
  return profile==='SAVED'&&ip!=='0.0.0.0'&&result==='PASSED'
}
