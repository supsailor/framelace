// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
// node scripts/lab132-report.cjs [path-to-session.log ...]
// Read-only. Only aggregate numeric session metrics are printed.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const readline = require('node:readline');
const filters = ['Base','FSR','CNN8','CNN16','VSR VP','VSR fallback','VSR bypass',
  'Lanczos','Bilinear','NIS','1:1','NIS fallback','1:1 bypass','VSR Detail','VSR Detail+','CNN16 fallback'];
const stages = ['prequeue','unit','assembly','decoder','present'];
const median = arr => {
  const x = arr.filter(Number.isFinite).sort((a,b)=>a-b);
  return x.length ? +((x[Math.floor(x.length/2)] + x[(x.length-1)>>1])/2).toFixed(2) : null;
};
function summarize(events) {
  const bursts = [];
  for (const e of events.sort((a,b)=>a.t-b.t)) {
    let b = bursts.at(-1);
    if (!b || e.t-b.t > 300000) {
      b = {t:e.t};
      bursts.push(b);
    }
    b[e.stage] = Math.max(b[e.stage] || 0, e.gap);
  }
  const visible = bursts.filter(b=>b.present>=83333);
  const counts = {};
  for(const s of stages) counts[s] = visible.filter(b=>b[s]>=50000).length;
  let cursor=0, minutePairs=0;
  for (const b of visible) {
    while (b.t-visible[cursor].t>61000000) ++cursor;
    if (b.t-visible[cursor].t>=59000000) ++minutePairs;
  }
  return {presentBursts83ms:visible.length, near60sPairs:minutePairs,
    associatedGaps50ms:counts, medianPresentGapMs:median(visible.map(b=>b.present/1000))};
}
async function report(filename) {
  const events=[], groups=new Map();
  let first, input, recoveries;
  for await (const line of readline.createInterface({input:fs.createReadStream(filename),crlfDelay:Infinity})) {
    const m = line.match(/\bstage=(prequeue|unit|assembly|decoder|present) t_us=(\d+) gap_us=(\d+)/);
    if (m) {
      const t=+m[2], gap=+m[3];
      first ??= t;
      if (t-first>=5000000 && gap>=50000) events.push({stage:m[1],t,gap});
    }
    if (!line.includes('[fgmeasure]') && !line.includes('[lab132] input_v=1')) continue;
    const f = Object.fromEntries([...line.matchAll(/\b(\w+)=(-?\d+(?:\.\d+)?)/g)].map(v=>[v[1],+v[2]]));
    if (f.input_v===1) {
      input = {};
      for (const k of ['polling_hz','jitter_avg_us','processing_avg_us','queue_avg_us','dispatch_avg_us',
        'input_present_n','input_present_avg_us','input_present_p95ub_us','input_present_stalls','missed'])
        if(Number.isFinite(f[k])) input[k]=f[k];
    } else if (Number.isFinite(f.present_rate)) {
      const name=filters[f.vp_filter] || 'Other';
      if (!groups.has(name)) groups.set(name,[]);
      groups.get(name).push(f);
      recoveries=f.recoveries_total ?? recoveries;
    }
  }
  return {...summarize(events), recoveries, input, windowMedians:Array.from(groups,([filter,rows])=>({
    filter, windows:rows.length, fps:median(rows.map(r=>r.present_rate)),
    p99GapMs:median(rows.map(r=>r.img_gap_p99_ms)), gpuMs:median(rows.map(r=>r.gpu_avg_ms)),
    clientMs:median(rows.map(r=>r.lat_avg_ms))}))};
}
async function main(files) {
  if (!files.length) {
    const dir=path.join(process.env.APPDATA || '.', 'Framelace','Framelace','log');
    const latest=fs.readdirSync(dir).filter(x=>/^framelace_session_[\d_-]+\.log$/.test(x)).sort().at(-1);
    if (!latest) throw Error('missing log');
    files.push(path.join(dir,latest));
  }
  for(const file of files) console.log(JSON.stringify(await report(file),null,2));
}
if (require.main===module) main(process.argv.slice(2)).catch(()=>{console.error('Cannot read session log. Supply a valid file path.');process.exitCode=1;});
module.exports={summarize,report};
