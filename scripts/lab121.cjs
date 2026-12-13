'use strict';
// Lab 12.1 offline and session watcher. No video, host names or raw messages.
const fs=require('node:fs'), path=require('node:path');
const assert=require('node:assert/strict');
const mod=(n,p)=>((n%p)+p)%p;
const delta=(x,y,p)=>mod(x-y+p/2,p)-p/2;

function detect(times,start,end) {
  const mid=(start+end)/2;
  const train=times.filter(t=>t<mid), test=times.filter(t=>t>=mid);
  if(train.length<5 || test.length<3) return null;
  const fits=[];
  for(const period of [15,30,60,120]){
    const phases=train.map(t=>mod(t,period));
    const bins=Array(period*10).fill(0);
    for(const phase of phases) bins[Math.floor(phase*10)%bins.length]++;
    let best=-1, center=0;
    for(let i=0;i<bins.length;i++){
      let hits=0;
      for(let j=-10;j<=10;j++) hits+=bins[mod(i+j,bins.length)];
      if(hits>best){best=hits;center=(i+0.5)/10;}
    }
    const deviations=phases.map(t=>delta(t,center,period)).filter(d=>Math.abs(d)<=1.05).sort((a,b)=>a-b);
    const phase=mod(center+deviations[Math.floor(deviations.length/2)],period);
    function score(list,lo,hi){
      const cycles=new Set();
      let hits=0;
      for(const t of list){
        const k=Math.round((t-phase)/period);
        if(Math.abs(t-phase-k*period)<=1){hits++;cycles.add(k);}
      }
      const windows=Math.ceil((hi-phase)/period)-Math.ceil((lo-phase)/period);
      return {hits,total:list.length,cycles:cycles.size,windows,
        coverage:cycles.size/Math.max(1,windows)};
    }
    const fit=score(train,start,mid);
    if(fit.cycles>=5 && fit.hits>=0.7*train.length)
      fits.push({period,phase,fit,score,rank:fit.coverage*fit.hits});
  }
  // Choose period without using the held-out segment.
  const winner=fits.sort((a,b)=>b.rank-a.rank)[0];
  if(!winner)return null;
  const {period,phase,fit}=winner;
  const validation=winner.score(test,mid,end);
  if(validation.cycles<3 || validation.hits<0.7*test.length)return null;
  return {period,phaseFromStartSec:mod(phase-start,period),fit,validation};
}

