'use strict';
// Build a self-contained flash calendar. All labels and boundaries come from
// the same transform that supplies the live display, including tomorrow's rows.
const {payloadAt} = require('../boundary-service/planner.cjs');
const fs = require('node:fs');
const iso = ms => new Date(ms).toISOString().slice(0,10);
const day = 86400000;
async function get(path, query) {
  const url = new URL('https://www.hebcal.com/' + path);
  url.search = new URLSearchParams({cfg:'json', zip:'53216', ...query});
  const r = await fetch(url, {signal:AbortSignal.timeout(30000)});
  if (!r.ok) throw Error('Missing calendar input');
  return r.json();
}

async function inputs(start, end) {
  const calendar = await get('hebcal',{v:1,start:iso(start-day),end:iso(end+45*day),
    d:'on',s:'on',c:'on',M:'on',lg:'a',maj:'on',min:'on',mf:'on',nx:'on',ss:'on',mvch:'on',leyning:'off'});
  const times = {};
  // Zmanim API caps date ranges at 180 days.
  for (let t=start-day;t<=end+2*day;t+=175*day) {
    const chunk = await get('zmanim',{sec:1,start:iso(t),end:iso(Math.min(t+174*day,end+2*day))});
    for (const [k,v] of Object.entries(chunk.times)) Object.assign(times[k] ||= {},v);
  }
  return {IDX_0:{times}, IDX_1:calendar};
}

function compile(input, start, end) {
  const names = new Map([['',0]]), rows=[];
  const index = text => {
    if(!names.has(text)) names.set(text, names.size);
    return names.get(text);
  };
  const label = text => text.normalize('NFKD').replace(/[\u0300-\u036f]/g,'')
    .replace(/[’‘]/g,"'").replace(/[–—]/g,'-').replace(/[^ -~]/g,'').trim();
  for(let t=start;t<end;) {
    const p=payloadAt(input,t);
    if(!p.next_zman) throw Error('No next zman at '+new Date(t).toISOString());
    const next=Math.ceil(Date.parse(p.next_transition_at)/1000)*1000;
    if(!(next>t && next-t<=day)) throw Error('Invalid boundary');
    const [name,time]=p.next_zman;
    const following=p.times[1];
    const fields=[p.date, p.display_hdate || '', label(name), time,
      following ? label(following[0])+'   '+following[1] : '', p.next_day?'Tomorrow':'Today'];
    if(!fields[2] || fields.some(x=>x.length>52 || /[^ -~]/.test(x))) throw Error('Invalid row '+JSON.stringify(fields));
    const values=fields.map(index);
    if (rows.at(-1)?.values.join()!==values.join()) rows.push({from:t/1000,values});
    t=next;
  }
  if(!rows.length || names.size>=65536) throw Error('Invalid table');
  return {rows, names:[...names.keys()], end:end/1000};
}

function header({rows,names,end}) {
  return [
    '#pragma once','#include <stdint.h>',
    'struct Row { uint32_t from; uint16_t date, hebrew, name, clock, following, day; };',
    'static const char *const labels[] = {', ...names.map(x=>JSON.stringify(x)+','), '};',
    'static const Row schedule[] = {', ...rows.map(r=>'{'+[r.from,...r.values].join(',')+'},'), '};',
    'static const uint32_t expires = '+end+';', ''
  ].join('\n');
}
module.exports={inputs,compile,header};
if(require.main===module) (async()=>{
  const start=Date.parse(process.argv[2]+'T00:00:00Z'),end=Date.parse(process.argv[3]+'T00:00:00Z');
  if(!(end>start && end-start<=400*day)) throw Error('Expected start and exclusive end YYYY-MM-DD');
  const table=compile(await inputs(start,end),start,end);
  fs.writeFileSync(process.argv[4],header(table));
  console.log(table.rows.length+' intervals, '+table.names.length+' unique labels');
})();
