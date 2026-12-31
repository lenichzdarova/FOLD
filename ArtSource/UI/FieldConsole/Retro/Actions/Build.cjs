// Run from Actions with @napi-rs/canvas and DejaVu Sans fonts.
const {createCanvas,loadImage}=require('@napi-rs/canvas'),fs=require('fs');
const images={},views={},tex={},G='#65f444',W='#f6e8be',Y='#f8c757',M='#c2b9a2',D='#171914',R='#ff7e57';
let ctx,c,v;
const viewport={width:1920,height:1080};
let hud;
function start(name,w=640,h=480){
 c=createCanvas(viewport.width,viewport.height);ctx=c.getContext('2d');
 const overHud=['Inventory','Loot','Target','UseOn','Skilldex','Context','Amount','Timer'].includes(name);
 const width=w*2,height=h*2;
 let x=(1920-width)/2,y=(1080-height)/2;
 if(name==='Targeting')y=40;
 if(name==='HUD')y=1080-height;
 if(overHud)y=(880-height)/2;
 if(name==='Skilldex'){x=1600-width;y=880-height}
 if(name==='Context'){x=1080;y=370}
 v=views[name]={width:w,height:h,panel:[x,y,width,height],overHud,layers:[]};
 if(name!=='Menu'){
  ctx.drawImage(images.Depot,0,0,1920,1080);
  ctx.fillStyle=name==='HUD'?'#08080642':'#080806ad';ctx.fillRect(0,0,1920,1080);
  if(overHud)ctx.drawImage(hud,320,880,1280,200,320,880,1280,200);
 }
 ctx.translate(x,y);ctx.scale(2,2);
}
function save(){
 const id=Object.keys(views).at(-1),[x,y]=v.panel;
 if(id==='HUD')hud=c;v.width=1920;v.height=1080;
 for(const layer of v.layers){
  const op=layer[0],start=op==='fill'||op==='scanlines'?1:2;
  layer[start]=x+2*layer[start];layer[start+1]=y+2*layer[start+1];
  layer[start+2]*=2;
  if(op!=='text')layer[start+3]*=2;
  if(op==='box'){layer[6]*=2;layer[7]*=2}
  if(op==='scanlines')layer[5]*=2;
  if(layer[start]<0||layer[start+1]<0||layer[start]+(op==='text'?0:layer[start+2])>1920.01||layer[start+1]+(op==='text'?0:layer[start+3])>1080.01)throw Error(id+' outside viewport');
 }
 fs.writeFileSync(''+id+'.jpg',c.toBuffer('image/jpeg',86));
}
function fill(x,y,w,h,color){ctx.fillStyle=color;ctx.fillRect(x,y,w,h);v.layers.push(['fill',x,y,w,h,color])}
function text(str,x,y,size=11,color=G,align='left',bold=false){
 ctx.font=(bold?'bold ':'')+size+'px "'+(bold?'DejaVu Sans':'DejaVu Sans Mono')+'"';ctx.textAlign=align;
 ctx.fillStyle='#080701cc';ctx.fillText(str,x+.8,y+1);ctx.fillStyle=color;ctx.fillText(str,x,y);
 const w=ctx.measureText(str).width,left=x-(align==='center'?w/2:align==='right'?w:0);
 if(left<0||left+w>v.width||y>v.height)throw Error(str);
 v.layers.push(['text',str,x,y,size,color,align,bold])
}
function img(n,x,y,w,h,fit=false){
 let i=images[n];if(!i)throw Error(n);
 if(fit){let s=Math.min(w/i.width,h/i.height);x+=(w-i.width*s)/2;y+=(h-i.height*s)/2;w=i.width*s;h=i.height*s}
 ctx.drawImage(i,x,y,w,h);v.layers.push(['image',n,...[x,y,w,h].map(t=>+t.toFixed(2))])
}
function box(n,x,y,w,h,a=10,b=a){
 let i=images[n],u=Math.round(i.width*.18),t=Math.round(i.height*.23);
 a=Math.min(a,w/2-1);b=Math.min(b,h/2-1);
 let sx=[0,u,i.width-u,i.width],sy=[0,t,i.height-t,i.height],dx=[x,x+a,x+w-a,x+w],dy=[y,y+b,y+h-b,y+h];
 for(let r=0;r<3;r++)for(let j=0;j<3;j++)ctx.drawImage(i,sx[j],sy[r],sx[j+1]-sx[j],sy[r+1]-sy[r],dx[j],dy[r],dx[j+1]-dx[j],dy[r+1]-dy[r]);
 v.layers.push(['box',n,x,y,w,h,a,b])
}
function shell(){box('Hull',0,0,v.width,v.height,21)}
function crt(x,y,w,h){box('CRT',x,y,w,h,14)}
function well(x,y,w,h){box('Well',x,y,w,h,9)}
function label(s,x,y,size=10){text(s,x,y,size,Y,'left',true)}
function key(t,x,y,w,h=25,s=10){box('Keycap',x,y,w,h,9,7);text(t,x+w/2,y+h/2+s*.35,s,W,'center',true)}
function red(t,x,y){img('HandButton',x,y,20,20);label(t,x+23,y+14,10)}
function lines(arr,x,y,step=16,size=11,color=G){arr.forEach((s,i)=>text(s,x,y+step*i,size,color))}
function num(t,x,y){[...t].forEach((a,i)=>{well(x+i*15,y,16,24);text(a,x+8+i*15,y+18,16,W,'center',true)})}
function slot(n,x,y,w=64,h=48){box('Pocket',x,y,w,h,8);if(n)img(n,x+4,y+3,w-8,h-6,true)}
function tiles(arr,x,y,k=5){well(x-4,y-4,73,k*48+8);for(let i=0;i<k;i++){let [n,count]=arr[i]||[];if(n)img(n,x+2,y+i*48+2,61,44,true);if(count)text('×'+count,x+2,y+i*48+44,10,W);fill(x+2,y+i*48+47,60,1,'#6864597d')}}
function arrows(x,y){key('▲',x,y,21,21);key('▼',x,y+22,21,21)}
function highlight(x,y,w){fill(x,y,w,16,'#7be13d31');fill(x,y,2,16,Y)}
const bag=[['Ammo',24],['Bandage',3],['Antidote'],['DoorKey'],['Coins',16],['Pistol'],['Knife']],wares=[['Medkit'],['Vest'],['Knife'],['Optics'],['Ammo',6],['Pack']];
(async()=>{
for(const dir of ['../../PNG','../Parts','Icons'])for(const f of fs.readdirSync(dir).filter(n=>n.endsWith('.png'))){let id=f.slice(0,-4),file=dir+'/'+f,i=images[id]=await loadImage(file);tex[id]={file,width:i.width,height:i.height}}
for(const n of ['Courier','Medic']){let file='../PartyHUD/Portraits/'+n+'.png',i=images['P'+n]=await loadImage(file);tex['P'+n]={file,width:i.width,height:i.height}}
function icon(n,x,y,w,color=W){
 const mask=createCanvas(96,96),g=mask.getContext('2d');g.drawImage(images[n],0,0);g.globalCompositeOperation='source-in';g.fillStyle=color;g.fillRect(0,0,96,96);ctx.drawImage(mask,x,y,w,w);v.layers.push(['mask',n,x,y,w,w,color])
}
function title(n,t,x=17,y=11){icon(n,x,y,25,Y);label(t,x+31,y+17,12)}
function face(n,x,y,w=54){box('Pocket',x,y,w,w,6);img('P'+n,x+4,y+4,w-8,w-8)}
function info(x,y,w,left,right,col=G){text(left,x,y,10,W);text(right,x+w,y,10,col,'right')}
function weight(x,y,txt,warning=false){icon('Carry',x,y-14,17,warning?R:W);text(txt,x+20,y,10,warning?R:G)}
function amount(x,y){key('−',x,y,26,26,14);num('01',x+32,y+1);key('+',x+67,y,26,26,14);key('ВСЁ',x+97,y,39,26,9)}
start('Transfer',476,309);shell();title('Transfer','ПЕРЕДАЧА СНАРЯЖЕНИЯ');
well(16,43,207,75);well(253,43,207,75);
face('Courier',24,53);face('Medic',261,53);
label('МАРК',86,67);label('ВРАЧ',323,67);weight(85,94,'32 → 31 / 150');weight(322,94,'18 → 19 / 125');icon('Transfer',225,67,26,Y);
crt(16,123,444,127);slot('Bandage',33,139,74,58);text('Перевязочный пакет',122,155,13,G);text('В рюкзаке  3 шт.',122,179,11,W);
icon('Split',35,209,22);text('Количество',61,225,10,W);amount(146,205);text('Останется  2',437,224,10,G,'right');red('ПЕРЕДАТЬ',28,264);red('ОТМЕНА',354,264);save();
start('Treatment',478,322);shell();title('Doctor','ЛЕЧЕНИЕ ТРАВМЫ');well(15,42,448,75);
face('Medic',24,52);label('ИСПОЛНИТЕЛЬ',84,66,9);text('Врач',84,90,12,G);icon('FirstAid',220,62,32,G);face('Courier',270,52);label('ПАЦИЕНТ',333,66,9);text('Марк',333,90,12,G);
crt(15,121,448,143);lines(['Правая рука','Левая рука','Правая нога','Левая нога'],39,153,23,11);highlight(32,141,178);text('ТРАВМА',202,153,10,Y,'right',true);fill(220,139,1,107,'#53663e');
;[['Здоровье','22 / 32'],['Доктор','65%'],['Шанс успеха','70%'],['Время','30 мин'],['Попыток','2 / 3']].forEach(([l,r],i)=>info(237,153+i*21,199,l,r));red('ЛЕЧИТЬ',27,278);red('ОТМЕНА',354,278);save();
start('Quote',491,318);shell();title('Barter','УСЛОВИЯ ОБМЕНА');well(15,44,461,65);face('Courier',22,49);label('МАРК',84,69);text('Торговля  42%',84,90,10,G);weight(296,84,'32 → 30 / 150');
crt(15,112,461,156);info(36,140,416,'Отдаёте    Перевязочный пакет × 3','30');info(36,162,416,'Получаете  Сыворотка × 1','30');fill(36,175,416,1,'#476631');info(36,193,416,'Цена продавца до скидки','35');info(36,214,416,'Навык и репутация','−5');info(36,240,416,'Доплата','0',Y);red('ОБМЕНЯТЬ',26,275);red('НАЗАД',391,275);save();
start('Targeting',419,112);shell();icon('UseOn',19,21,34,Y);label('ПРИМЕНИТЬ ПРЕДМЕТ',61,34,11);text('Марк  →  Врач',61,54,11,W);well(18,65,383,30);text('Перевязочный пакет   × 1',28,85,11,G);text('Esc  Отмена',388,85,10,W,'right');icon('FirstAid',356,18,33,G);save();
let used=new Set(Object.values(views).flatMap(v=>v.layers.map(l=>l[1])));for(let n of Object.keys(tex))if(!used.has(n)&&!tex[n].file.startsWith('Icons/')&&n!=='Depot')delete tex[n];
fs.writeFileSync('Layout.json',JSON.stringify({viewport,scale:1,boxSourceMarginXY:[.18,.23],textures:tex,views},null,1))
})()
