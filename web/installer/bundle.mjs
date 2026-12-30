import {build} from 'esbuild'
import {readFile,writeFile,mkdir} from 'node:fs/promises'
import path from 'node:path'
const dest=process.argv[2]
await mkdir(dest,{recursive:true})
await build({entryPoints:['driver.js'],bundle:true,format:'esm',target:'es2022',minify:true,outfile:path.join(dest,'driver.js')})
const licenses=[]
for(const entry of ['@espressif/esptool-js/LICENSE','pako/LICENSE','atob-lite/LICENSE.md','esp-flasher-stub/LICENSE-APACHE','esp-flasher-stub/LICENSE-MIT']){
 licenses.push(entry,await readFile('node_modules/'+entry,'utf8'))
}
await writeFile(path.join(dest,'licenses.txt'),licenses.join('\n\n'))
