const test = require('node:test');
const assert = require('node:assert/strict');
const {Renderer,validFrame}=require('../boundary-service/renderer.cjs');
const {retryDelay}=require('../boundary-service/planner.cjs');
function fixture() {
  const png=Buffer.alloc(80);
  png.write('89504e470d0a1a0a',0,'hex');
  png.write('IHDR',12);
  png.writeUInt32BE(800,16);
  png.writeUInt32BE(480,20);
  png.write('IEND',72);
  return png;
}
test('remote frame needs a complete 800x480 PNG envelope',()=>{
  const valid=fixture();
  assert(validFrame(valid));
  assert(!validFrame(valid.subarray(0,70)));
  assert(!validFrame(Buffer.alloc(3000000)));
  valid.writeUInt32BE(600,16);
  assert(!validFrame(valid));
});
test('Mac frame does not open a local browser',async()=>{
  const renderer=new Renderer('',null,true);
  renderer.remote=async()=>fixture();
  renderer.screenshot=()=>assert.fail('local rendering');
  assert.equal((await renderer.image({})).source,'mac');
});
test('invalid or unavailable remote response falls back, cools down and recovers',async()=>{
  for(const fail of [()=>Buffer.alloc(0),()=>{throw new Error('Offline')}]) {
    const renderer=new Renderer('',null,true);
    let attempts=0;
    renderer.remote=()=>{attempts++;return fail()};
    renderer.screenshot=async()=>fixture();
    for(let i=0;i<2;i++) assert.equal((await renderer.image({})).source,'pi');
    assert.equal(attempts,1);
    renderer.remoteRetryAt=0;
    renderer.remote=async()=>fixture();
    assert.equal((await renderer.image({})).source,'mac');
  }
});
test('speculative rendering backs off without delaying urgent transitions',()=>{
  assert.deepEqual([1,2,3,4,5].map(n=>retryDelay(n,300000)),[15000,30000,60000,120000,120000]);
  assert.equal(retryDelay(5,63000),33000);
  assert.equal(retryDelay(5,NaN),30000);
});
