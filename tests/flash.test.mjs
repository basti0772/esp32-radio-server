import test from 'node:test'
import assert from 'node:assert/strict'
import {plan,verify,validate} from '../docs/js/flash-plan.js'
const files=[4096,32768,57344,65536].map((address,i)=>({address,data:new Uint8Array([i,0])}))
const chip={chip:'ESP32',size:'4MB'}
const read=async a=>files.find(f=>f.address===a).data.slice()
test('only app selected on compatible layout',async()=>{
 const selected=await plan({read},chip,'ESP32',files,'update')
 assert.deepEqual(selected,[files[3]])
})
test('installer checks family and capacity before erase',async()=>{
 await assert.rejects(plan({},chip,'ESP32-S2',files,'install'),/wrong/)
 await assert.rejects(plan({},{...chip,size:'2MB'},'ESP32',files,'install'),/size/)
 assert.deepEqual(await plan({},chip,'ESP32',files,'install'),files)
})
test('wrong table, OTA or short reads fail closed',async()=>{
 for(const bad of [32768,57344])await assert.rejects(plan({
   read:a=>a===bad?new Uint8Array([99]):read(a)
 },chip,'ESP32',files,'update'),/layout/)
})
test('reject invalid manifest and corrupted app',async()=>{
 const parts=['boot','table','ota','app'].map((name,i)=>({file:name+'.bin',size:32,address:files[i].address,sha256:'0'.repeat(64)}))
 validate(parts)
 await assert.rejects(verify(parts[3],new Uint8Array(32),'ESP32'),/invalid/)
 parts[3].address=36864
 assert.throws(()=>validate(parts))
})
