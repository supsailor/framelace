'use strict';
// Local dashboard. Only numeric summaries are embedded. No remote dependencies.
const fs=require('node:fs'),path=require('node:path');
const root=process.argv[2]||path.join(process.env.LOCALAPPDATA,'Framelace','Framelace','Lab121');
const out=path.resolve(process.argv[3]||'Lab121.html');
const sessions=[];
const profiles=new Map();
const num=x=>Number.isFinite(x)?+x.toFixed(2):null;
function add(file,profile){
 const match=/^framelace_session_(\d{4}-\d\d-\d\d)_(\d\d)-(\d\d)-(\d\d)-\d+(?:\.summary|\.short)?\.json$/.exec(path.basename(file));
 if(!match)return;
 let v;
 try{v=JSON.parse(fs.readFileSync(file,'utf8'));}catch{return;}
 if(!v || typeof v!=='object')return;
 if(!profiles.has(profile))profiles.set(profile,profiles.size+1);
 const sec=num(v.seconds);
 if(!sec)return;
 let groups=v.windows?.map?.(w=>w.events);
 if(!groups && /\.(summary|short)\.json$/.test(file)){
   try{groups=JSON.parse(fs.readFileSync(file.replace(/\.(summary|short)\.json$/,'.trace.json'),'utf8'));}catch{}
 }
 const phases={unit:0,decoder:0,assembly:0};
 const peaks=[];
 for(const group of Array.isArray(groups)?groups:[]){
   if(!Array.isArray(group))continue;
   const events=group.filter(e=>e&&Number.isFinite(e.end??e.sec)).map(e=>({
     stage:e.kind??e.stage,end:e.end??e.sec,ms:e.ms??e.gap_us/1000
   }));
   for(const e of events.filter(e=>e.stage==='present'&&e.ms>100)){
     for(const stage of Object.keys(phases)){
       if(events.some(x=>x.stage===stage && x.end>e.end-e.ms/1000 && x.end-x.ms/1000<e.end))phases[stage]++;
     }
     peaks.push([num(e.end),num(e.ms)]);
   }
 }
 peaks.sort((a,b)=>b[1]-a[1]);
 const input=v.input?.input_v===1 ? {
   hz:num(v.input.polling_hz),missed:num(v.input.missed),pending:num(v.input.pending),
   rows:['poll','jitter','processing','queue','dispatch','input_present'].map(key=>
     ['n','avg_us','p95ub_us','max_us','stalls'].map(k=>num(v.input[key+'_'+k])))
 }:null;
 sessions.push({input,phases,peaks:peaks.slice(0,5),traced:peaks.length,date:match[1]+' '+match.slice(2,5).join(':'),profile:profiles.get(profile),
 build:v.build==='12.1.1'?'12.1.1':num(Number(v.build)),seconds:sec,hz:num(v.image_hz??v.updatesHz),lat:num(v.client_ms??v.clientMeanMs),
 n:num(v.gaps100??v.over100),max:num(v.worst_ms??v.worstMs),p:num(v.pattern?.period_s??v.pattern?.period),
 ok:num(v.pattern?.validation_hits??v.pattern?.validation?.hits),all:num(v.pattern?.validation_count??v.pattern?.validation?.total),
 incomplete:v.final===false,rate:num(v.received_mbps),dropped:num(v.dropped)});
}
for(const d of fs.readdirSync(root,{withFileTypes:true})){
 if(d.isDirectory()&&/^[a-f0-9]{1,16}$/.test(d.name)){
   for(const f of fs.readdirSync(path.join(root,d.name)))add(path.join(root,d.name,f),d.name);
 }else if(d.isFile())add(path.join(root,d.name),'legacy');
}
sessions.sort((a,b)=>b.date.localeCompare(a.date));
const page=`<!doctype html><html lang="ru"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Framelace RTX · История</title>
<style>body{background:#0d1018;color:#edf2ff;font:16px/1.5 system-ui;margin:5vw auto;width:min(94%,1150px)}header{color:#93baff;letter-spacing:2px;font-weight:700}h1{font-size:clamp(28px,4vw,48px);letter-spacing:-.04em;margin:12px 0}select{font:inherit;color:inherit;background:#202736;border:1px solid #485671;border-radius:8px;padding:8px}article{background:#151b27;padding:22px;border-radius:16px;margin:18px 0}section{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:16px}b{display:block;color:#86e6cf;font-size:26px}small,p{color:#b4c2db}h2{font-size:18px}p{margin-bottom:0}footer{margin-top:32px;color:#99aac5}</style>
<header>FRAMELACE RTX · LAB 12.1</header><h1>История стриминга</h1>
<label>Профиль <select id="filter"><option value="0">Все</option></select></label>
<main></main><footer>Частота обновления учитывает генерацию кадров. Задержка измерена внутри клиента. Период оценён на первой половине сессии, совпадения проверены на второй. Прочерк означает отсутствие данных.</footer>
<script>
const data=${JSON.stringify(sessions)};
const filter=document.querySelector('select');
for(let id of new Set(data.map(s=>s.profile)))filter.add(new Option('№ '+id,id));
function draw(){
 const main=document.querySelector('main');main.replaceChildren();
 for(let s of data.filter(x=>!+filter.value||x.profile===+filter.value)){
  const a=document.createElement('article');
  const h=document.createElement('h2');h.textContent=s.date+' · '+Math.floor(s.seconds/60)+' мин '+Math.floor(s.seconds%60)+' с · Lab '+s.build+' · № '+s.profile+(s.incomplete?' · неполная запись':'');a.append(h);
  const grid=document.createElement('section');
  for(const [k,v] of [['Обновлений/с',s.hz],['Задержка, мс',s.lat],['Пауз >100 мс',s.n],['Таких пауз/мин',s.n==null?null:(60*s.n/s.seconds).toFixed(2)],['Максимум, мс',s.max],['Последний замер, Мбит/с',s.rate]]){
   const el=document.createElement('div'),b=document.createElement('b'),label=document.createElement('small');b.textContent=v??'—';label.textContent=k;el.append(b,label);grid.append(el)
  }
  a.append(grid);const note=document.createElement('p');note.textContent=(s.p?'Цикл '+s.p+' с · совпадений при проверке '+s.ok+' из '+s.all+'.':'Периодичность не подтверждена.')+(s.dropped?' Пропущено событий: '+s.dropped:'');a.append(note);main.append(a)
  if(s.input){
   const desc=document.createElement('p');
   desc.textContent='Опрос SDL '+s.input.hz+' Гц · пропущено замеров '+s.input.missed+' · ожидают кадра '+s.input.pending;
   const table=document.createElement('table');
   table.style.cssText='width:100%;text-align:right;font-variant-numeric:tabular-nums';
   const header=table.insertRow();
   for(const name of ['Этап','Замеров','Среднее, мс','p95 ≤ мс','Макс., мс','Задержек']){
    header.insertCell().textContent=name;
   }
   s.input.rows.forEach(([n,avg,p95,max,stalls],i)=>{
    const row=table.insertRow();
    const label=['Интервал опроса','Отклонение от 4 мс','Обработка','Очередь','Отправка','Ввод → Present'][i];
    for(const value of [label,n,...[avg,p95,max].map(v=>n && v!=null?(v/1000).toFixed(3):'—'),stalls])
      row.insertCell().textContent=value??'—';
   });
   const info=document.createElement('p');
   info.textContent='Ввод → Present измеряет время до ближайшего завершения показа кадра, включая сгенерированный. Реакция игры на команду может появиться позже. Пороги по строкам в мс — 16, 12, 8, 8, 4, 33.';
   a.append(desc,table,info);
  }
  if(s.traced){
   const p=document.createElement('p');
   p.textContent='Из '+s.traced+' длинных пауз совпали по времени с разрывом на входе декодера — '+s.phases.decoder+', при получении пакетов — '+s.phases.unit+', при сборке — '+s.phases.assembly+'. Причина по одному совпадению не определяется.';
   const peaks=document.createElement('p');
   peaks.textContent='Самые длинные паузы от начала записи · '+s.peaks.map(([sec,ms])=>Math.floor(sec/60)+':'+String(Math.floor(sec%60)).padStart(2,'0')+' — '+Math.round(ms)+' мс').join('  ·  ');
   a.append(p,peaks);
  }
 }
 if(!main.children.length)main.textContent='Пока нет сохранённых сессий.';
}
filter.onchange=draw;draw();
</script></html>`;
fs.writeFileSync(out,page);
console.log(sessions.length+' sessions');
