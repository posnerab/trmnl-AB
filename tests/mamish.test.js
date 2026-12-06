const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { applyMamish } = require('../boundary-service/mamish.cjs');
const now = Date.parse('2026-11-15T16:00:00Z');
const weather = (feelsLike = 40, time = now) => ({
  temperature: 40, feelsLike, time: new Date(time).toISOString(),
});
const payload={next_transition_at:'2026-11-15T18:00:00Z',lunar:{name:'Waxing crescent'},next_zman:['Tefilla','9:59 AM']};
test('tile shows the Weather Mamish score and native clothing label at each cutoff', () => {
  for (const [feels, score, label] of [
    [80, 0, 'Light clothing'], [79.9, 0, 'Light layers'],
    [49, 29, 'Light layers'], [48.9, 30, 'Light jacket'],
    [37.4, 47, 'Light jacket'], [37.3, 48, 'Jacket + hat'],
    [25.8, 65, 'Jacket + hat'], [25.7, 66, 'Winter coat'],
    [15.5, 81, 'Winter coat'], [15.4, 82, 'Winter gear'],
  ]) {
    const tile = applyMamish(payload, weather(feels), now).mamish;
    assert.equal(tile.score, score);
    assert.equal(tile.label, label);
  }
  assert.equal(applyMamish(payload, weather(null), now), payload);
});
test('a fresh score and the moon share every quarter of the hour', () => {
  for (const minute of [0, 15, 30, 45, 59]) {
    const result = applyMamish(payload, weather(), now + minute * 60000);
    assert.equal(result.mamish.label, 'Light jacket');
    assert.match(result.mamish.gauge, new RegExp('>' + result.mamish.score + '</text>'));
    assert.doesNotMatch(result.mamish.gauge, /<path/);
    assert.deepEqual(result.lunar, payload.lunar);
    assert.equal(result.next_transition_at, '2026-11-15T17:00:00.000Z');
  }
});
test('zman boundary takes priority and a score expires instead of showing stale data',()=>{
  assert.equal(applyMamish({...payload,next_transition_at:'2026-11-15T16:02:00Z'},weather(),now).next_transition_at,'2026-11-15T16:02:00.000Z');
  const old=weather(40, now-3590000);
  assert.equal(applyMamish(payload,old,now).next_transition_at,'2026-11-15T16:00:10.000Z');
  assert.equal(applyMamish(payload,old,now+10000),payload);
  assert.equal(applyMamish(payload,{},now),payload);
});
test('pinned score is identical to Weather Mamish canonical source when sibling is present',()=>{
  const canonical=path.resolve(__dirname,'../../abie.live/weather-mamish/score.js');
  if(fs.existsSync(canonical)) assert.equal(fs.readFileSync(canonical,'utf8'),fs.readFileSync(path.resolve(__dirname,'../boundary-service/vendor/weather-mamish/score.js'),'utf8'));
});
