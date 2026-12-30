import {ESPLoader,Transport} from '@espressif/esptool-js'

// Do not forward device identifiers or loader traces into the console.
export function driver(port){
 const transport=new Transport(port,false)
 const silent=()=>{}
 const loader=new ESPLoader({transport,baudrate:115200,romBaudrate:115200,
   terminal:{write:silent,writeLine:silent,clean:silent},debugLogging:false})
 return {
   async start(manual){
     await loader.main(manual?'no_reset':'default_reset')
     if(loader.secureDownloadMode||!loader.IS_STUB||!loader.canVerifyWrittenFlashMd5())throw Error('unsupported')
     return {chip:loader.chip.CHIP_NAME,size:await loader.detectFlashSize()}
   },
   read:(address,size)=>loader.readFlash(address,size),
   write:(fileArray,eraseAll,reportProgress)=>loader.writeFlash({
     fileArray,eraseAll,reportProgress,compress:true,
     flashMode:'keep',flashSize:'keep',flashFreq:'keep'
   }),
   reset:()=>loader.after('hard_reset'),
   close:()=>transport.disconnect()
 }
}
