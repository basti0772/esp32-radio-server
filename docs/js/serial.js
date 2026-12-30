export const wait=ms=>new Promise(r=>setTimeout(r,ms))
export const available=(serial,secure)=>secure&&typeof serial?.requestPort==='function'
export class Transport {
  constructor(lost){this.lost=lost}
  async open(port){
    await port.open({baudRate:115200})
    this.port=port
    try {
      await port.setSignals({dataTerminalReady:true,requestToSend:false}).catch(()=>{})
      this.reader=port.readable.getReader()
      this.writer=port.writable.getWriter()
      this.loop=this.read(this.reader)
    } catch(e){await this.close();throw e}
  }
  async read(reader){
    const decoder=new TextDecoder()
    let buf=''
    try {
      while(this.reader===reader){
        const {done,value}=await reader.read()
        if(done) break
        const lines=(buf+decoder.decode(value,{stream:true})).split('\n')
        buf=lines.pop()
        if(buf.length>4096) throw Error('overflow')
        for(const s of lines)this.line?.(s.replace(/\r$/,''))
      }
    } catch {} finally {
      reader.releaseLock()
      if(this.reader===reader){this.reader=null;this.lost()}
    }
  }
  async send(s){
    if(!this.reader)throw Error('lost')
    await this.writer.write(new TextEncoder().encode(s+'\n'))
  }
  async close(){
    if(this.closing)return this.closing
    const {reader,writer,port,loop}=this
    this.reader=this.port=this.writer=null
    this.closing=(async()=>{
      await reader?.cancel().catch(()=>{})
      await loop
      await writer?.abort().catch(()=>{})
      writer?.releaseLock()
      await port?.close().catch(()=>{})
    })()
    try{await this.closing}finally{this.closing=null}
  }
}
