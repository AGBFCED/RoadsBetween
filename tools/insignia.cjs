// Rebuild optional UI insignia with Node.js and Playwright. No game files
// or painted scene textures are read by this generator.
const { chromium } = require('playwright');
const fs = require('node:fs');
(async()=>{
const browser=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH||undefined});
try{
const page=await browser.newPage({offline:true});
const encoded=await page.evaluate(()=>{
const cv=document.createElement('canvas');cv.width=9*192;cv.height=6*192;
const c=cv.getContext('2d'),tau=2*Math.PI;
const dark='#11212b',gold='#f4cd83',ivory='#ffeab3',light='#9ad1cf',red='#f58561';
const P=(d,color=gold,width=3,fill=null)=>{const path=new Path2D(d);if(fill){c.fillStyle=fill;c.fill(path)}if(width){c.lineWidth=width;c.strokeStyle=color;c.stroke(path)}};
function shape(d,fill=gold){P(d,'',0,fill)}
function ring(x,y,r,color=gold,w=2,fill=null){c.beginPath();c.arc(x,y,r,0,tau);if(fill){c.fillStyle=fill;c.fill()}if(w){c.lineWidth=w;c.strokeStyle=color;c.stroke()}}
function rotate(n,fn){c.save();for(let i=0;i<n;i++){fn(i);c.rotate(tau/n)}c.restore()}
function transform(x,y,size,angle,fn){c.save();c.translate(x,y);c.scale(size,size);c.rotate(angle);fn();c.restore()}
function diamond(col=light){shape('M0 -8L5 0L0 8L-5 0Z',col)}
function sword(){shape('M0 -33L5 -22L3 13H-3L-5 -22Z',ivory);P('M-13 15Q0 10 13 15M0 15V28M-3 29H3',gold,4);P('M0 -21V10',dark,1.5)}
function crossed(){for(const side of [-1,1])transform(0,0,1,side*.77,sword)}
function star(){rotate(4,()=>shape('M0 -31L5 -6L0 0L-5 -6Z',ivory));ring(0,0,7,gold,2,dark);ring(0,0,3,light,0,light)}
function vial(col=light){P('M-6 -20V-9C-34 9 -17 27 0 27C17 27 34 9 6 -9V-20ZM-10 -20H10M-5 -26H5',gold,3);shape('M-15 6Q-8 0 0 5T15 6A15 15 0 0 1-15 6Z',col);ring(4,-2,2,ivory,0,ivory)}
function seal(){P('M-9 8L-14 28L-3 22L0 27L4 21L14 28L9 8',gold,2,red);ring(0,-5,17,gold,3,dark);transform(0,-5,1.4,0,diamond)}
function parcel(){P('M-24 -13L0 -24L24 -13V13L0 25L-24 13ZM-24 -13L0 -2L24 -13M0 -2V25',gold);P('M-12 -18L12 -8V18M12 -18L-12 -8V18',red,3)}
function note(){P('M-23 -16H23V16H-23ZM-23 -16L0 3L23 -16M-23 16L-6 0M23 16L6 0',gold);ring(0,2,6,ivory,2,'#b84a38')}
function sun(){ring(0,0,15,ivory,3);rotate(12,()=>P('M0 -21V-28',gold,3))}
function eye(){P('M-29 0Q0 -28 29 0Q0 28 -29 0Z',ivory);ring(0,0,8,light,3);P('M0 -3V3',gold);P('M-12 -15L-16 -21 M0 -17V-25 M12 -15L16 -21',gold,2)}
function gem(){P('M0 -30L14 -6L10 18L0 29L-11 18L-14 -6ZM0 -30L-4 -5L0 29M-14 -6L-4 -5L14 -6',light,2.5,'#36435c')}
function crown(){P('M-20 12L-24 -12L-11 -4L0 -20L11 -4L24 -12L20 12ZM-18 19H18',gold);transform(0,1,.75,0,diamond)}
function die(n){P('M-21 -21H21V21H-21Z',ivory,3,dark);for(let [x,y] of [[-11,-11],[11,11],[-11,11],[11,-11],[0,0]].slice(0,n))ring(x,y,3.2,gold,0,gold)}
function signet(){ring(0,7,17,gold,4);P('M-11 -17L-5 -24H5L11 -17L0 -8Z',ivory,2,light);P('M0 -27V-31M14 -21L19 -25M-14 -21L-19 -25',gold,2)}
function leaf(){P('M-21 24Q-5 -3 17 -17M-13 12Q-22 -18 25 -25Q26 15 -13 12M-4 0V-11M2 -4H13',light,3)}
function wheel(){ring(0,0,23,gold,4);rotate(8,()=>P('M0 -5V-22',gold));ring(0,0,5,ivory)}
function fire(){P('M0 -29Q22 -12 18 8Q25 7 23 -8Q34 22 0 27Q-33 24 -17 -12Q-18 -1 -11 1Q3 -11 0 -29Z',gold,2,'#ab5034');shape('M0 -6Q18 19 0 24Q-13 19 0 -6Z',ivory)}
function road(){P('M-30 4L-9 -21L0 -12L9 -24L31 4M-29 4H29M-15 24C-25 11 20 19 4 5M-2 24C-7 17 22 16 4 5',ivory,2.6)}
function animal(type){
 for(let side of [-1,1]){
  c.save();c.scale(side,1);
  const wolf='M0 -19L10 -16L25 -29L22 -5L28 6L16 4L7 23L0 27L0 13L5 11L9 2L3 0Z';
  const bear='M0 -24L14 -19Q31 -29 27 -10L22 -6L27 9L16 22L0 25L0 12L8 12L12 4L6 -1L0 -1Z';
  const cat='M0 -22L12 -19L25 -20L22 -7L25 8L16 13L11 30L8 12L0 8L0 0L7 3L14 0L17 -8L7 -6L0 -11Z';
  const troll='M0 -29L10 -19L15 -24L17 -13L30 -16L22 2L25 18L12 25L0 27L0 17L10 17L16 11L6 12L0 8L0 2L12 4L16 -3L5 -5L0 -9Z';
  shape([wolf,bear,cat,troll][type],ivory);
  if(type<2)shape('M4 -6L18 -10L13 -3L7 -2Z',dark);
  if(type===3)shape('M0 -21L5 -17L0 -13Z',dark);
  if(type<=1)shape('M0 12L7 12L0 18Z',dark);
  if(type===2)shape('M0 8L8 14L0 21Z');
  c.restore()
 }
}
function cross(){shape('M-5 -24H5V-5H24V5H5V24H-5V5H-24V-5H-5Z',ivory);transform(0,0,1,0,diamond)}
function shield(){P('M-21 -18L0 -26L21 -18L18 9L0 27L-18 9Z',ivory,3);P('M-14 2L-3 12L14 -8',gold,4)}
function arrow(){P('M-22 22L21 -21M-20 10V20H-10M-13 3V13H-3',gold,3);shape('M25 -25L19 -6L14 -14L6 -19Z',ivory)}
const emblems=[
 sun,()=>{eye();P('M-21 24L22 -23',gold,3)},()=>{crossed();ring(0,0,8,gold,2,dark)},parcel,
 ()=>{P('M-5 -3C-24 3 -33 -13 -21 -22C-12 -28 -3 -21 -3 -8M5 3C24 -3 33 13 21 22C12 28 3 21 3 8M12 -20L7 -12M21 -9L12 -5M-12 20L-7 12M-21 9L-12 5',gold,4)},
 seal,()=>{P('M-8 -19Q-6 5 -21 25Q5 23 17 -14ZM-9 -12L14 -7',ivory,3, '#795832')},
 ()=>{P('M-18 -12H12V22H-18ZM12 -7Q36 -8 22 9L13 12M-17 -12Q-22 -23 -10 -21Q-2 -31 4 -20Q18 -21 12 -12',gold);P('M-9 -4V15M2 -4V15',ivory)},
 ()=>{sword();ring(0,-8,13,light,2)},crown,gem,
 ()=>{P('M-5 0Q-2 -5 4 0Q26 0 16 19Q6 33 -10 23Q-24 10 -5 0ZM-4 0L10 -27L15 -24L3 2M-7 16L2 20',gold);ring(0,8,4,ivory)},
 ()=>vial('#c598ee'),star,wheel,
 ()=>{P('M0 -13Q-15 -22 -26 -18V19Q-14 15 0 22Q14 15 26 19V-18Q15 -22 0 -13V22M-18 -6L-8 -4M8 -4L18 -6M8 4L18 2',ivory,2.6)},
 ()=>{transform(0,-9,.6,0,star);P('M-24 10H24M-16 11V21M16 11V21M-22 22H22',gold,4)},
 ()=>{shape('M0 -26Q8 -10 16 1A17 17 0 1 1-16 1Z',red);P('M-10 5Q-11 13 -3 16',ivory)},
 ()=>{road();transform(14,-17,.39,0,sun)},()=>{wheel();P('M-10 -24L3 -6L-6 7L12 25',dark,6)},()=>{gem();P('M-20 -14Q-28 0 -20 12M20 -14Q28 0 20 12',ivory,2)},
 ()=>{shape('M-23 22Q-27 -27 0 -27Q28 -24 23 24L12 14L0 27L-12 16Z',light);shape('M-15 0L-9 -12L0 -17L10 -10L14 3L0 15Z',dark);P('M-9 -4L-4 -2M9 -4L4 -2',gold)},
 ()=>transform(0,0,.92,.3,()=>die(5)),()=>{transform(-9,5,.65,-.23,()=>die(5));transform(10,-9,.61,.16,()=>die(2))},
 signet,()=>{transform(0,2,.8,0,signet);P('M-25 2L-19 18L-9 25M25 2L19 18L9 25',ivory)},
 crossed,()=>{shape('M0 -6L-14 -18L-31 -21L-19 -7L-22 4L-8 3L0 18L8 3L22 4L19 -7L31 -21L14 -18Z',ivory);shape('M-8 -4L-4 10L0 -2L4 10L8 -4Z',red)},
 ()=>{P('M-22 -22L0 -14L22 -22L16 9L0 26L-16 9Z',gold);shape('M-16 -7L-4 -2L-8 4ZM16 -7L4 -2L8 4Z',light);P('M0 1V17',gold,2)},
 ...[0,1,2,3].map(k=>()=>animal(k)),()=>{shield();transform(0,0,.58,0,sword)},()=>{crossed();transform(0,0,.54,0,shield)},eye,
 ()=>{parcel();ring(0,0,6,gold,2,red)},()=>{vial('#b289e4');P('M-29 -12L-23 -5M-24 -23L-16 -15M17 -14L25 -22',red)},shield,road,note,
 ()=>{P('M-25 6Q-12 0 0 6T25 6M-20 15Q-10 10 0 15T20 15M-12 23H12',light);transform(0,-12,1.4,0,diamond)},
 ()=>vial(),()=>{P('M-15 -16Q15 -15 24 -25L20 -5L24 10Q3 1 -15 5ZM-15 4L-14 16L-6 18L-5 23H-19L-23 1V-13H-15',gold);P('M14 -13V3',ivory)},fire,
 ()=>{P('M-15 -21V26M-14 -20L15 -24L25 -5L-15 1',gold,3,'#4789a7')},arrow,cross,
 ()=>{P('M-22 22Q-34 -23 22 -22L-22 22',gold);arrow()},()=>{fire();P('M-25 25L25 19M25 25L-25 19',ivory)},
 ()=>{ring(-5,-5,15,gold,4);P('M7 7L22 22',ivory,5)},()=>{P('M-10 -24H10L17 -13L11 25H-11L-17 -13ZM0 -14V9M-9 -6H9',ivory)},
 ()=>{P('M0 26V-4',gold,3);rotate(5,()=>shape('M0 -1Q-12 -15 0 -27Q12 -15 0 -1Z',red));ring(0,0,4,ivory,0,gold)},()=>{wheel();P('M-12 0L-3 11L16 -9',dark,8);P('M-12 0L-3 11L16 -9',ivory,4)}
];
if(emblems.length!==54)throw Error('Bad insignia count '+emblems.length);
emblems.forEach((fn,i)=>{
 c.save();c.translate(i%9*192+96,Math.floor(i/9)*192+96);c.scale(2,2);c.lineCap='round';c.lineJoin='round';
 ring(0,0,46,dark,2,'#101922ee');ring(0,0,43,gold,1);ring(0,0,38,'#816644',1);
 rotate(4,()=>shape('M0 -46L4 -41L0 -36L-4 -41Z',gold));fn();c.restore();
});
return cv.toDataURL().split(',')[1];
});
fs.writeFileSync('Interface/RoadsBetween/Textures/Encounters/Insignia.png',Buffer.from(encoded,'base64'));
}finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
