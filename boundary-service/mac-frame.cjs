// One SSH invocation, one offline frame. No listener, network fetch or saved input.
const { Renderer,validFrame }=require('./renderer.cjs');
const path=require('node:path');
async function main() {
  const chunks=[];
  let length=0;
  for await (const part of process.stdin) {
    length+=part.length;
    if(length>131072) throw new Error('Input too large');
    chunks.push(part);
  }
  const payload=JSON.parse(Buffer.concat(chunks).toString('utf8'));
  if(!payload || Array.isArray(payload) || typeof payload!=='object' ||
    (!payload.error && !Number.isFinite(Date.parse(payload.next_transition_at)))) throw new Error('Invalid display input');
  const renderer=new Renderer(path.join(__dirname,'../assets'),null);
  try {
    const png=await renderer.screenshot(payload);
    if(!validFrame(png)) throw new Error('Invalid output');
    process.stdout.write(png);
  } finally { await renderer.close(); }
}
main().catch(()=>{console.error('Zmanim frame failed');process.exitCode=1;});
