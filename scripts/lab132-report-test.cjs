// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const os=require('node:os');
const path=require('node:path');
const {report,summarize}=require('./lab132-report.cjs');
async function test(){
  assert.equal(summarize([]).presentBursts83ms,0);
  const dir=fs.mkdtempSync(path.join(os.tmpdir(),'lab132-'));
  const log=path.join(dir,'sample.log');
  try {
    fs.writeFileSync(log,[
      '[lab12] stage=present t_us=5 gap_us=200000',
      '[lab132] stage=prequeue t_us=10000000 gap_us=102000',
      '[lab12] stage=unit t_us=10003000 gap_us=102000',
      '[lab12] stage=present t_us=10110000 gap_us=120000',
      '[lab12] stage=present t_us=10220000 gap_us=110000',
      '[lab12] stage=present t_us=70100000 gap_us=150000',
      '[lab12] stage=present t_us=140000000 gap_us=57000',
      '[fgmeasure] vp_filter=14 present_rate=119.99 img_gap_p99_ms=17.1 gpu_avg_ms=3 recoveries_total=2',
      '[lab132] input_v=1 final_input=1 polling_hz=249.91 input_present_n=101 private_field=1234567'
    ].join('\r\n'));
    const r=await report(log);
    assert.equal(r.presentBursts83ms,2);
    assert.equal(r.near60sPairs,1);
    assert.equal(r.associatedGaps50ms.prequeue,1);
    assert.equal(r.medianPresentGapMs,135);
    assert.equal(r.recoveries,2);
    assert.equal(r.windowMedians[0].filter,'VSR Detail+');
    assert.deepEqual(r.input,{polling_hz:249.91,input_present_n:101});
    console.log('PASS warmup, grouping, periodicity, VSR filter and input field allowlist');
  } finally { fs.unlinkSync(log); fs.rmdirSync(dir); }
}
test().catch(err=>{console.error(err); process.exitCode=1;});
