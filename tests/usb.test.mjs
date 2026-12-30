import test from 'node:test'
import assert from 'node:assert/strict'
import {Transport,available} from '../docs/js/serial.js'
import {Scpi,credentials,decode} from '../docs/js/scpi.js'
import {scan,outcome} from '../docs/js/wifi.js'

test('unsupported and insecure contexts disable USB',()=>{
 assert.equal(available(undefined,true),false)
 assert.equal(available({requestPort(){}},false),false)
 assert.equal(available({requestPort(){}},true),true)
})
class MockPort{
  async open(opts){
    assert.equal(opts.baudRate,115200)
    this.readable=new ReadableStream({start:c=>this.controller=c})
    this.writable=new WritableStream({write:b=>this.sent=new TextDecoder().decode(b)})
  }
  async setSignals(){}
  async close(){this.closed=true}
  feed(s){this.controller.enqueue(new TextEncoder().encode(s))}
}
test('fragmentation, log noise, masking, timeout, disconnect and reopen',async()=>{
 const p=new MockPort(),logs=[]
 let lost=0
 const io=new Transport(()=>{lost++;client.cancel?.()})
 const client=new Scpi(io,s=>logs.push(s))
 await io.open(p)
 const id=client.ask('*IDN?')
 p.feed('[SYSTEM] noise\r\nBoard,ESP')
 p.feed('32RadioServer,0.16.0-usb,0001\r\n')
 assert.match(await id,/0.16/)
 const w=client.ask(credentials('Café "A", ','word"1234'))
 p.feed('OK\r\n')
 await w
 assert.equal(p.sent,'NET:WIFI "Café ""A"", ","word""1234"\n')
 assert.doesNotMatch(logs.join(''),/word|Café|noise/)
 await assert.rejects(client.ask('NET:IP?',10),/timeout/)
 const pending=client.ask('NET:RSSI?')
 p.controller.error(Error('USB'))
 await assert.rejects(pending,/lost/)
 await io.close()
 assert.ok(p.closed&&lost===1&&!p.writable.locked&&!p.readable.locked)
 await io.open(p)
 const q=client.ask('NET:IP?')
 p.feed('192.0.2.1\n')
 assert.equal(await q,'192.0.2.1')
 await io.close()
})
test('UTF-8 byte boundaries and line injection',()=>{
 assert.equal(decode('C3A4'),'ä')
 assert.throws(()=>credentials('ä'.repeat(17),'password'))
 assert.throws(()=>credentials('hi','password\n*RST'))
 assert.throws(()=>credentials('hi','short'))
 assert.throws(()=>credentials('hi','X'.repeat(64)))
})
test('scan, duplicate and untrusted names',async()=>{
 const list=await scan(async(q,ms,row)=>{
  if(row){row('AP,-50,3C623E');row('AP,-60,3C623E');return 'END'}
 })
 assert.deepEqual(list,[['<b>',-50]])
})
test('rollback even to identical network, success only after DHCP',()=>{
 assert.throws(()=>outcome('SAVED','192.0.2.1','FAILED'))
 assert.equal(outcome('SAVED','0.0.0.0','PASSED'),false)
 assert.ok(outcome('SAVED','192.0.2.1','PASSED'))
})
