// The settings page. Static: it gets its data from /state. The browser
// does all image work (decode any format it knows, fit, dither to the
// panel's six colors), so the device only stores raw pixels.
#pragma once

#include <pgmspace.h>

const char PAGE_HTML[] PROGMEM = R"HTML(<!doctype html>
<html><head><meta charset=utf-8>
<meta name=viewport content="width=device-width, initial-scale=1">
<title>Picture Calendar</title>
<style>
*{box-sizing:border-box}
[hidden]{display:none!important}
body{font:17px/1.4 system-ui,sans-serif;margin:0 auto;padding:0 1em 3em;max-width:1280px}
button,select,input{font:inherit;padding:.4em;max-width:100%}
button,select{min-height:44px}
input[type=number]{width:5.5em}
input[type=checkbox]{width:1.2em;height:1.2em;vertical-align:-.15em}
canvas{display:block;width:auto;height:auto;max-width:100%;max-height:50vh;border:1px solid #999;margin-top:.5em}
h1{font-size:24px;margin:.4em 0 .1em}
h2{font-size:18px;margin:0 0 .6em}
aside h2{border-top:1px solid #ccc;padding-top:1em;margin-top:1.4em}
aside h2:first-child{border:0;padding:0;margin-top:0}
#top{position:sticky;top:0;z-index:5;background:#fff;padding:.3em 0 .1em}
#msg{font-weight:bold;min-height:1.4em;max-height:30vh;overflow:auto;overflow-wrap:anywhere;margin:.2em 0}
#asklist{max-height:40vh;overflow:auto;overflow-wrap:anywhere}
.layout{display:grid;gap:1.5em;grid-template-columns:minmax(0,1fr)}
.panel{border:1px solid #ccc;border-radius:10px;padding:1em;margin-bottom:1.5em}
@media(min-width:900px){.layout{grid-template-columns:minmax(0,1fr) 340px;align-items:start}}
.grid{display:grid;gap:.6em;grid-template-columns:repeat(auto-fill,minmax(130px,1fr))}
@media(min-width:600px){.grid{grid-template-columns:repeat(auto-fill,minmax(170px,1fr))}}
.card{padding:0;min-height:0;border:2px solid #ccc;border-radius:8px;background:#fff;overflow:hidden;cursor:pointer;text-align:left}
.card.kept{border-color:#c00}
.tile{display:flex;flex-direction:column;min-width:0}
.pick{display:flex;align-items:center;gap:.4em;min-height:44px;padding:0 .3em;font-size:14px;cursor:pointer}
.tile.picked .card{border-color:#06c;box-shadow:0 0 0 3px #06c}
.card img{display:block;width:100%;aspect-ratio:var(--ar);object-fit:cover;background:#eee}
.card img.wait{opacity:.35}
.card span{display:block;padding:.2em .5em;font-size:14px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
dialog{width:min(94vw,520px);border:0;border-radius:10px;padding:1em}
dialog::backdrop{background:rgba(0,0,0,.6)}
dialog img{display:block;width:100%;max-height:65vh;object-fit:contain;background:#eee}
progress{width:100%;max-width:320px;height:1em;vertical-align:middle}
.row{display:flex;flex-wrap:wrap;gap:.5em;margin:.7em 0 0}
</style></head><body>
<div id=top><h1>Picture Calendar</h1>
<p id=msg aria-live=polite></p></div>
<div class=layout>
<main>
<section class=panel>
<h2>Add pictures</h2>
<p><label>Pictures: <input type=file id=file accept="image/*" multiple></label></p>
<p><label>Or a whole folder: <input type=file id=folder webkitdirectory></label></p>
<canvas id=preview hidden></canvas>
<p><button id=upload disabled>Upload</button></p>
</section>
<section class=panel>
<h2 id=count>Pictures</h2>
<div class=row style="margin:0 0 .7em">
<button id=selall>Select all</button><button id=selnone>Clear selection</button><button id=seldel>Delete selected</button>
</div>
<div class=grid id=list></div>
<p id=store><progress id=bar max=1 value=0></progress> <span id=storetxt></span></p>
<p><button id=more hidden>Show more</button></p>
<p><button id=turns>Stop keeping one picture</button></p>
</section>
<section class=panel>
<h2>Backup</h2>
<p>Save every picture to your computer, in case the card fails. The files are
the frame's own picture format (not viewable), packed into .zip files.</p>
<p><button id=backup>Download backup</button></p>
<p><label>Restore from a backup (.zip, or .bin files):
<input type=file id=restorefile accept=".zip,.bin" multiple></label></p>
<p><button id=restore disabled>Restore</button></p>
</section>
</main>
<aside class=panel>
<h2>Schedule</h2>
<form id=sched>
<p><label>Change picture every <select name=pictureHours>
<option value=1>hour</option><option value=3>3 hours</option>
<option value=6>6 hours</option><option value=12>12 hours</option>
<option value=24>day</option><option value=48>2 days</option>
<option value=168>7 days</option></select></label></p>
<p><label>Wake to check every <input type=number name=refresh min=1 max=1440 required> minutes</label></p>
<p><label><input type=checkbox name=screenOff> Blank the screen overnight</label></p>
<p><label>From hour <input type=number name=start min=0 max=23 required></label>
<label>to hour <input type=number name=end min=0 max=23 required></label> (0-23)</p>
<button>Save schedule</button>
</form>
<h2>Temperature and humidity</h2>
<form id=clim>
<p><label><input type=checkbox name=climate> Show on the screen</label></p>
<p><label>Temperature in <select name=unit>
<option value=F>Fahrenheit</option><option value=C>Celsius</option>
</select></label></p>
<button>Save</button>
</form>
<h2>QR code</h2>
<form id=qrf>
<p><label><input type=checkbox name=qr> Show a QR code for this page on the screen (portrait)</label></p>
<button>Save</button>
</form>
<h2>Orientation</h2>
<select id=rot><option value=0>Portrait</option>
<option value=1>Landscape</option>
<option value=3>Landscape, turned the other way up</option></select>
<button id=saverot>Save</button>
<p id=rotnote></p>
<h2>Language of the date</h2>
<select id=lang><option value=0>English</option><option value=1>Dansk (Danish)</option>
<option value=2>Español (Spanish)</option><option value=3>Tagalog</option><option value=4>Čeština (Czech)</option></select>
<button id=savelang>Save</button>
<h2>Time zone</h2>
<select id=tz></select> <button id=savetz>Save</button>
<h2>Stay awake after use</h2>
<select id=awake><option value=5>5 minutes</option><option value=30>30 minutes (uses more battery)</option></select>
<button id=saveawake>Save</button>
<h2>Clock battery (CR1220)</h2>
<p id=clockbatt></p>
<p><small>To test it, switch the frame off for 10 minutes, then on again.</small></p>
<h2>Firmware</h2>
<p><a href="/update">Firmware update</a></p>
</aside>
</div>
<dialog id=box>
<img id=bigimg alt="">
<p><b id=bigname></b> <span id=bigkept></span></p>
<div class=row>
<button id=bshow>Show now</button><button id=bkeep>Always show</button><button id=bdel>Delete</button>
</div>
<div class=row>
<button id=bprev aria-label=Previous>&larr;</button><button id=bnext aria-label=Next>&rarr;</button><button id=bclose>Close</button>
</div>
</dialog>
<dialog id=ask>
<form method=dialog>
<p id=asktext></p>
<ul id=asklist></ul>
<div class=row>
<button value=overwrite>Overwrite</button><button value=skip>Skip existing</button><button value=cancel autofocus>Cancel</button>
</div>
</form>
</dialog>
<script>
let W=1200,H=1360; // replaced by /state
// [panel color index, r, g, b]
const PAL=[[0,255,255,255],[15,0,0,0],[6,200,0,0],[2,0,150,60],[13,0,60,200],[11,255,220,0]];
const $=id=>document.getElementById(id);
const say=t=>$('msg').textContent=t;
let queue=[];

function dither(ctx){
  const img=ctx.getImageData(0,0,W,H),d=img.data,out=new Uint8Array(W*H/2);
  let cur=new Float32Array((W+2)*3),next=new Float32Array((W+2)*3);
  for(let y=0;y<H;y++){
    for(let x=0;x<W;x++){
      const i=(y*W+x)*4,e=(x+1)*3;
      const c=[0,1,2].map(k=>Math.max(0,Math.min(255,d[i+k]+cur[e+k])));
      let best,dist=Infinity;
      for(const p of PAL){
        const s=(c[0]-p[1])**2+(c[1]-p[2])**2+(c[2]-p[3])**2;
        if(s<dist){dist=s;best=p;}
      }
      for(let k=0;k<3;k++){
        const err=c[k]-best[k+1];
        cur[e+3+k]+=err*7/16;next[e-3+k]+=err*3/16;
        next[e+k]+=err*5/16;next[e+3+k]+=err/16;
        d[i+k]=best[k+1];
      }
      out[(y*W+x)>>1]|=x&1?best[0]:best[0]<<4;
    }
    cur=next;next=new Float32Array((W+2)*3);
  }
  ctx.putImageData(img,0,0);
  return out;
}

const IMG=/\.(jpe?g|png|webp|gif|bmp|avif|heic|heif|tiff?)$/i;
const tick=()=>new Promise(r=>setTimeout(r));
const cleanName=f=>f.name.replace(/\.[^.]*$/,'').replace(/[^A-Za-z0-9_-]+/g,'_').slice(0,32)||'picture';

// Fits one file to the picture area (letterboxed in white) and dithers it.
async function prepare(f){
  const bmp=await createImageBitmap(f);
  const c=$('preview');c.width=W;c.height=H;
  const ctx=c.getContext('2d');
  ctx.fillStyle='#fff';ctx.fillRect(0,0,W,H);
  const s=Math.min(W/bmp.width,H/bmp.height),w=bmp.width*s,h=bmp.height*s;
  ctx.imageSmoothingQuality='high';
  ctx.drawImage(bmp,(W-w)/2,(H-h)/2,w,h);
  bmp.close();
  const packed=dither(ctx);c.hidden=false;
  return packed;
}

async function choose(files,other){
  other.value='';
  $('preview').hidden=true;
  queue=[...files].filter(f=>f.type.startsWith('image/')||IMG.test(f.name));
  $('upload').disabled=!queue.length;
  if(!queue.length){say(files.length?'No pictures found there.':'');return;}
  if(queue.length>1){
    say(queue.length+' pictures ready. Press Upload.');return;
  }
  say('Preparing picture…');
  try{
    await prepare(queue[0]);
    say('This is roughly how it will look. Press Upload.');
  }catch(e){say('This browser could not read that file.');}
}
$('file').onchange=()=>choose($('file').files,$('folder'));
$('folder').onchange=()=>choose($('folder').files,$('file'));

// The card ignores case in names, so these checks do too.
function uploadNames(files){
  const used=new Set();
  return files.map(f=>{
    // Same name twice (say, from different folders): make each one distinct.
    const base=cleanName(f);let name=base;
    for(let n=2;used.has(name.toLowerCase());n++){const t='_'+n;name=base.slice(0,32-t.length)+t;}
    used.add(name.toLowerCase());
    return name;
  });
}
// Asks what to do about pictures that would be replaced. Resolves to
// 'overwrite', 'skip' or 'cancel' (also what Escape does).
function ask(old){
  $('asktext').textContent=(old.length>1?old.length+' pictures are':'1 picture is')+' already on the card:';
  $('asklist').replaceChildren(...old.map(n=>{const li=document.createElement('li');li.textContent=n;return li;}));
  const d=$('ask');d.returnValue='';d.showModal();
  return new Promise(r=>d.addEventListener('close',()=>r(d.returnValue||'cancel'),{once:true}));
}
// The names (lower case) to leave out of an upload, or null to upload nothing.
async function toSkip(names){
  let have;
  try{have=(await (await fetch('/state')).json()).images;}
  catch(e){say('Could not reach the device. Press the refresh button on it and try again.');return null;}
  const want=new Set(names.map(n=>n.toLowerCase()));
  const old=have.filter(n=>want.has(n.toLowerCase()));
  if(!old.length)return new Set();
  const choice=await ask(old);
  if(choice==='cancel'){say('Nothing was uploaded.');return null;}
  return new Set(choice==='skip'?old.map(n=>n.toLowerCase()):[]);
}
const skippedText=list=>list.length?' Skipped '+list.length+' already on the card: '+list.join(', ')+'.':'';

$('upload').onclick=async()=>{
  const chosen=queue,all=uploadNames(chosen);
  $('upload').disabled=true;
  const skip=await toSkip(all);
  if(!skip){$('upload').disabled=!queue.length;return;}
  queue=[];
  const keep=i=>!skip.has(all[i].toLowerCase());
  const files=chosen.filter((f,i)=>keep(i)),names=all.filter((n,i)=>keep(i));
  const skipped=chosen.filter((f,i)=>!keep(i)).map(f=>f.name);
  const failed=[];
  let sent=0;
  for(let i=0;i<files.length;i++){
    const f=files[i],name=names[i];
    say('Preparing '+(i+1)+' of '+files.length+': '+f.name+'…');
    await tick();
    try{
      const packed=await prepare(f);
      const tb=await thumbBlob($('preview'));
      say('Uploading '+(i+1)+' of '+files.length+': '+f.name+'…');
      const form=new FormData();
      form.append('thumb',tb,name+'.jpg'); // first: the picture's preview
      form.append('image',new Blob([packed]),name+'.bin');
      const r=await fetch('/upload',{method:'POST',body:form});
      if(r.ok){sent++;fresh[name]=Date.now();tried.delete(name);}else failed.push(f.name+' ('+await r.text()+')');
    }catch(e){failed.push(f.name);}
  }
  say((sent?'Uploaded '+sent+' of '+files.length+'.':'Nothing was uploaded.')+
    (failed.length?' Failed: '+failed.join(', ')+'.':'')+skippedText(skipped));
  $('preview').hidden=true;$('file').value='';$('folder').value='';
  load();
};
async function post(url,body,done){
  say('Working…');
  try{
    const r=await fetch(url,{method:'POST',body});
    say(r.ok?done:await r.text());
  }catch(e){say('Could not reach the device. Press the refresh button on it and try again.');}
  load();
}
const form=o=>new URLSearchParams(o);
$('turns').onclick=()=>post('/show',form({name:''}),'Pictures take turns again.');
$('sched').onsubmit=e=>{
  e.preventDefault();
  post('/schedule',new URLSearchParams(new FormData($('sched'))),'Schedule saved.');
};
$('clim').onsubmit=e=>{
  e.preventDefault();
  post('/climate',new URLSearchParams(new FormData($('clim'))),'Saved. The screen is redrawing.');
};
$('qrf').onsubmit=e=>{
  e.preventDefault();
  post('/qr',form({qr:$('qrf').elements.qr.checked?1:0}),'Saved. The screen is redrawing.');
};
$('saverot').onclick=()=>{
  queue=[];$('upload').disabled=true;$('file').value='';$('folder').value='';$('preview').hidden=true;
  post('/orientation',form({rotation:$('rot').value}),'Saved. The screen is redrawing.');
};
$('savelang').onclick=()=>post('/language',form({lang:$('lang').value}),'Saved. The screen is redrawing.');
$('saveawake').onclick=()=>post('/awake',form({awake:$('awake').value}),'Saved.');
$('savetz').onclick=()=>post('/timezone',form({tz:$('tz').value}),'Time zone saved.');

const LUT=[];for(const p of PAL)LUT[p[0]]=p.slice(1);
let imgs=[],kept='',shown=48,cur=-1,ar='1200/1390';
const fresh={},tried=new Set();
let busy=Promise.resolve();
const thumbUrl=n=>'/thumb?name='+n+(fresh[n]?'&t='+fresh[n]:'');

// A small JPEG of a canvas, for the gallery.
function thumbBlob(c){
  const o=document.createElement('canvas');
  o.width=360;o.height=Math.round(c.height*360/c.width);
  const x=o.getContext('2d');x.imageSmoothingQuality='high';
  x.drawImage(c,0,0,o.width,o.height);
  return new Promise(r=>o.toBlob(r,'image/jpeg',.8));
}
// Draws a picture file's packed pixels (two per byte) on a canvas.
function rawCanvas(b){
  const h=b.length*2/W,c=document.createElement('canvas');
  c.width=W;c.height=h;
  const x=c.getContext('2d'),img=x.createImageData(W,h),d=img.data;
  for(let i=0;i<b.length;i++)for(let k=0;k<2;k++){
    const v=LUT[k?b[i]&15:b[i]>>4]||LUT[0],o=(i*2+k)*4;
    d[o]=v[0];d[o+1]=v[1];d[o+2]=v[2];d[o+3]=255;
  }
  x.putImageData(img,0,0);return c;
}
// A picture with no preview yet (it was added before the gallery existed):
// fetch it once, make one, and keep it on the card.
function makeThumb(n,im){
  if(tried.has(n))return;
  tried.add(n);im.classList.add('wait');
  busy=busy.then(async()=>{
    try{
      const r=await fetch('/raw?name='+n);
      if(!r.ok)throw new Error('could not read it: '+await r.text());
      const blob=await thumbBlob(rawCanvas(new Uint8Array(await r.arrayBuffer())));
      const fd=new FormData();fd.append('thumb',blob,n+'.jpg');
      const up=await fetch('/thumb',{method:'POST',body:fd});
      if(!up.ok)throw new Error(await up.text());
      fresh[n]=Date.now();im.src=thumbUrl(n);
    }catch(e){
      tried.delete(n); // a reload tries again
      const t=im.parentNode&&im.parentNode.querySelector('span');
      if(t)t.textContent=n+' (no preview: '+(e&&e.message||'failed')+')';
    }
    im.classList.remove('wait');
  });
}
// Pictures ticked for deletion.
const picked=new Set();
function selectButtons(){
  $('selall').hidden=$('seldel').hidden=!imgs.length;
  $('selnone').hidden=!picked.size;
  $('seldel').disabled=!picked.size;
  $('seldel').textContent='Delete selected ('+picked.size+')';
}
function card(n,i){
  const b=document.createElement('button');
  b.className='card'+(n===kept?' kept':'');
  const im=new Image();im.loading='lazy';im.alt=n;
  im.onerror=()=>makeThumb(n,im);
  im.src=thumbUrl(n);
  const t=document.createElement('span');
  t.textContent=n+(n===kept?' (always shown)':'');
  b.append(im,t);b.onclick=()=>openBox(i);
  const d=document.createElement('div'),l=document.createElement('label'),x=document.createElement('input');
  x.type='checkbox';x.checked=picked.has(n);x.setAttribute('aria-label','Delete '+n);
  d.className='tile'+(x.checked?' picked':'');
  x.onchange=()=>{
    if(x.checked)picked.add(n);else picked.delete(n);
    d.classList.toggle('picked',x.checked);selectButtons();
  };
  l.className='pick';l.append(x,'Delete');
  d.append(b,l);return d;
}
function gallery(){
  $('list').style.setProperty('--ar',ar);
  $('list').replaceChildren(...imgs.slice(0,shown).map(card));
  $('more').hidden=imgs.length<=shown;
  $('more').textContent='Show more ('+(imgs.length-shown)+' left)';
  $('count').textContent='Pictures ('+imgs.length+')';
  selectButtons();
}
$('more').onclick=()=>{shown+=48;gallery();};
$('selnone').onclick=()=>{picked.clear();gallery();};
// Every picture, including those not shown yet.
$('selall').onclick=()=>{for(const n of imgs)picked.add(n);gallery();};
$('seldel').onclick=()=>{
  const names=[...picked];
  if(!confirm('Delete '+names.length+' picture'+(names.length>1?'s':'')+'?'))return;
  picked.clear();gallery();
  post('/delete',new URLSearchParams(names.map(n=>['name',n])),'Deleted '+names.length+'.');
};
function openBox(i){
  cur=(i+imgs.length)%imgs.length;
  const n=imgs[cur];
  $('bigimg').src=thumbUrl(n);$('bigimg').alt=n;
  $('bigname').textContent=n;
  $('bigkept').textContent=n===kept?'(always shown)':'';
  $('bprev').disabled=$('bnext').disabled=imgs.length<2;
  if(!$('box').open)$('box').showModal();
}
$('bprev').onclick=()=>openBox(cur-1);
$('bnext').onclick=()=>openBox(cur+1);
$('bclose').onclick=()=>$('box').close();
$('box').onclick=e=>{if(e.target===$('box'))$('box').close();};
$('box').onkeydown=e=>{
  if(e.key==='ArrowLeft')openBox(cur-1);
  if(e.key==='ArrowRight')openBox(cur+1);
};
$('bshow').onclick=()=>{const n=imgs[cur];$('box').close();post('/show',form({name:n}),'The screen is redrawing.');};
$('bkeep').onclick=()=>{const n=imgs[cur];$('box').close();post('/show',form({name:n,keep:1}),'The screen is redrawing.');};
$('bdel').onclick=()=>{
  const n=imgs[cur];
  if(confirm('Delete '+n+'?')){$('box').close();post('/delete',form({name:n}),'Deleted.');}
};

// Backup: picture files in store-only .zip files of about 150 MB each, and
// restore by reading them back.
const CRC=(()=>{const t=new Uint32Array(256);for(let n=0;n<256;n++){let c=n;for(let k=0;k<8;k++)c=c&1?0xEDB88320^(c>>>1):c>>>1;t[n]=c>>>0;}return t;})();
function crc32(b){let c=-1;for(let i=0;i<b.length;i++)c=CRC[(c^b[i])&255]^(c>>>8);return(c^-1)>>>0;}
function zipOf(files){ // [{name,data}] -> Blob
  const enc=new TextEncoder(),parts=[],cd=[];let off=0;
  for(const f of files){
    const nm=enc.encode(f.name),crc=crc32(f.data),h=new DataView(new ArrayBuffer(30));
    h.setUint32(0,0x04034b50,true);h.setUint16(4,20,true);h.setUint16(6,0x800,true);
    h.setUint16(12,0x21,true);h.setUint32(14,crc,true);
    h.setUint32(18,f.data.length,true);h.setUint32(22,f.data.length,true);h.setUint16(26,nm.length,true);
    const c=new DataView(new ArrayBuffer(46));
    c.setUint32(0,0x02014b50,true);c.setUint16(4,20,true);c.setUint16(6,20,true);c.setUint16(8,0x800,true);
    c.setUint16(14,0x21,true);c.setUint32(16,crc,true);
    c.setUint32(20,f.data.length,true);c.setUint32(24,f.data.length,true);c.setUint16(28,nm.length,true);
    c.setUint32(42,off,true);
    cd.push(c.buffer,nm);parts.push(h.buffer,nm,f.data);
    off+=30+nm.length+f.data.length;
  }
  const cdSize=cd.reduce((a,b)=>a+b.byteLength,0),e=new DataView(new ArrayBuffer(22));
  e.setUint32(0,0x06054b50,true);e.setUint16(8,files.length,true);e.setUint16(10,files.length,true);
  e.setUint32(12,cdSize,true);e.setUint32(16,off,true);
  return new Blob([...parts,...cd,e.buffer],{type:'application/zip'});
}
function unzip(buf){ // our own store-only zips -> [{name,data}]
  const v=new DataView(buf),u=new Uint8Array(buf),out=[];let p=0;
  while(p+30<=u.length&&v.getUint32(p,true)===0x04034b50){
    const method=v.getUint16(p+8,true),size=v.getUint32(p+18,true);
    const nl=v.getUint16(p+26,true),el=v.getUint16(p+28,true);
    if(method!==0)throw new Error('This zip is compressed. Use a backup made here.');
    const name=new TextDecoder().decode(u.subarray(p+30,p+30+nl)),s=p+30+nl+el;
    out.push({name,data:u.subarray(s,s+size)});p=s+size;
  }
  return out;
}
function save(blob,name){
  const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download=name;
  document.body.append(a);a.click();a.remove();
  setTimeout(()=>URL.revokeObjectURL(a.href),60000);
}
$('backup').onclick=async()=>{
  if(!imgs.length){say('There are no pictures to back up.');return;}
  $('backup').disabled=true;
  const day=new Date().toISOString().slice(0,10),LIMIT=150e6;
  let batch=[],bytes=0,part=0,done=0;
  const flush=async()=>{
    if(!batch.length)return;
    save(zipOf(batch),'picture-calendar-backup-'+day+'-'+(++part)+'.zip');
    batch=[];bytes=0;await tick();
  };
  try{
    for(const n of imgs){
      say('Backing up '+(done+1)+' of '+imgs.length+': '+n+'…');
      const r=await fetch('/raw?name='+n);
      if(!r.ok)throw new Error('Could not read '+n+' ('+await r.text()+')');
      const data=new Uint8Array(await r.arrayBuffer());
      batch.push({name:n+'.bin',data});bytes+=data.length;done++;
      if(bytes>=LIMIT)await flush();
    }
    await flush();
    say('Backed up '+done+' pictures in '+part+' file'+(part>1?'s':'')+'. Keep them somewhere safe.');
  }catch(e){say('Backup stopped: '+e.message);}
  $('backup').disabled=false;
};
let toRestore=[];
$('restorefile').onchange=()=>{toRestore=[...$('restorefile').files];$('restore').disabled=!toRestore.length;};
$('restore').onclick=async()=>{
  const files=toRestore;$('restore').disabled=true;
  let pics=[];
  try{
    for(const f of files){
      if(/\.zip$/i.test(f.name))pics.push(...unzip(await f.arrayBuffer()));
      else pics.push({name:f.name,data:new Uint8Array(await f.arrayBuffer())});
    }
  }catch(e){say('Could not read the backup: '+e.message);return;}
  pics=pics.filter(p=>/\.bin$/i.test(p.name));
  const nameOf=p=>p.name.replace(/^.*\//,'').replace(/\.bin$/i,'');
  const skip=await toSkip(pics.map(nameOf));
  if(!skip){$('restore').disabled=!toRestore.length;return;}
  toRestore=[];
  const skipped=pics.map(nameOf).filter(n=>skip.has(n.toLowerCase()));
  pics=pics.filter(p=>!skip.has(nameOf(p).toLowerCase()));
  let sent=0;const failed=[];
  for(let i=0;i<pics.length;i++){
    const p=pics[i],name=nameOf(p);
    say('Restoring '+(i+1)+' of '+pics.length+': '+name+'…');
    try{
      const fd=new FormData();fd.append('image',new Blob([p.data]),name+'.bin');
      const r=await fetch('/upload',{method:'POST',body:fd});
      if(r.ok){sent++;fresh[name]=Date.now();tried.delete(name);}else failed.push(name+' ('+await r.text()+')');
    }catch(e){failed.push(name);}
  }
  say('Restored '+sent+' of '+pics.length+'.'+(failed.length?' Failed: '+failed.join(', ')+'.':'')+skippedText(skipped));
  $('restorefile').value='';
  load();
};
async function load(){
  const s=await (await fetch('/state')).json();
  imgs=s.images;kept=s.kept;ar=s.width+'/'+s.height;
  for(const n of picked)if(!imgs.includes(n))picked.delete(n);
  gallery();
  $('bar').hidden=!s.total;
  if(!s.total)$('storetxt').textContent='No microSD card installed (or it can\u2019t be read). Insert a FAT32 card and press refresh on the device.';
  if(s.total){
    const gb=b=>b>=1e9?(b/1e9).toFixed(1)+' GB':Math.round(b/1e6)+' MB';
    $('bar').value=s.used/s.total;
    $('storetxt').textContent='Card: '+gb(s.used)+' used of '+gb(s.total)+
      ' ('+gb(s.total-s.used)+' free)';
  }
  if(!s.images.length)$('list').textContent=s.card?'No pictures yet.':
    'No readable microSD card. Insert one (FAT32) and press refresh on the device.';
  W=s.width;H=s.height;
  $('rot').value=s.rotation;
  // With pictures stored, only the same shape can be chosen.
  for(const o of $('rot').options)o.disabled=s.locked&&(o.value==='0')!==(s.rotation===0);
  $('rotnote').textContent=s.locked?'To switch between portrait and landscape, delete all pictures first.':'';
  $('turns').hidden=!s.kept;
  const f=$('sched').elements;
  for(const k of ['pictureHours','refresh','start','end'])f[k].value=s[k];
  f.screenOff.checked=s.screenOff;
  $('clim').elements.climate.checked=s.climate;
  $('clim').elements.unit.value=s.unit;
  $('qrf').elements.qr.checked=s.qr;
  $('lang').value=s.lang;
  $('awake').value=s.awake;
  $('clockbatt').textContent=['Not checked yet.',
    'No problem found: the clock had kept its time at power-on.',
    'Missing or drained: the clock lost its time.',
    'Unknown: the clock chip did not answer.'][s.clockBattery]+
    (s.clockChecked?' (Checked '+new Date(s.clockChecked*1000).toLocaleDateString()+'.)':'');
  $('tz').replaceChildren(...s.zones.map(z=>new Option(z[0],z[1],false,z[1]===s.tz)));
}
load();
</script></body></html>)HTML";

// A plain form: it works without scripts. The sha256 field must come before
// the file, because the device reads it when the file starts arriving.
const char UPDATE_HTML[] PROGMEM = R"HTML(<!doctype html>
<html><head><meta charset=utf-8>
<meta name=viewport content="width=device-width, initial-scale=1">
<title>Firmware update</title>
<style>
body{font-family:sans-serif;font-size:18px;max-width:480px;margin:2em auto;padding:0 1em}
input,button{font-size:18px;padding:.4em;max-width:100%}
input[type=text]{width:100%;box-sizing:border-box}
</style></head><body>
<p><a href="/">Back to settings</a></p>
<h1>Firmware update</h1>
<form method=POST action="/update" enctype="multipart/form-data">
<p><label>SHA-256 of the file<br>
<input type=text name=sha256 required pattern="[0-9a-fA-F]{64}" autocomplete=off></label></p>
<p>From the build computer: <code>sha256sum .pio/build/reterminal_e1004/firmware.bin</code></p>
<p><label>Firmware file (firmware.bin)<br>
<input type=file name=firmware accept=".bin" required></label></p>
<p><button>Upload and install</button></p>
</form>
<p>Takes about a minute. Keep the device powered. If the upload fails, the
current firmware stays.</p>
</body></html>)HTML";
