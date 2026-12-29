// Reference coordinates in logical pixels. Run with Node and @napi-rs/canvas.
const {createCanvas,loadImage}=require('@napi-rs/canvas'),fs=require('fs');
const images={},green='#abe982',amber='#ffbf5d',ivory='#f1d9a8',muted='#aaa28b';
let c,g;
function scene(h){c=createCanvas(1280,h);g=c.getContext('2d');g.fillStyle='#141510';g.fillRect(0,0,1280,h)}
function save(name){fs.writeFileSync(__dirname+'/'+name+'.jpg',c.toBuffer('image/jpeg',94))}
function img(n,x,y,w,h){g.drawImage(images[n],x,y,w,h)}
function box(n,x,y,w,h,a=24,b=22,rx=.13,ry=.18){
 const i=images[n],u=Math.round(rx*i.width),v=Math.round(ry*i.height);
 let sx=[0,u,i.width-u,i.width],sy=[0,v,i.height-v,i.height],dx=[x,x+a,x+w-a,x+w],dy=[y,y+b,y+h-b,y+h];
 for(let r=0;r<3;r++)for(let t=0;t<3;t++)g.drawImage(i,sx[t],sy[r],sx[t+1]-sx[t],sy[r+1]-sy[r],dx[t],dy[r],dx[t+1]-dx[t],dy[r+1]-dy[r])
}
function txt(t,x,y,size=20,col=green,align='left',bold=false){
 g.font=(bold?'bold ':'')+size+'px "'+(bold?'DejaVu Sans':'DejaVu Sans Mono')+'"';g.textAlign=align;g.fillStyle='#0009';g.fillText(t,x+1,y+2);g.fillStyle=col;g.fillText(t,x,y)
}
function key(t,x,y,w,h=58,n='Key'){box(n,x,y,w,h,26,17,.24,.34);txt(t,x+w/2,y+h/2+6,16,n==='KeyBrass'?'#271708':ivory,'center',true)}
function panel(name,title){
 scene(750);box('Window',36,18,1208,714,82,42,.18,.16);img('Amber',118,68,29,29);txt(title,160,91,24,ivory,'left',true);
 box('PortraitFrame',116,116,302,302,32,31);img(name,145,145,244,244)
}
(async()=>{
 for(let f of fs.readdirSync(__dirname+'/PNG'))images[f.slice(0,-4)]=await loadImage(__dirname+'/PNG/'+f);
 scene(254);box('Steel',12,12,1256,230,25,24);
 img('Monitor',32,34,358,186);
 ['КУРЬЕР','› Осмотрен вагон.','› Найдено 6 патронов.','› Начался бой.'].forEach((t,i)=>txt(t,91,90+i*26,17,i?green:amber));
 txt('ОЗ',504,58,16,ivory,'center',true);img('Counter',407,60,194,101);
 ['0','3','8'].forEach((d,i)=>txt(d,467+i*37,124,36,'#ffdfae','center',true));
 txt('ОД    7',504,174,16,ivory,'center',true);box('LampBed',387,178,234,44,21,15,.16,.36);
 for(let i=0;i<10;i++)img(i<7?'On':'Off',404+20*i,190,20,20);
 box('WeaponWell',623,33,316,186);img('Pistol',662,52,115,109);txt('Пистолет',843,92,18,ivory,'center',true);txt('06 / 12',843,127,21,amber,'center');
 key('РУКА',645,151,117,49,'KeyBrass');key('ЗАРЯДИТЬ',764,151,154,49);
 ['ВЕЩИ','ПЕРСОНАЖ','ЖУРНАЛ'].forEach((s,i)=>key(s,942,36+i*61,160,60));
 key('ПРИЦЕЛ',1104,36,142,65);key('ХОД',1104,104,142,113,'KeyRed');save('hud');
 panel('Guard','ЧАСОВОЙ');txt('КОНТРОЛЬНЫЙ ПУНКТ',1136,91,17,muted,'right');
 box('Terminal',426,116,733,302,44,34);txt('ПРОХОДНАЯ   /   ПОСТ 02',486,189,19,amber,'left',true);
 ['Стой. За воротами карантин. Врач велел никого','не пускать, пока не привезут сыворотку.','','А ты, я смотрю, налегке. Где груз?'].forEach((t,i)=>txt(t,486,241+i*33,21));
 box('Inset',115,427,1044,190,40,22);
 g.fillStyle='#7bad4833';g.fillRect(158,454,961,35);
 ['Проверь накладную. Я здесь за грузом.','Что случилось за воротами?','Отойди. Я пройду сам.','Ладно, вернусь позже.'].forEach((t,i)=>txt((i+1)+'.  '+t,180,478+i*35,19,i?green:'#d7ffac'));
 txt('1–9   Выбрать ответ',139,661,17,muted);key('ВЫХОД  ·  ESC',937,621,212,59);save('dialogue');
 panel('Courier','КУРЬЕР');txt('УРОВЕНЬ   04',464,90,18,ivory,'left',true);txt('ОПЫТ   6 280',678,90,18);txt('ОЧКИ НАВЫКОВ   12',1133,90,18,amber,'right');
 box('Inset',116,427,302,187);txt('СОСТОЯНИЕ',152,475,17,amber,'left',true);
 ['ОЗ            38 / 42','Броня              11','Инициатива         14','Ушиб руки'].forEach((t,i)=>txt(t,152,505+i*25,17,i===3?amber:ivory));
 function list(x,w,title,names,vals){
 box('Terminal',x,116,w,498,30,39);txt(title,x+47,192,18,amber,'left',true);
 names.split(',').forEach((s,i)=>{let y=245+i*40;txt(s,x+47,y,18);txt(vals[i],x+w-47,y,18,ivory,'right');g.fillStyle='#b4c49132';g.fillRect(x+47,y+12,w-94,1)})}
 list(426,349,'ХАРАКТЕРИСТИКИ','Сила,Восприятие,Выносливость,Харизма,Интеллект,Ловкость,Удача',[6,7,5,4,8,6,4]);
 list(780,379,'НАВЫКИ','Лёгкое оружие,Метание,Рукопашная,Медицина,Взлом,Ремонт,Скрытность,Красноречие,Торговля',[78,32,41,55,48,60,34,72,39].map(n=>n+'%'));
 key('ГОТОВО',942,621,206,59,'KeyBrass');save('sheet')
})()
