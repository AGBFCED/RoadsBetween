// Optional asset generator. Run from repo root with Node and Playwright.
// The game uses only the generated RGBA PNGs, never a browser.
const {chromium}=require("playwright");
const fs=require("node:fs");
(async()=>{
const browser=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH||undefined});
try {
 const page=await browser.newPage({offline:true});
 const layers=await page.evaluate(()=>{
 const cv=document.createElement('canvas');cv.width=1680;cv.height=616;
 const c=cv.getContext('2d'),PI=Math.PI; c.scale(4,4);
 const clamp=t=>Math.min(1,Math.max(0,t));
 let seed=89023;const random=()=>((seed=Math.imul(1664525,seed)+1013904223>>>0)/4294967296);

 function orbit(minute,moon){
 const a=minute-(moon?0:720),p=(a-Math.round(a/1440)*1440)/720,light=clamp((.545-Math.abs(p))/.09);
 return {x:2*p,h:Math.cos(p*PI),a:light*light*(3-2*light)}
}

 function layer(fn){
 const el=document.createElement('canvas');el.width=1680;el.height=616;
 const g=el.getContext('2d');g.scale(4,4);fn(g);return el
}
const stars=layer(g=>{for(let i=0;i<245;i++){let x=random()*420,y=random()*113;g.fillStyle='rgba(205,227,249,'+random()*.73+')';g.beginPath();g.arc(x,y,.11+random()**3*.55,0,PI*2);g.fill()}});
const hills=layer(g=>{
function poly(col,pts){g.fillStyle=col;g.beginPath();for(let [x,y] of pts)g.lineTo(x,y);g.closePath();g.fill()}
function pine(x,y,h,col){g.fillStyle=col;g.fillRect(x-h*.015,y-h,h*.03,h);for(let i=0;i<9;i++){
 let f=i/10,w=h*(.025+.14*f),l=y-h*(1-f*.87);
 for(let d of [-1,1])poly(col,[[x,l],[x+d*w*.62,l+.13*h],[x+d*w*(.68+random()*.44),l+.18*h+random()*.04*h],[x,l+.164*h]])}}
function ridge(pts,col,lit,rough,trees=0){
 let path=[];
 function sub([x,y],[u,v],h){if(u-x<.55){path.push([x,y]);return}
 let q=[(x+u)/2,(y+v)/2+(random()-.5)*h];sub([x,y],q,h*.66);sub(q,[u,v],h*.66)}
 for(let i=1;i<pts.length;i++)sub(pts[i-1],pts[i],rough);
 poly(col,[[0,155],...path,[420,155]]);
 if(lit)for(let i=1;i<path.length;i++){let [x,y]=path[i], [u,v]=path[i-1];if(y<v)continue;
 let drop=random()*(10+Math.max(0,110-y)*.4);poly(lit,[[x,y],[u,v],[x-drop*.4-1,y+drop*.5],[x-drop*.87,y+drop]])}
 if(trees)for(let [x,y] of path)if(random()<.4)pine(x,y+1,trees*(.25+.86*random()),col)
}
ridge([[0,87],[43,107],[84,92],[97,100],[120,89],[147,114],[181,100],[205,115],[226,107],[259,114],[301,82],[333,99],[377,73],[420,74]],'#536576','#99afbc88',12);
ridge([[0,43],[22,75],[35,70],[63,102],[96,114],[112,102],[178,124],[216,131],[261,113],[285,117],[334,81],[357,91],[398,54],[420,69]],'#33485a','#7e98aa88',14);
ridge([[0,73],[24,91],[74,117],[112,119],[165,138],[224,141],[279,132],[316,111],[362,105],[420,64]],'#223744',null,6,3);
ridge([[0,100],[50,115],[112,139],[195,150],[284,137],[358,122],[420,94]],'#152935',null,6,7);
ridge([[0,117],[53,135],[139,149],[207,159],[341,135],[420,114]],'#091821',null,4,11);
for(let d of [0,1])for(let i=0;i<50;i++){let x=random()*88;pine(d?420-x:x,158,8+random()*(1-x/90)*64,'#08141b')}
});
function landscape(m){
 const h=orbit(m,false).h,d=clamp(.5+h*1.3),s=clamp(1-Math.abs(h)*2.4);
 function mix(n,a,w){return 'rgb('+n.map((k,i)=>Math.round((k*(1-d)+a[i]*d)*(1-s)+w[i]*s)).join(',')+')'}
 let sky=c.createLinearGradient(0,0,0,134);
 sky.addColorStop(0,mix([7,14,27],[32,61,83],[24,33,56]));sky.addColorStop(.54,mix([19,36,58],[66,99,124],[97,77,88]));sky.addColorStop(.93,mix([52,79,105],[158,178,182],[245,169,108]));c.fillStyle=sky;c.fillRect(0,0,420,154);
 c.globalAlpha=1-d;c.drawImage(stars,0,0,420,154);c.globalAlpha=1;
 c.drawImage(hills,0,0,420,154);c.fillStyle='rgba(4,12,30,'+(.42*(1-d))+')';c.fillRect(0,0,420,154);
}

 function render(m){
  landscape(m);
  const fade=t=>clamp(t)**2*(3-2*clamp(t));
  const pixels=c.getImageData(0,0,cv.width,cv.height);
  for(let py=0;py<cv.height;py++){
    for(let px=0;px<cv.width;px++){
      const u=(px+.5)/4-210,y=(py+.5)/4;
      const side=fade((210-Math.abs(u))/48);
      const upper=fade((y+28-18*(u/210)**4)/28);
      const lower=fade((154-y-8*(u/210)**2)/22);
      pixels.data[4*(py*cv.width+px)+3]=Math.round(255*side*upper*lower);
    }
  }
  c.putImageData(pixels,0,0);
  return cv.toDataURL().split(',')[1];
 }
 return {SkyDay:render(720),SkyDusk:render(1080),SkyNight:render(0)};
 });
 for(const [name,encoded] of Object.entries(layers)){
  const file='Interface/RoadsBetween/Textures/'+name+'.png';
  fs.writeFileSync(file,Buffer.from(encoded,'base64'));console.log(file,fs.statSync(file).size);
 }
} finally {await browser.close()}
})().catch(error=>{console.error(error);process.exitCode=1});
