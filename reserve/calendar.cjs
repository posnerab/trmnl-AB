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
  const clean = s => (s || '').normalize('NFKD').replace(/[\u0300-\u036f]/g,'')
    .replace(/[’‘]/g,"'").replace(/[–—]/g,'-').replace(/·/g,' / ').replace(/ +/g,' ').trim();
  // The panel draws one glyph at a time. Only the two entirely Hebrew fields
  // need visual order, and their punctuation stays with the Hebrew letters.
  const rtl = s => [...(s || '').replace(/[\u0591-\u05c7]/g,'')].reverse().join('');
  const cbj = require('../../shared/cbj_calendar/schedule.json');
  const local = new Intl.DateTimeFormat('sv-SE',{timeZone:'America/Chicago'});
  const clock = v => (Number(v.slice(0,2))%12 || 12)+v.slice(2)+(Number(v.slice(0,2))<12?' AM':' PM');
  for(let t=start;t<end;) {
    const p=payloadAt(input,t);
    if(!p.next_zman) throw Error('No next zman at '+new Date(t).toISOString());
    const next=Math.ceil(Date.parse(p.next_transition_at)/1000)*1000;
    if(!(next>t && next-t<=day)) throw Error('Invalid boundary');
    const [name,time]=p.next_zman;
    const key=local.format(t);
    const holiday=p.holiday && p.holiday.detail!=='Today' ? p.holiday.name+' / '+p.holiday.detail : '';
    const services=[];
    const add=(title,values)=>{if(values?.length) services.push(title+' '+values.map(clock).join(', '));};
    add('Mincha',cbj.mincha[key]);
    for(const [field,title] of [['maariv','Maariv'],['havdalah','Havdalah']])
      if(cbj[field][key]) add(title,[cbj[field][key]]);
    const shacharis=cbj.special_services[key]?.map(x=>x.clock);
    // Hebcal's sunset-aware labels take precedence over civil-date aliases
    // (e.g. Shira/Shirah and Shevat/Sh'vat). Avoid repeating the weekly note.
    const notes=(p.today_notes||'').split(' · ').filter(x=>x && !p.special_shabbos?.includes(x));
    if(!notes.length && !p.special_shabbos && p.holiday?.detail==='Today') notes.push(p.holiday.name);
    if(p.chanukah_candles) notes.push(p.chanukah_candles+' candle'+(p.chanukah_candles>1?'s':''));
    const lines=[services.join(' / ')];
    if(shacharis) lines.push('Shacharis '+shacharis.map(clock).join(', '));
    for(const w of cbj.kiddush_levana) if(key>=w.start_date && key<=w.end_date)
      lines.push('Kiddush Levana '+w.start_date.slice(5)+' '+clock(w.start_clock)+' - '+w.end_date.slice(5)+' '+clock(w.end_clock));
    // After the last event, use the empty right column for tomorrow's
    // morning rows. 08:00 UTC is before the first Milwaukee morning event.
    const preview=p.times.length===1 && !p.next_day;
    const ahead=preview ? payloadAt(input,Date.parse(key)+day+8*3600000).times : p.times.slice(1);
    const fields=[p.date,p.display_hdate,name,time,p.period.toUpperCase(),rtl(p.hdate_hebrew),
      p.parasha_english,rtl(p.parasha_hebrew),p.shabbos_candles,p.special_shabbos,
      notes.join(' / '),holiday,lines[0]||holiday||p.special_shabbos||p.display_hdate,
      lines.slice(1).join(' / '),...Array.from({length:5},(_,i)=>[ahead[i]?.[0],ahead[i]?.[1]]).flat()].map(clean);
    if(!fields[2] || fields.some(x=>x.length>180)) throw Error('Invalid row '+JSON.stringify(fields));
    const values=[...fields.map(index),preview?2:Number(!!p.next_day),ahead.length,Number(!!services.length)];
    if (rows.at(-1)?.values.join()!==values.join()) rows.push({from:t/1000,values});
    t=next;
  }
  if(!rows.length || names.size>=65536) throw Error('Invalid table');
  return {rows, names:[...names.keys()], end:end/1000};
}

function header({rows,names,end}) {
  return [
    '#pragma once','#include <stdint.h>',
    'struct Row { uint32_t from; uint16_t date, hebrew, name, clock, period, hdate, parasha, reading, candles, special, today, holiday, detail, extra, ahead[10], tomorrow, count, cbj; };',
    'static const char *const labels[] = {', ...names.map(x=>JSON.stringify(x)+','), '};',
    'static const Row schedule[] = {', ...rows.map(({from,values:v})=>'{'+[from,...v.slice(0,14),'{'+v.slice(14,24).join(',')+'}',...v.slice(24)].join(',')+'},'), '};',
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
