// Synthetic stereo, including planar copies and the aligned comparison.
// SPDX-License-Identifier: GPL-3.0-only
import {readFileSync, writeFileSync} from 'node:fs';
import {createHash} from 'node:crypto';
import {cpus,platform,release} from 'node:os';
import {Engine, defaults,rooms} from '../wasm/dse.mjs';
const result = {cpu:cpus()[0].model,system:platform()+' '+release(),node:process.version,
  frames:128, blocks:20000, warmup:2000, tests:[]};
for (const name of ['scalar','dse']) {
  const wasm=readFileSync('build/'+name+'.wasm');
  const module=new WebAssembly.Module(wasm);
  for (const rate of [44100,48000]) {
    const engine=new Engine(module), e=engine.exports;
    engine.load(rooms.map(n=>readFileSync('assets/rooms/'+n)));
    function setup(i) {
      const s=defaults([3,3,4,3,5,3][i]);
      s.eq.preamp=-12;
      s.eq.bands=Array.from({length:30},(_,j)=>({channel:1,type:0,hz:25*640**(j/29),q:1.3,db:(j%2?-1:1)*(1+i*.1)}));
      return s;
    }
    engine.init(setup(0),rate);
    const packets=Array.from({length:6},(_,i)=>engine.packet(setup(i),rate));
    const packet=new Uint8Array(engine.bytes.buffer,e.packet(),e.packetSize());
    let seed=129;
    const noise=()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296)-.5;
    const left=Float32Array.from({length:128},noise), right=Float32Array.from({length:128},noise);
    const l=new Float32Array(128), r=new Float32Array(128), pcm=engine.audio;
    const time=new Float64Array(result.blocks), now=process.hrtime.bigint;
    let check=0;
    for (let i=-result.warmup;i<result.blocks;i++) {
      const t=now();
      if (i>=0 && i%173===0) {
        packet.set(packets[(i/173)%6]);
        e.compare(+(i%3!==0),+(i%5===0));
        engine.check(e.apply(0));
      }
      for(let j=0;j<128;j++){pcm[2*j]=left[j];pcm[2*j+1]=right[j];}
      engine.check(e.render(128));
      engine.check(e.mix(128));
      for(let j=0;j<128;j++){l[j]=pcm[2*j];r[j]=pcm[2*j+1];}
      const ns=Number(now()-t);
      if (i>=0) time[i]=ns/1e6;
      check+=l[i&127]+r[127-(i&127)];
    }
    if (!Number.isFinite(check) || e.status(0)!==(result.blocks+result.warmup)*128) throw Error('Invalid benchmark');
    time.sort();
    const at=p=>+time[Math.ceil(time.length*p)-1].toFixed(4);
    const run={build:name==='dse'?'Wasm SIMD':'Wasm scalar',rate,
      sha256:createHash('sha256').update(wasm).digest('hex'), memory:engine.bytes.length,
      state:e.stateSize(),p50:at(.5),p95:at(.95),p999:at(.999),max:at(1),
      late:time.filter(t=>t>=128000/rate).length};
    console.log(run);
    result.tests.push(run);
  }
}
writeFileSync('build/timing.json',JSON.stringify(result,null,2)+'\n');
