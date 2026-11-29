const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

test('startup fallback renders the intended Unicode punctuation', async () => {
  const source = fs.readFileSync(path.join(__dirname, '../boundary-service/server.cjs'), 'utf8');
  const call = source.match(/await renderer\.render\(\{error:[^\r\n]+\},tmp\);/);
  assert.ok(call, 'startup fallback render call must exist');
  let payload;
  await vm.runInNewContext(`(async () => { ${call[0]} })()`, {
    renderer: { render(value) { payload = value; } },
    tmp: 'fallback.png',
  });
  assert.equal(payload.error, 'Refresh delayed. Reconnecting\u2026');
  assert.equal(payload.current_time, '\u2014');
});