function report(lines){
  const events=[],counts={};
  let input=null;
  let first,last,offset,updates=0,duration=0,lat=0,samples=0,build=null;
  for(const line of lines){
    const stamp=/^\[(\d{4}-\d\d-\d\d) (\d\d:\d\d:\d\d):(\d{3})/.exec(line);
    if(!stamp)continue;
    const t=Date.parse(stamp[1]+'T'+stamp[2]+'.'+stamp[3]+'Z')/1000;
    first??=t; last=t;
    if(line.includes('[lab121] input_v=1 ') && !input?.final_input){
      input={};
      for(const [,key,value] of line.matchAll(/ (\w+)=([0-9.]+)/g)){
        if(/^(?:input_v|final_input|missed|pending|polling_hz|(?:poll|jitter|processing|queue|dispatch|input_present)_(?:n|avg_us|p95ub_us|max_us|stalls))$/.test(key) && Number.isFinite(+value))input[key]=+value;
      }
      build='12.1.1';
    }
    if(t-first<10)continue;
    const m=/\[lab12\] stage=(unit|assembly|decoder|present) t_us=(\d+) gap_us=(\d+)/.exec(line);
    let kind=m?.[1];
    if(m)offset??=t-Number(m[2])/1e6;
    else if(line.includes('waiting for IDR frame'))kind='wait';
    else if(line.includes('Received IDR frame'))kind='resume';
    else if(line.includes('[E] FEC failed'))kind='fec';
    else if(line.includes('[fgmeasure]')){
      const f=Object.fromEntries([...line.matchAll(/(\w+)=([\d.]+)/g)].map(v=>[v[1],+v[2]]));
      build=f.lab_patch===1?'12.1.1':f.lab;
      if(f.present_rate>0 && f.presents>0 && f.img_n>=0){
        duration+=f.presents/f.present_rate;updates+=f.img_n;
      }
      if(f.lat_n>0 && Number.isFinite(f.lat_avg_ms)){samples+=f.lat_n;lat+=f.lat_n*f.lat_avg_ms;}
    }
    if(!kind)continue;
    const end=m?Number(m[2])/1e6+offset-first:t-first;
    const ms=m?Number(m[3])/1000:0;
    if(end-ms/1000<0)continue;
    counts[kind]=(counts[kind]||0)+1;
    events.push({kind,end,ms,start:end-ms/1000});
  }
  if(first===undefined)return null;
  events.sort((a,b)=>a.start-b.start);
  const gaps=events.filter(e=>e.kind==='present'&&e.ms>50);
  const big=gaps.filter(e=>e.ms>100);
  const onsets=[];
  for(const e of big)if(!onsets.length || e.start-onsets.at(-1)>1)onsets.push(e.start);
  const windows=[];
  for(const e of events){
    if(!['present','fec','wait'].includes(e.kind))continue;
    const prev=windows.at(-1);
    if(prev && e.start-2<=prev.to)prev.to=Math.max(prev.to,e.end+2);
    else windows.push({from:e.start-2,to:e.end+2});
  }
  let i=0;
  for(const w of windows){
    while(i<events.length && events[i].end<w.from)i++;
    w.events=[];
    for(let j=i;j<events.length && events[j].start<=w.to;j++)
      if(events[j].end>=w.from)w.events.push(events[j]);
    w.partial=w.to>last-first || w.from<10;
  }
  return {schema:1,build,input,seconds:last-first,counts,updatesHz:duration?updates/duration:null,
    clientMeanMs:samples?lat/samples:null,over100:big.length,over200:big.filter(e=>e.ms>200).length,
    worstMs:Math.max(0,...gaps.map(e=>e.ms)),incidents100:onsets.length,
    pattern:detect(onsets,10,last-first),windows};
}
module.exports={report,detect};

const {spawn}=require('node:child_process');
const logDir=path.join(process.env.APPDATA||'.','Framelace','Framelace','log');
const history=path.join(process.env.LOCALAPPDATA||'.','Framelace-Lab121','reports');
const valid=/^framelace_session_\d{4}-\d\d-\d\d_\d\d-\d\d-\d\d-\d+\.log$/;
async function analyze(file,outDir,state={keep:[],offset:0,tail:''},final=true){
  const {keep}=state;
  for await (const chunk of fs.createReadStream(file,{start:state.offset})){
    const lines=(state.tail+chunk.toString('latin1')).split('\n');
    state.tail=lines.pop().slice(-4096);
    state.offset+=chunk.length;
    for(const line of lines){
      if(keep.length>=100000)throw Error('Event capacity exceeded');
      if((!keep.length && /^\[\d{4}-/.test(line)) || /\[(lab12|lab121|fgmeasure)\]|FEC failed|waiting for IDR frame|Received IDR frame/.test(line))keep.push(line.slice(0,4096));
    }
  }
  const data=report(final && state.tail ? keep.concat(state.tail) : keep);
  if(!data || data.build==null)return;
  fs.mkdirSync(outDir,{recursive:true});
  const name=path.basename(file,'.log');
  const target=path.join(outDir,name+'.json');
  const tmp=target+'.'+process.pid+'.tmp';
  fs.writeFileSync(tmp,JSON.stringify(data,(k,v)=>typeof v==='number'?+v.toFixed(6):v,2));
  fs.renameSync(tmp,target);
  const {windows,...summary}=data;
  return {...summary,groups:windows.length};
}
async function watch(exe,args=[]){
  const started=Date.now()-2000;
  let closed=false;
  const child=spawn(exe,args,{cwd:path.dirname(exe),stdio:'ignore'});
  child.on('exit',()=>{closed=true;});
  child.on('error',e=>{closed=true;console.error(e.message);});
  const seen=new Map();
  do{
    const final=closed;
    try{
      for(const name of fs.readdirSync(logDir).filter(n=>valid.test(n))){
        const file=path.join(logDir,name);
        const stat=fs.statSync(file);
        if(stat.birthtimeMs<started)continue;
        if(!seen.has(name)) seen.set(name,{keep:[],offset:0,tail:''});
        await analyze(file,history,seen.get(name),final);
      }
    }catch(e){if(e.code!=='ENOENT')console.error(e.message);}
    if(final)break;
    await new Promise(resolve=>setTimeout(resolve,closed?0:1000*10));
  }while(true);
}
function test(){
  let seed=81;
  function random(){seed=(1664525*seed+1013904223)>>>0;return seed/4294967296;}
  for(const period of [15,30,60,120]){
    const series=Array.from({length:40},(_,i)=>i*period+3+random()*0.1).filter((_,i)=>i%5);
    assert.equal(detect(series,0,40*period).period,period);
    assert.equal(detect(series.map((t,i)=>i<16?t:t+5),0,40*period),null);
  }
  let fp=0;
  for(let i=0;i<100;i++)
    if(detect(Array.from({length:40},()=>random()*3000).sort((a,b)=>a-b),0,3000))fp++;
  assert.ok(fp<=5);
  const line=(sec,msg)=>'[2026-01-01 10:00:'+sec+':000000] [I] '+msg;
  const fixture=[line(10,'start'),line(11,'[lab12] stage=present t_us=1000000 gap_us=200000'),
    line(22,'[E] FEC failed'),line(22,'waiting for IDR frame'),line(23,'Received IDR frame'),
    line(23,'[lab12] stage=present t_us=13000000 gap_us=150000'),line(30,'end')];
  const result=report(fixture);
  assert.equal(result.windows.length,1);
  assert.equal(result.windows[0].events.length,4);
  assert.equal(result.over100,1);
  assert.equal(result.windows[0].partial,false);
  assert.equal(report([]),null);
  console.log('PASS: periods, skipped cycles, phase shift, startup, merge, empty, false positives '+fp+'/100');
}
if(require.main===module){
  const [mode,arg,out]=process.argv.slice(2);
  if(mode==='--test')test();
  else if(mode==='--watch' && arg)watch(path.resolve(arg),process.argv.slice(4)).catch(e=>{console.error(e);process.exitCode=1;});
  else if(mode==='--report' && arg)analyze(arg,out||history).then(console.log).catch(e=>{console.error(e);process.exitCode=1;});
  else throw Error('Expected --test, --watch EXE or --report LOG [DIR]');
}
