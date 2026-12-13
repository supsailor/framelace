/** node scripts/lab12.cjs SESSION.log | one session per invocation */
const fs = require('node:fs');
const readline = require('node:readline');
const assert = require('node:assert/strict');

function parse(line) {
  const match = /\[lab12\] stage=(unit|assembly|decoder|present) t_us=(\d+) gap_us=(\d+)(?: frame=(\d+))?(?: failed=([01]))?/.exec(line);
  if (!match) return;
  const [,stage,t,g,frame,failed] = match;
  if (![+t,+g].every(Number.isSafeInteger) || +g > +t) return;
  return {stage, start:+t-g, end:+t, ms:g/1000, frame, failed:failed==='1'};
}

// Temporal overlap is evidence only. A present timestamp may be submission time.
function correlate(events) {
  events.sort((a,b)=>a.start-b.start);
  const out=[];
  let first=0;
  for (const p of events) {
    if (p.stage !== 'present') continue;
    while (first<events.length && events[first].end<=p.start) first++;
    const related=[];
    for (let i=first;i<events.length && events[i].start<p.end;i++) {
      const e=events[i];
      if (e.stage!=='present' && e.end>p.start) related.push(e);
    }
    out.push({present:p, overlapping:related, evidence:related.length?'overlap':'unknown'});
  }
  return out;
}

async function main(path) {
  if (path==='--test') {
    for (const gap of [50001,100000,300000]) {
      const event=(stage,t)=>parse('[lab12] stage='+stage+' t_us='+t+' gap_us='+gap);
      const p=event('present',900000);
      const a=event('unit',880000);
      const d=event('decoder',890000);
      assert.deepEqual(correlate([p,d,a])[0].overlapping,[a,d]);
      assert.equal(correlate([p,event('unit',p.start)])[0].evidence,'unknown');
      assert.equal(correlate([p,event('decoder',1200000)])[0].evidence,'unknown');
    }
    assert.equal(parse('[lab12] stage=assembly t_us=123 gap_us=2 frame=65535 failed=1').failed,true);
    assert.equal(parse('[lab12] stage=unit t_us=1 gap_us=100'),undefined);
    assert.equal(parse('[fgmeasure] img_gap_max_ms=101'),undefined);
    console.log('Lab 12 correlation tests passed');
    return;
  }
  if (!path) throw Error('Expected a single session log or --test');
  const events=[];
  for await (const line of readline.createInterface({input:fs.createReadStream(path),crlfDelay:Infinity})) {
    const e=parse(line);
    if(e) events.push(e);
  }
  console.log(JSON.stringify({eventCount:events.length, gaps:correlate(events),
    status:events.length?'events recorded':'no Lab 12 events, coverage unknown'},null,2));
}
main(process.argv[2]).catch(e=>{console.error(e.message);process.exitCode=1;});
