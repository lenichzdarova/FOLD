// Run from this directory. Reads the shared textures one directory above.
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
for(const dir of ['../../PNG','../Parts','Cards'])for(const f of fs.readdirSync(dir).filter(n=>n.endsWith('.png'))){let id=f.slice(0,-4),file=dir+'/'+f,i=images[id]=await loadImage(file);tex[id]={file,width:i.width,height:i.height}}
const stats=['Сила','Восприятие','Выносливость','Харизма','Интеллект','Ловкость','Удача'],skills=['Лёгкое оружие','Тяжёлое оружие','Энергооружие','Рукопашная','Холодное оружие','Метание','Первая помощь','Доктор','Скрытность','Взлом','Кража','Ловушки','Наука','Ремонт','Красноречие','Торговля','Азартные игры','Натуралист'];
for(const n of ['Courier','Medic','Raider','Mechanic','Sniper','Scout']){let file='../PartyHUD/Portraits/'+n+'.png',i=images['P'+n]=await loadImage(file);tex['P'+n]={file,width:i.width,height:i.height}}
const names=['Живчик','Тяжеловес','Спринтер','Меткий глаз','Тяжёлая рука','Быстрый спуск','Везунчик','Острая бритва','Полевой врач','Привыкание','Чувствительность','Ночная жизнь','Наблюдатель','Умелец','Книжный червь','Одарённый'];
start('Creation');shell();
key('МАРК',14,8,105);key('ВОЗРАСТ   28',121,8,104);key('МУЖ.',227,8,56);key('ОБЛИК',285,8,78);
well(13,36,178,240);well(193,36,171,240);label('НАВЫКИ',381,24,12);well(368,32,259,244);
stats.forEach((s,i)=>{let y=47+i*32;text(s,22,y+16,10,G);num('0'+[5,7,5,6,6,7,4][i],106,y-1);key('−',139,y,19,21);key('+',159,y,19,21)})
let fields=[['Здоровье','30/30'],['Класс брони','7'],['Очки действия','8'],['Переносимый вес','150'],['Урон в ближнем','1'],['Инициатива','14'],['Скор. лечения','1'],['Критический','4%'],['Защита от яда','25%'],['Защита от рад.','10%']];
fields.forEach(([s,t],i)=>{let y=56+i*16;text(s,204,y,10,G);text(t,351,y,10,W,'right')});
fill(206,211,144,1,'#816946');lines(['Отравление       нет','Облучение        нет','Травмы           нет'],205,228,15,10,M);
skills.forEach((s,i)=>{let y=50+i*12.5,a=[0,9,14].includes(i);text(s,381,y,10,a?W:G);text([53,14,14,54,44,28,26,18,26,44,21,24,24,18,50,24,20,22][i]+'%',582,y,10,a?W:G,'right');img(a?'Glow':'Dark',595,y-10,11,11)})
label('СВОБОДНО',21,299);num('00',104,281);label('ОСОБЕННОСТИ   0 / 2',183,299);label('КЛЮЧЕВЫЕ НАВЫКИ   3 / 3',381,299);
well(13,307,351,130);names.forEach((s,i)=>{let x=i<8?23:191,y=325+i%8*14.5;if(i===3){fill(x-1,y-11,164,14,'#5de73133');fill(x-1,y-11,1,14,Y)}img('Dark',x+2,y-9,10,10);text(s,x+18,y,10,i===3?W:G)});
box('Brass',368,307,259,130);img('Target',379,329,84,84);text('МЕТКИЙ ГЛАЗ',472,333,12,W,'left',true);lines(['Вы стреляете','вдумчиво, экономя','каждый патрон.'],472,352,13,10,W);text('+10% к точности',472,401,10,G);text('+1 ОД за выстрел',472,416,10,'#ffb18b');
red('ОПЦИИ',21,443);red('ГОТОВО',389,443);red('ОТМЕНА',510,443);save();
const back=c;start('Appearance');ctx.drawImage(back,0,0,1920,1080,0,0,640,480);fill(0,0,640,480,'#080603a9');box('Hull',47,40,546,400,19);
label('ВНЕШНОСТЬ',72,71,13);label('ПОРТРЕТ',342,71,12);crt(68,86,188,292);img('CourierBody',84,104,155,251,true);
key('◀',275,103,30,30);key('▶',531,103,30,30);['Courier','Medic','Raider','Mechanic','Sniper','Scout'].forEach((n,i)=>{let x=313+i*35;fill(x,98,34,40,i?'#191208':Y);img('P'+n,x+2,101,30,34)});
well(269,146,295,231);
;['Телосложение','Голова','Причёска','Цвет волос','Борода','Оттенок кожи'].forEach((t,i)=>{let y=159+i*35;text(t,282,y+15,10,W);key('◀',385,y,23,23);key('▶',528,y,23,23);text(['Среднее','04','Короткая','Каштановый','Щетина','03'][i],468,y+15,10,G,'center')});
key('◀',104,385,24,22);key('▶',195,385,24,22);label('ПОВОРОТ',135,400,9);
red('ГОТОВО',315,388);red('ОТМЕНА',462,388);save();
for(let [n,val,port,attr,job,story,tag] of [['МАРК','01','Courier',[5,7,5,6,6,7,4],'КУРЬЕР',['Вырос у старой трассы.','Знает, какие двери','открывать отмычкой,','а какие — разговором.'],['Лёгкое оружие','Взлом','Красноречие']],['ВЕРА','02','Medic',[4,6,5,7,8,5,5],'МЕДИК',[],[]],['ЯН','03','Mechanic',[6,6,6,4,8,6,4],'ТЕХНИК',[],[]]].slice(0,1)){
start('Profiles');shell();label('ВЫБОР ПЕРСОНАЖА',29,41,15);text('01  /  03',600,41,12,W,'right');well(24,62,182,239);img('P'+port,35,73,160,160);key('◀',36,253,26,25);key('▶',167,253,26,25);text(n,114,270,13,W,'center',true);
well(211,62,182,239);stats.forEach((t,i)=>{text(t,227,92+i*31,11,G);text('0'+attr[i],375,92+i*31,12,W,'right')});crt(398,62,218,341);text(job,420,97,14,G,'left',true);lines(story,420,130,16,11,W);label('КЛЮЧЕВЫЕ НАВЫКИ',420,232);lines(tag,420,258,20,11,G);
well(24,308,369,95);label('ДРУГИЕ ПРОФИЛИ',38,331,10);img('PMedic',38,342,46,46);img('PMechanic',208,342,46,46);text('ВЕРА',91,361,12,W,'left',true);text('Медик',91,378,10,G);text('ЯН',261,361,12,W,'left',true);text('Техник',261,378,10,G);
['ВЫБРАТЬ','ИЗМЕНИТЬ','СОЗДАТЬ','НАЗАД'].forEach((t,i)=>key(t,26+i*149,417,142,32,11));save()}
start('Options');ctx.drawImage(back,0,0,1920,1080,0,0,640,480);fill(0,0,640,480,'#080603a9');box('Hull',201,94,238,292,18);label('ПРОФИЛЬ ГЕРОЯ',260,128,12);
['СОХРАНИТЬ ПРОФИЛЬ','ЗАГРУЗИТЬ ПРОФИЛЬ','ВЫГРУЗИТЬ В ТЕКСТ','СБРОСИТЬ ВЫБОР'].forEach((t,i)=>key(t,227,144+i*44,186,35,10));red('НАЗАД',283,340);save();
let used=new Set(Object.values(views).flatMap(v=>v.layers.map(l=>l[1])));for(let n of Object.keys(tex))if(!used.has(n)&&!tex[n].file.startsWith('Cards/'))delete tex[n];
fs.writeFileSync('Layout.json',JSON.stringify({viewport,overlayBase:{Appearance:'Creation',Options:'Creation'},scale:1,boxSourceMarginXY:[.18,.23],textures:tex,views}))
})()
