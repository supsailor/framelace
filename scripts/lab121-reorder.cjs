'use strict';
// Offline-only policy evaluation. Times are integer microseconds.
// A trace row describes an incomplete frame at the existing flush decision.
// readyAfterUs is null for loss. An arrival after flush requires a replay trace.
const assert=require('node:assert/strict');
const fs=require('node:fs');
function evaluate(rows,budget){
  const waits=[];
  let lost=0, recovered=0, wasted=0;
  for(const row of rows){
    const {readyAfterUs:r,slackUs:s,backlog,reset}=row;
    if(!(r===null||Number.isSafeInteger(r)&&r>=0)||!(s===null||Number.isSafeInteger(s)))throw Error('invalid trace');
    const limit=backlog||reset||s===null?0:Math.min(budget,Math.max(0,s));
    const hold=r===null?limit:Math.min(limit,r);
    waits.push(hold);
    if(r===null||r>limit){lost++;wasted+=hold;}
    else if(r>0)recovered++;
  }
  waits.sort((a,b)=>a-b);
  return {budget,frames:rows.length,lost,recovered,wasted,p95AddedUs:waits[Math.ceil(waits.length*.95)-1]??null};
}
function retries(waitMs,fast){
  let count=0;
  for(let at=fast?250:1000;at<waitMs;at+=fast&&count===1?500:1000)count++;
  return count;
}
function test(){
  for(const fast of [true,false])assert.deepEqual([90,186,205,231,249,251,800].map(w=>retries(w,fast)),fast?[0,0,0,0,0,1,2]:[0,0,0,0,0,0,0]);
  const rows=[0,250,750,1500,2500,null,100000,300000].map(readyAfterUs=>({readyAfterUs,slackUs:4000}));
  const reports=[0,500,1000,2000].map(b=>evaluate(rows,b));
  assert.deepEqual(reports.map(x=>x.recovered),[0,1,2,3]);
  assert.deepEqual(reports.map(x=>x.p95AddedUs),[0,500,1000,2000]);
  for(const extra of [{slackUs:null},{slackUs:-10},{backlog:true},{reset:true}])
    assert.equal(evaluate([{readyAfterUs:500,slackUs:2000,...extra}],2000).p95AddedUs,0);
  assert.equal(evaluate([{readyAfterUs:500,slackUs:100}],2000).p95AddedUs,100);
  assert.equal(evaluate([{readyAfterUs:0,slackUs:5000}],2000).p95AddedUs,0);
  console.table(reports);
}
if(process.argv[2]==='--test')test();
else {
  const rows=JSON.parse(fs.readFileSync(process.argv[2],'utf8'));
  console.log(JSON.stringify([0,500,1000,2000].map(b=>evaluate(rows,b)),null,2));
}
