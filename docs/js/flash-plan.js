const layout=[
 ['boot.bin',4096,28672],
 ['table.bin',32768,3072],
 ['ota.bin',57344,8192],
 ['app.bin',65536,1966080]
]
export function validate(parts){
 if(!Array.isArray(parts)||parts.length!==4)throw Error('invalid')
 layout.forEach(([file,address,max],i)=>{
   const p=parts[i]
   if(p.file!==file||p.address!==address||!Number.isInteger(p.size)||p.size<24||p.size>max||
      !/^[a-f0-9]{64}$/.test(p.sha256))throw Error('invalid')
 })
}
export async function verify(part,bytes,chip){
 const hash=await crypto.subtle.digest('SHA-256',bytes)
 const hex=Array.from(new Uint8Array(hash),n=>n.toString(16).padStart(2,'0')).join('')
 if(bytes.length!==part.size||part.sha256!==hex)throw Error('invalid')
 if(['app.bin','boot.bin'].includes(part.file)&&
    (bytes[0]!==233||bytes[12]!==({'ESP32':0,'ESP32-S2':2})[chip]||bytes[13]!==0))throw Error('invalid')
 return {data:bytes,address:part.address}
}
function same(a,b){
 return a.length===b.length&&b.every((v,i)=>a[i]===v)
}
export async function plan(device,actual,expected,files,mode){
 if(actual.chip!==expected||!['ESP32','ESP32-S2'].includes(expected))throw Error('wrong')
 if(actual.size!=='4MB')throw Error('size')
 if(mode==='install')return files
 if(mode!=='update')throw Error('invalid')
 const [,table,ota,app]=files
 const disk=await device.read(table.address,4096)
 if(!same(disk.slice(0,table.data.length),table.data))throw Error('layout')
 const slots=await device.read(ota.address,8192)
 if(!same(slots,ota.data))throw Error('layout')
 return [app]
}
