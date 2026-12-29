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
 fs.writeFileSync('FullHD/'+id+'.jpg',c.toBuffer('image/jpeg',86));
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
for(const dir of ['../PNG','Parts'])for(const f of fs.readdirSync(dir).filter(n=>n.endsWith('.png'))){let id=f.slice(0,-4),file=dir+'/'+f,i=images[id]=await loadImage(file);tex[id]={file,width:i.width,height:i.height}}
start('HUD',640,100);shell();crt(0,0,216,100);
lines(['• Вы видите часового.','• Начало боя.','• Выстрел в торс.','• Нанесено 12 урона.','• Осталось 4 ОД.'],17,25,13,10);
img('HandButton',219,2,30,30);key('ИНВ',218,33,32,26,10);img('GearButton',221,62,26,30);
box('Hull',252,0,201,100);for(let i=0;i<10;i++)img(i<4?'Glow':'Dark',277+15*i,1,13,15);
box('Brass',255,17,195,81);img('Pistol',287,22,101,70,true);label('ОД 4',264,88);label('ОДИН.',393,32);
well(434,24,12,62);for(let i=0;i<8;i++)img(i<2?'AmmoEmpty':'AmmoFull',437,28+i*7,6,6);
box('Hull',452,0,65,100);label('HP',459,19);num('038',465,20);label('AC',459,61);num('012',465,62);
img('SkillButton',522,2,27,26);['КАР','ПЕР','ПИП'].forEach((s,i)=>key(s,520,29+22*i,33,21,9));
well(555,0,85,100);img('TurnLamp',589,7,17,17);key('ХОД',572,25,49,26);key('БОЙ',572,52,49,26);img('Shutter',566,82,63,12);save();
start('Inventory',499,377);shell();tiles(bag,29,39,6);arrows(103,37);
well(132,31,77,118);img('CourierBody',138,41,60,100,true);label('БРОНЯ',148,171);slot('Vest',126,181,90,61);
label('РУКА  I',128,263);label('РУКА  II',226,263);slot('Pistol',124,271,90,61);slot('Knife',218,271,90,61);
crt(228,24,248,224);lines(['Курьер','──────────────────────────','СЛ  06   Здоровье    38/42','ВС  07   Класс брони    12','ВН  05   Сопротивление 15%','ХР  04   Электричество  5%','ИН  08   Огонь         10%','ЛВ  06   Взрыв          5%','УД  04   Плазма         0%','','Вес             34 / 125'],247,53,16,11);
img('Grill',330,266,118,36);red('ГОТОВО',358,317);save();
start('UseOn',292,376);shell();tiles(bag,26,40,6);arrows(99,41);well(138,36,127,150);img('GuardBody',155,47,92,128,true);label('ЧАСОВОЙ',165,207);lines(['Применить','предмет'],145,238,16,12,W);red('ОТМЕНА',150,309);save();
start('Loot',537,376);shell();tiles(bag,28,40,6);arrows(103,38);tiles(wares,444,40,6);arrows(412,38);
for(let i=0;i<2;i++){let x=144+132*i;well(x,34,112,155);img(i?'Pack':'CourierBody',x+10,45,92,130,true);label(i?'РЮКЗАК':'КУРЬЕР',x+31,210)}
img('Vent',161,232,212,37);red('ВЗЯТЬ ВСЁ',164,307);red('ГОТОВО',306,307);save();
function talk(mode){
 start(mode);shell();box('Well',78,2,484,226,28);img(mode==='Dialogue'?'GuardWide':'Depot',126,9,388,205);
 for(let y=10;y<214;y+=3){ctx.fillStyle='#01050024';ctx.fillRect(126,y,388,1)}
 v.layers.push(['scanlines',126,9,388,205,3]);
 img('Tube',14,22,57,139,true);img('Wire',519,74,114,139,true);img('Speaker',541,9,86,86,true);img('Gauge',20,164,85,76,true);
 crt(110,215,420,78);lines(['Стой. За воротами карантин. Врач велел никого','не пускать, пока не привезут сыворотку.','А ты, я смотрю, налегке. Где груз?'],135,240,15,11);
 box('Hull',0,288,640,192,18);
 if(mode==='Barter'){
  tiles(bag,85,302,3);tiles(wares,492,302,3);tiles([['Coins',16],['Ammo',24]],199,302,3);tiles([['Medkit']],376,302,3);
  label('64',222,467);label('64',398,467);key('ОБМЕН',281,336,80);key('НАЗАД',281,374,80);arrows(158,307);arrows(463,307)
 }else{
  crt(100,299,440,165);lines(['▪ Проверь накладную. Я здесь за грузом.','▪ Что случилось за воротами?','▪ Отойди. Я пройду сам.','▪ Ладно, вернусь позже.'],127,345,23,11);
  well(15,311,70,43);text('$ 016',29,337,12);img('Grill',18,365,62,32);red('ЛОГ',22,417);
  red('ТОРГ',552,317);img('Dial',556,359,54,54,true);img('Shutter',552,428,65,13)
 }
 save()
}
;['Dialogue','SceneTalk','Barter'].forEach(talk);
start('Review');shell();crt(32,26,576,371);lines(['ЧАСОВОЙ','Стой. За воротами карантин.','','КУРЬЕР','Что случилось за воротами?','','ЧАСОВОЙ','Врач велел никого не пускать, пока не привезут сыворотку.'],69,83,27,13);arrows(562,314);red('ГОТОВО',478,424);save();
const stats=['Сила','Восприятие','Выносливость','Харизма','Интеллект','Ловкость','Удача'],skills=['Лёгкое оружие','Тяжёлое оружие','Энергооружие','Рукопашная','Холодное оружие','Метание','Первая помощь','Доктор','Скрытность','Взлом','Кража','Ловушки','Наука','Ремонт','Красноречие','Торговля','Азартные игры','Натуралист'];
for(let create of [false,true]){
 start(create?'Creation':'Sheet');shell();key('КУРЬЕР',17,8,138);key('ВОЗРАСТ   28',161,8,121);key('МУЖ.',289,8,78);
 well(14,39,175,241);stats.forEach((s,i)=>{let y=49+i*32;text(s,24,y+15,10,i?G:W);num(['06','07','05','04','08','06','04'][i],106,y-1);if(create){key('−',138,y,19,21);key('+',158,y,19,21)}});
 well(193,39,174,241);lines(['Здоровье     38/42','Отравление','Облучение','Травма глаз','Правая рука','Левая рука','Правая нога','Левая нога','','Класс брони     12','Очки действия    7','Переносимый вес 125','Урон в ближнем   3','Сопротивление  15%','Инициатива      14','Критический     4%'],205,59,14,10);
 label('НАВЫКИ',388,23);well(373,30,249,250);skills.forEach((s,i)=>{let y=49+i*12.7;let active=[0,7,14].includes(i);text(s,386,y,10,active?W:G);text([78,24,19,41,20,32,55,64,34,48,22,18,37,60,72,39,18,29][i]+'%',569,y,10,active?W:G,'right');if(create)img(active?'Glow':'Dark',587,y-10,11,11)});
 if(create){label('СВОБОДНО',22,304);num('00',110,287);label('ОСОБЕННОСТИ',184,304);label('КЛЮЧЕВЫЕ   3 / 3',396,304)}
 else{label('УРОВЕНЬ   04',19,302);label('ОПЫТ   6 280',172,302);label('ОЧКИ НАВЫКОВ   12',395,302);key('−',572,286,21,21);key('+',595,286,21,21)}
 if(!create)['ПЕРКИ','КАРМА','УБИЙСТВА'].forEach((t,i)=>key(t,16+i*115,314,114,23));
 well(14,create?316:339,347,create?116:93);lines(create?['○ Быстрый обмен       ○ Ночная жизнь','○ Тяжёлая рука        ○ Меткость','○ Удачливый           ○ Техник','○ Ловкость рук        ○ Выносливый']:['Крепкая спина','Ночное зрение','Быстрое лечение'],30,create?340:360,18,11);
 box('Brass',369,314,256,120);img('Strength',380,332,81,81);text('СИЛА',476,345,13,W,'left',true);lines(['Влияет на вес','снаряжения и урон','в ближнем бою.'],477,368,15,10,W);
 red('ОПЦИИ',22,443);red('ГОТОВО',383,443);red('ОТМЕНА',502,443);save()
}
start('Perks',573,230);shell();label('ВЫБЕРИТЕ СПОСОБНОСТЬ',26,28);
well(20,40,214,145);highlight(32,54,180);lines(['Крепкая спина','Механик','Меткий глаз','Следопыт','Переговорщик','Лекарь'],36,66,19);arrows(236,53);img('Endurance',273,43,105,105);label('КРЕПКАЯ СПИНА',390,62);lines(['Позволяет нести','больше снаряжения.'],390,91,16,11,W);red('ГОТОВО',269,191);red('ОТМЕНА',450,191);save();
start('Select');img('Depot',0,0,640,480);fill(0,0,640,480,'#0c09069f');box('Hull',40,70,560,300,17);img('Courier',63,99,150,150);key('◀',69,268,30);key('▶',177,268,30);label('КУРЬЕР',113,284);well(229,95,134,240);lines(stats.map((s,i)=>s.padEnd(13)+[6,7,5,4,8,6,4][i]),240,123,24,11);crt(369,94,211,241);lines(['Курьер','Бывший проводник.','Знает короткий путь','через перевал.','','Ключевые навыки','• Лёгкое оружие','• Доктор','• Красноречие'],392,126,19,10);['ВЫБРАТЬ','ИЗМЕНИТЬ','СОЗДАТЬ','НАЗАД'].forEach((s,i)=>key(s,43+i*141,390,131,32));save();
start('Target',504,309);shell();crt(11,10,482,246);img('GuardScan',189,29,127,210,true);
const zones=[['Голова',252,38],['Правая рука',220,99],['Пах',252,131],['Правая нога',235,185],['Глаза',254,47],['Торс',252,85],['Левая рука',287,105],['Левая нога',272,185]];
zones.forEach(([s,x,y],i)=>{let l=i<4,k=60+i%4*51,a=l?175:327;fill(Math.min(a,x),y,Math.abs(a-x)+1,1,G);fill(a,Math.min(y,k-3),1,Math.abs(y-k+3)+1,G);fill(l?158:327,k-3,19,1,G);text(s,l?67:350,k,10,i===5?Y:G);text([52,63,59,65,32,78,63,65][i]+'%',l?32:446,k,11,W)});
img('Reticle',236,69,32,32);label('ЧАСОВОЙ',27,282);text('5 ОД   ~12 урона',136,282,11,W);red('ВЫСТРЕЛ',294,267);red('ОТМЕНА',404,267);save();
start('Skilldex',185,368);shell();label('НАВЫКИ',56,28,14);
[8,9,10,11,6,7,12,13].forEach((i,j)=>{key(skills[i],13,44+j*34,114,30,10);well(128,44+j*34,45,30);text([34,48,22,18,55,64,37,60][j]+'%',136,64,11)});
red('ОТМЕНА',51,331);save();
for(const [id,title] of [['Status','СОСТОЯНИЕ'],['Journal','ЗАДАНИЯ'],['CombatLog','БОЕВОЙ ЖУРНАЛ'],['Rest','БУДИЛЬНИК'],['Archive','АРХИВ']]){
 start(id);shell();box('Brass',15,11,477,51);num('14',32,24);label('ИЮЛ',72,41,14);num('2241',117,24);num('1726',249,24);img('Grill',364,18,109,36);
 crt(86,55,423,397);text(title,297,100,14,G,'center',true);fill(128,110,336,1,'#4ba044');
 ;['СТАТУС','КАРТА','АРХИВ'].forEach((s,i)=>{img('RedKey',34,133+78*i,32,32);label(s,27,178+78*i,9)});
 img('Wire',514,17,100,80,true);img('Gauge',514,107,99,103,true);img('Speaker',524,219,83,85,true);img('Lever',526,318,73,85,true);red('ВЫХОД',519,427);red('ЧАСЫ',19,398);
 if(id==='Status'){lines(['День 4                    Карма +12','','Поселение','  Сыворотка','','Контрольный пункт','  Проход открыт','','Боевой журнал'],130,144,24,13);highlight(126,199,324)}
 if(id==='Journal')lines(['ПОСЕЛЕНИЕ','','1. Заберите сыворотку на складе.','   Вернитесь к фельдшеру.','','2. Найдите ключ от ворот.'],128,152,24,13);
 if(id==='CombatLog')lines(['Раунд 01','','Курьер   →  Часовой       12','Часовой  →  Курьер         4','','Раунд 02','','Курьер   →  Часовой       20 !'],128,151,23,13);
 if(id==='Rest')lines(['Отдыхать 10 минут','Отдыхать 30 минут','Отдыхать 1 час','Отдыхать 3 часа','До утра','До вечера','До выздоровления'],132,149,32,13);
 if(id==='Archive')lines(['Записи и сообщения','','Бортовой журнал','Приказ коменданта','Записка фельдшера'],128,151,24,13);
 key('◀',132,398,41);key('▶',424,398,41);save()
}
start('World');shell();img('Atlas',18,18,450,443);for(let i=0;i<10;i++){fill(18+i*45,18,1,443,'#24170455');fill(18,18+i*45,450,1,'#24170455')}
;[[95,104,'Перевал'],[246,216,'Поселение'],[370,375,'Склад']].forEach(([x,y,s])=>{img('GreenLight',x,y,18,18);text(s,x+9,y+33,11,W,'center',true)});
img('Reticle',235,205,40,40);num('1726',520,36);img('Gauge',509,80,89,80,true);well(477,176,151,190);['ПЕРЕВАЛ','ПОСЕЛЕНИЕ','СКЛАД'].forEach((s,i)=>key(s,487,189+39*i,130,31));img('Grill',492,315,120,31);red('ГОРОД',510,378);red('ВЫХОД',510,423);save();
for(let town of [true,false]){
 start(town?'Town':'Automap',town?640:519,480);shell();let w=v.width-121;crt(9,11,w,455);let left=w+17;
 const blocks=[[40,45,85,110],[161,51,108,74],[55,207,127,85],[222,184,105,128],[93,343,94,55],[252,354,72,49]];
 for(let [x,y,a,b] of blocks){
  x*=w/398;a*=w/398;
  fill(x,y,a,b,'#42b85417');fill(x,y,a,2,G);fill(x,y,2,b,G);fill(x+a,y,2,b,G);fill(x,y+b,a/3,2,G);fill(x+a*.54,y+b,a*.46,2,G)
 }
 img('GreenLight',197,154,14,14);if(town){text('Ворота',67,106,12);text('Склад',313,244,12);text('Рынок',106,256,12)}
 label(town?'ПОСЕЛЕНИЕ':'КАРТА',left+6,53);img('Selector',left+5,84,76,71,true);img('Grill',left,188,82,49);red(town?'ВХОД':'СКАН',left,289);red('НАЗАД',left,395);save()
}
start('Menu',960,540);img('Depot',0,0,960,540);fill(0,0,284,540,'#08090669');img('Wordmark',38,57,213,94,true);box('Hull',52,179,179,269,17);
;['ЗНАКОМСТВО','НОВАЯ ИГРА','ЗАГРУЗКА','НАСТРОЙКИ','ТИТРЫ','ВЫХОД'].forEach((s,i)=>red(s,73,203+i*38));save();
for(let loading of [false,true]){
 start(loading?'Load':'Save');shell();label(loading?'ЗАГРУЗКА ИГРЫ':'СОХРАНЕНИЕ ИГРЫ',40,42,16);
 crt(20,59,283,360);highlight(42,86,236);
 for(let i=0;i<10;i++){text(String(i+1).padStart(2,'0')+'   '+(i?'Пусто':'Курьер у проходной'),50,99+i*32,12,i?G:W)}
 arrows(304,85);box('Well',344,58,248,157);img('Depot',356,70,224,133);
 crt(335,222,266,196);lines(['Курьер','14 июля 2241 г.  17:26','','Поселение','Контрольный пункт','','День 4'],360,257,19,12);red('ГОТОВО',62,436);red('ОТМЕНА',450,436);save()
}
start('Options',218,285);shell();['СОХРАНИТЬ','ЗАГРУЗИТЬ','НАСТРОЙКИ','ВЫХОД','ГОТОВО'].forEach((s,i)=>key(s,30,25+48*i,158,42,13));save();
start('Preferences');shell();label('НАСТРОЙКИ',25,38,16);
;['СЛОЖНОСТЬ','БОЙ','НАСИЛИЕ','ПОДСВЕТКА','СУБТИТРЫ','БЕГ'].forEach((s,i)=>{let x=34+i%2*137,y=74+Math.floor(i/2)*116;label(s,x,y);img('Selector',x+6,y+9,82,74,true)});
;['Скорость боя','Скорость текста','Общая громкость','Музыка','Звуки','Речь','Яркость','Чувствительность мыши'].forEach((s,i)=>{let y=65+44*i;text(s,316,y,11,W);well(313,y+6,284,12);img('RedKey',365+i*19,y+2,19,19)});red('ПО УМОЛЧАНИЮ',32,433);red('ГОТОВО',309,433);red('ОТМЕНА',489,433);save();
for(let id of ['Amount','Timer','Confirm']){
 start(id,259,162);shell();let confirm=id==='Confirm';label(confirm?'ПЕРЕЗАПИСАТЬ ИГРУ?':id==='Timer'?'ТАЙМЕР':'КОЛИЧЕСТВО',35,33,12);
 if(confirm){crt(21,46,217,58);text('Запись будет заменена.',43,80,11)}
 else{img(id==='Timer'?'Gauge':'Ammo',21,46,66,56,true);num(id==='Timer'?'030':'006',100,64);key('+',152,52,22,22);key('−',152,76,22,22);key(id==='Timer'?'СЕК':'ВСЕ',182,64,49)}
 red(confirm?'ДА':'ГОТОВО',25,117);red('ОТМЕНА',143,117);save()
}
start('Party');shell();img('TraderBody',37,44,144,300,true);label('СПУТНИК',62,371);crt(206,25,406,277);lines(['Здоровье    32 / 38','Оружие      Нож','Броня       Жилет','','Дистанция   Рядом','Стиль       Осторожный','Цель        Ближайшая'],242,73,28,13);
;['ОРУЖИЕ','БРОНЯ','ТАКТИКА'].forEach((s,i)=>key(s,216+i*128,325,123,40));red('ОБМЕН',50,427);red('ГОТОВО',487,427);save();
// One sample action. In game the row count comes from the filtered option list.
start('Context',146,38);well(0,0,146,38);img('Optics',7,7,24,24,true);text('Осмотреть',42,24,12,W);save();
start('Quick');shell();label('СОХРАНЕНИЕ ИГРЫ',40,42,16);
crt(20,59,283,360);highlight(42,86,236);text('01   Quick',50,99,12,W);img('Cartridge',76,161,167,122,true);text('Ячейка занята',80,345,12);
box('Well',344,58,248,157);img('Depot',356,70,224,133);
crt(335,222,266,196);lines(['Курьер','14 июля 2241 г.  17:26','','Поселение','Контрольный пункт','','День 4'],360,257,19,12);red('СОХРАНИТЬ',51,436);red('ЗАГРУЗИТЬ',239,436);red('ОТМЕНА',450,436);save();
for(const [id,title,value] of [['Name','ИМЯ','Курьер'],['Age','ВОЗРАСТ','28'],['Gender','ПОЛ','МУЖ.']]){
 start(id,259,162);shell();label(title,34,32,12);crt(56,44,147,55);text(value,130,79,16,G,'center');
 if(id!=='Name'){key('◀',25,58,26);key('▶',209,58,26)}red('ГОТОВО',25,117);red('ОТМЕНА',143,117);save()
}
start('Tactics');shell();label('ТАКТИКА СПУТНИКА',35,47,15);img('TraderBody',33,80,125,287,true);
;['Оружие','Дистанция','Цель','Лечение','Отступление','Атаки по площади'].forEach((t,i)=>{let y=80+i*52;label(t,174,y+20);key('◀',335,y,30,30);well(369,y,184,30);text(['Лучшее','Рядом','Ближайшая','При ранении','Тяжёлая рана','Осторожно'][i],460,y+20,11,G,'center');key('▶',557,y,30,30)});
red('ОТМЕНА',43,428);red('ГОТОВО',485,428);save();
fs.writeFileSync('FullHD/Layout.json',JSON.stringify({viewport,scale:1,boxSourceMarginXY:[.18,.23],textures:tex,views}))
})()
