const {test} = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {Liquid} = require('../boundary-service/node_modules/liquidjs');
const liquid = new Liquid();
const layout = liquid.parse(fs.readFileSync(path.join(__dirname,'../plugins/zmanim/src/full.liquid'),'utf8'));
const candle = {name:'Candle Lighting', time:'4:09 PM'};
const sunset = {name:'Sunset', time:'4:26 PM'};
const plain = html => html.replace(/<style>[^]*?<\/style>/g,'').replace(/<[^>]+>/g,' ').replace(/\s+/g,' ');
function screen(overrides) {
  return liquid.renderSync(layout, {
    date:'Fri, January 1, 2027',period:'Erev Shabbos',next_zman:['CBJ Mincha','4:05 PM'],
    following_rows:[candle,sunset], shabbos_candles:candle.time, parasha_english:'Shemos',
    parasha_hebrew:'שמות', special_shabbos:'Shabbos Mevarchim Sh’vat', ...overrides
  });
}
test('Friday gives candles one clock, then the full width, then marks the time as past',()=>{
  const friday=screen({});
  assert.match(plain(friday),/CBJ Mincha 4:05 PM Next zman Candle Lighting 4:09 PM Today/);
  assert.equal(plain(friday).match(/4:09/g).length,1);
  assert.match(plain(friday),/Still ahead Sunset 4:26 PM/);
  const next=screen({next_zman:[candle.name,candle.time],following_rows:[sunset]});
  assert.match(next,/class="zm-screen candles"/);
  assert.equal(plain(next).match(/4:09/g).length,1);
  assert.match(plain(screen({following_rows:[sunset]})),/Earlier today/);
  assert.match(plain(screen({period:'Morning',following_rows:[]})),/Candle Lighting 4:09 PM Today/);
});
test('other mornings and Friday night have a schedule and icon-only weekly time',()=>{
  for(const [date,period] of [['Thu, December 31, 2026','Morning'],['Fri, January 1, 2027','Evening']]) {
    for(const special_shabbos of ['', 'Shabbos Mevarchim Sh’vat']) {
      const html=screen({date,period,special_shabbos,following_rows:[sunset]});
      assert.match(plain(html),/Next up Sunset 4:26 PM Shemos שמות (Mevarchim Sh’vat )?4:09 PM/);
      assert.doesNotMatch(plain(html),/Candle Lighting|Still ahead/i);
      assert.equal((html.match(/class="candicon"/g)||[]).length,1);
      assert.equal(plain(html).includes('Mevarchim'),!!special_shabbos);
    }
  }
});
test('calendar warnings and Chanukah flames survive the layout change',()=>{
  const frame=screen({date:'Tue, December 7, 2027',period:'Morning',calendar_expired:true,chanukah_candles:6});
  assert.equal(frame.match(/viewBox="0 0 12 31"/g).length,6);
  assert.match(plain(frame),/CBJ calendar needs updating/);
  assert.doesNotMatch(plain(screen({error:'No data'})),/4:09/);
});
