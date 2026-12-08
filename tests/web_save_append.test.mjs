/* Adapted from paps-g 766345a: construct every SAROO slot through the
 * selected worker, export its many-part Blob, and check every output byte.
 * Browser download integration has a separate optional browser suite. */
import assert from 'node:assert/strict';
import {test} from 'node:test';
import {createSaveWorker} from '../tools/savetool/web/src/save-worker.mjs';

test('4095 worker appends export a complete segmented SAROO archive', {timeout:180000}, async()=>{
  let state={epoch:0,revision:0},sequence=0;
  const pending=new Map();
  const receive=createSaveWorker(message=>{
    if(message.progress)return;
    state=message.state;
    const complete=pending.get(message.id);
    pending.delete(message.id);
    complete(message);
  },null);
  async function call(op,data={}) {
    const id=++sequence;
    const answer=new Promise(resolve=>pending.set(id,resolve));
    void receive({op,id,stamp:{...state},...data});
    const message=await answer;
    if(message.error)throw new Error(message.error);
    return message.result;
  }
  await call('new',{type:'saroo'});
  for(let i=1;i<=4095;i++) {
    const result=await call('slot',{gameId:'GAME-'+String(i).padStart(4,'0')});
    assert.equal(result.id,i);
    assert.equal(result.created,true);
  }
  await assert.rejects(call('slot',{gameId:'EXCESS'}),/full/);
  const {blob}=await call('export');
  assert.equal(blob.size,4096*65536);
  const actual=new Uint8Array(65536),expected=new Uint8Array(65536);
  const encoder=new TextEncoder();
  expected.set(encoder.encode('Saroo Save File\0'));
  for(let i=1;i<=4095;i++)
    expected.set(encoder.encode('GAME-'+String(i).padStart(4,'0')),i*16);
  for(let slot=0;slot<=4095;slot++) {
    if(slot) {
      expected.fill(0);
      expected.set(encoder.encode('SaroSave'));
      new DataView(expected.buffer).setUint32(8,32768);
      new DataView(expected.buffer).setUint16(12,64);
      new DataView(expected.buffer).setUint16(14,510);
      expected.set(encoder.encode('GAME-'+String(slot).padStart(4,'0')),32);
      expected[64]=3;
    }
    actual.set(new Uint8Array(await blob.slice(slot*65536,(slot+1)*65536).arrayBuffer()));
    assert.deepEqual(actual,expected,`slot ${slot}`);
  }
});
