const fs = require('node:fs/promises');
const path = require('node:path');
const { execFile } = require('node:child_process');
const { randomBytes } = require('node:crypto');

// Send a single bounded display payload over the Pi's existing host-key-pinned
// SSH connection. Never pass along the source helper's credential environment.
function remoteFrame(payload) {
  const data=Buffer.from(JSON.stringify(payload));
  if(data.length>131072) throw new Error('Display payload too large');
  return new Promise((resolve,reject)=>{
    const child=execFile('/usr/bin/ssh',[
      '-T','-o','BatchMode=yes','-o','StrictHostKeyChecking=yes','-o','ConnectTimeout=4',
      '-o','ForwardAgent=no','-o','ClearAllForwardings=yes','-o','ControlMaster=no','-o','ControlPath=none',
      'abie-mini','/opt/homebrew/bin/node "$HOME/.local/share/trmnl-render/current/boundary-service/mac-frame.cjs"'
    ], {timeout:30000, maxBuffer:2*1024*1024, encoding:'buffer',
        env:{HOME:process.env.HOME,PATH:'/usr/bin:/bin'}},
    (error,png)=>error?reject(error):resolve(png));
    child.stdin.on('error',reject);
    child.stdin.end(data);
  });
}
function validFrame(png) {
  return Buffer.isBuffer(png) && png.length>64 && png.length<=2*1024*1024 &&
    png.subarray(0,8).equals(Buffer.from('89504e470d0a1a0a','hex')) &&
    png.toString('ascii',12,16)==='IHDR' && png.readUInt32BE(16)===800 && png.readUInt32BE(20)===480 &&
    png.toString('ascii',png.length-8,png.length-4)==='IEND';
}

class Renderer {
  constructor(assets, chromiumPath, offload=false) {
    this.assets=assets;
    this.chromiumPath=chromiumPath;
    this.offload=offload;
    this.remote=remoteFrame;
    this.remoteRetryAt=0;
  }
  async open() {
    const { Liquid }=require('liquidjs');
    this.liquid=new Liquid();
    const { chromium, webkit } = require('playwright-core');
    this.css = await fs.readFile(path.join(this.assets,'plugins.css'),'utf8');
    this.js = await fs.readFile(path.join(this.assets,'plugins.js'),'utf8');
    this.markup = await fs.readFile(path.join(__dirname,'../plugins/zmanim/src/full.liquid'),'utf8');
    this.browser = this.chromiumPath
      ? await chromium.launch({ executablePath:this.chromiumPath, headless:true, args:['--disable-dev-shm-usage'], chromiumSandbox:true,
          env:{HOME:process.env.HOME,PATH:'/usr/bin:/bin',LANG:'C.UTF-8'} })
      : await webkit.launch({headless:true});
    this.page = await this.browser.newPage({ viewport:{width:800,height:480}, deviceScaleFactor:1, serviceWorkers:'block' });
    this.page.setDefaultTimeout(20000);
    await this.page.route('**/*', route=>route.abort());
  }
  async screenshot(payload) {
    if (!this.browser?.isConnected()) await this.open();
    const body = await this.liquid.parseAndRender(this.markup, payload);
    const nonce=randomBytes(18).toString('base64');
    await this.page.setContent(`<!doctype html><html><head><meta charset="utf-8"><meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; font-src data:; img-src data:; script-src 'nonce-${nonce}'; base-uri 'none'; form-action 'none'"><style>${this.css}</style></head><body class="trmnl"><div class="screen screen--og_plus screen--1bit screen--fonts-classic"><div class="view view--full">${body}</div></div></body></html>`);
    await this.page.evaluate(({src,nonce})=>{
      const script=document.createElement('script');
      script.nonce=nonce;script.textContent=src;document.head.appendChild(script);
    },{src:this.js,nonce});
    await this.page.evaluate(async()=>{await document.fonts.ready;});
    return this.page.screenshot({animations:'disabled'});
  }
  async image(payload) {
    if(this.offload && Date.now()>=this.remoteRetryAt) {
      try {
        const png=await this.remote(payload);
        if(!validFrame(png)) throw new Error('Invalid frame');
        return {png,source:'mac'};
      } catch {
        this.remoteRetryAt=Date.now()+120000;
        console.error('Mac renderer unavailable; using local renderer');
      }
    }
    return {png:await this.screenshot(payload),source:'pi'};
  }
  async render(payload,destination) {
    const {png,source}=await this.image(payload);
    if(!validFrame(png)) throw new Error('Invalid screenshot');
    await new Promise((resolve,reject)=>{
      const convert=execFile('/usr/bin/convert',['png:-','-alpha','off','-colorspace','Gray','-threshold','60%','-type','bilevel','-strip','-define','png:color-type=0','-depth','1',destination],
        {timeout:15000,env:{PATH:'/usr/bin:/bin'}},error=>error?reject(error):resolve());
      convert.stdin.on('error',reject);
      convert.stdin.end(png);
    });
    return source;
  }
  async close() {
    const browser=this.browser;
    this.browser=this.page=this.css=this.js=this.markup=this.liquid=null;
    await browser?.close();
  }
}
module.exports = { Renderer, validFrame };
