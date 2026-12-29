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
 // Additional screens. Sample values only.
 function frame(title,sub){
  scene(750);box('Window',36,18,1208,714,82,42,.18,.16);img('Amber',118,68,29,29);
  txt(title,160,91,24,ivory,'left',true);txt(sub,1139,91,17,amber,'right')
 }
 function fit(n,x,y,w,h){let i=images[n],s=Math.min(w/i.width,h/i.height);img(n,x+(w-i.width*s)/2,y+(h-i.height*s)/2,i.width*s,i.height*s)}
 function section(t,x,y){txt(t,x,y,17,amber,'left',true)}
 function row(x,y,w){g.fillStyle='#92bd5426';g.fillRect(x,y,w,38);g.fillStyle=amber;g.fillRect(x,y,3,38)}
 function back(t='НАЗАД'){key(t,118,621,177)}
 function slot(x,y,w,n,count,active){img(active?'SlotActive':'Slot',x,y,w,w);if(n)fit(n,x+w*.16,y+w*.16,w*.68,w*.68);if(count)txt(count,x+w-12,y+w-12,16,ivory,'right',true)}
 frame('ИНВЕНТАРЬ','КУРЬЕР   /   ОЗ  38 из 42');
 box('Inset',115,115,342,500);section('ЭКИПИРОВКА',154,167);
 ;['Pistol','Knife','Vest'].forEach((n,i)=>{let y=193+i*131;slot(143,y,106,n);txt(['I  ·  Рука','II ·  Рука','Броня'][i],262,y+40,16,muted);txt(['Пистолет','Нож','Жилет'][i],262,y+72,18,ivory)});
 box('Steel',462,115,692,313,22,22);fit('Pack',489,131,44,40);section('РЮКЗАК',547,160);
 for(let i=0;i<12;i++)slot(493+i%6*106,180+Math.floor(i/6)*106,101,['Bandage','Ammo','Antidote','DoorKey','Coins'][i],['3','24','','','16'][i],!i);
 box('Terminal',462,433,692,182,45,30);section('ПЕРЕВЯЗОЧНЫЙ ПАКЕТ',519,493);
 txt('Количество   3',519,537);txt('Использование   2 ОД',519,568,17);
 back();txt('Перетащите вещь в свободный слот',340,656,16,muted);key('ИСПОЛЬЗОВАТЬ',878,621,268,58,'KeyBrass');save('inventory');

 for(const loot of [false,true]){
  frame(loot?'ОБЫСК':'ТОРГОВЛЯ',loot?'СКЛАД   /   ЯЩИК':'ПОСЕЛЕНИЕ   /   ОБМЕН');
  function side(x,title,items,selected,total){
   box('Inset',x,115,466,498);section(title,x+47,172);
   items.forEach(([n,t,q,p],j)=>{let y=194+j*83;if(selected.includes(j))row(x+120,y+18,302);
    slot(x+39,y,75,n,q,selected.includes(j));txt(t,x+134,y+43,17,ivory);if(!loot)txt(p,x+397,y+43,18,amber,'right')});
   box('Terminal',x+27,526,412,62,20,13);txt(total,x+52,564,17)
  }
  side(116,'КУРЬЕР',[['Ammo','Патроны',24,48],['Bandage','Бинты',3,45],['Antidote','Противоядие',1,32],['Coins','Монеты',16,16]],loot?[]:[0,3],loot?'Ваш рюкзак':'Отдаёте             64');
  side(690,loot?'СОДЕРЖИМОЕ':'ТОРГОВЕЦ',[['Medkit','Аптечка',1,64],['Optics','Бинокль',1,80],['Knife','Нож',1,33],['Vest','Жилет',1,95]],[0],loot?'Выбрано стопок       1':'Получаете           64');
  fit(loot?'Pack':'Coins',588,215,96,98);if(!loot)fit('Right',605,328,62,62);fit('Left',605,406,62,62);
  back('ОТМЕНА');txt('Предметы передаются целыми стопками',374,658,16,muted);key(loot?'ЗАБРАТЬ':'ОБМЕНЯТЬ',924,621,227,58,'KeyBrass');save(loot?'loot':'trade')
 }
 frame('СОЗДАНИЕ ПЕРСОНАЖА','СВОБОДНО ОЧКОВ   0');
 box('PortraitFrame',115,115,252,252);img('Courier',139,139,204,204);
 box('Inset',115,373,252,240);section('КУРЬЕР',154,425);txt('Выберите',154,477,18);txt('ключевые',154,509,18);txt('навыки.',154,541,18);
 box('Terminal',372,115,404,498,30,40);section('ХАРАКТЕРИСТИКИ',413,181);
 'Сила,Восприятие,Выносливость,Харизма,Интеллект,Ловкость,Удача'.split(',').forEach((s,i)=>{let y=231+i*52;txt(s,414,y,17);fit('Minus',597,y-26,36,36);txt([6,7,5,4,8,6,4][i],663,y,20,ivory,'right');fit('Plus',687,y-26,36,36)});
 box('Terminal',780,115,377,498,30,40);section('НАВЫКИ      3 / 3',829,181);
 'Лёгкое оружие,Метание,Рукопашная,Медицина,Взлом,Ремонт,Скрытность,Красноречие'.split(',').forEach((s,i)=>{let y=227+i*47;let on=[0,3,7].includes(i);fit(on?'Checked':'Unchecked',821,y-24,33,33);txt(s,871,y,17,on?green:ivory)});
 back('ОТМЕНА');key('ЗАВЕРШИТЬ СОЗДАНИЕ',849,621,302,58,'KeyBrass');save('creation');
 for(let combat of [false,true]){
  frame('ЖУРНАЛ','ДЕНЬ 04     17:26     КАРМА +12');
  box('Inset',115,115,317,497);fit(combat?'Radio':'Notebook',188,149,175,155);
  key('ЗАДАНИЯ',146,337,255,66,combat?'Key':'KeyBrass');key('БОЕВОЙ ЖУРНАЛ',146,411,255,66,combat?'KeyBrass':'Key');
  key('СОХРАНЕНИЯ',146,512,255,60);box('Terminal',438,115,718,497,49,43);
  if(combat){
   section('ПОСЛЕДНИЙ БОЙ',508,192);
   ['РАУНД  01','Курьер     Выстрел      Часовой       12','Часовой    Удар         Курьер         4','РАУНД  02','Курьер     Выстрел      Часовой       20 !','Часовой    Выстрел      Курьер         5'].forEach((t,i)=>txt(t,508,255+i*45,19,i%3?green:ivory));
   txt('!   Критическое попадание',508,534,16,amber);
  }else{
   section('АКТИВНЫЕ ЗАДАНИЯ',507,193);row(498,225,590);txt('Сыворотка',515,251,20,ivory,'left',true);
   txt('Заберите сыворотку на складе и вернитесь',508,312);txt('к фельдшеру в поселение.',508,344);
   section('ЗАВЕРШЁННЫЕ',507,457);txt('Контрольный пункт',508,516,19,muted)
  }
  back();save(combat?'combat':'journal')
 }
 function background(){
  scene(720);g.drawImage(images.Depot,0,0,1280,720);
  let shade=g.createLinearGradient(0,0,850,0);shade.addColorStop(0,'#080906dd');shade.addColorStop(1,'#08090600');g.fillStyle=shade;g.fillRect(0,0,1280,720)
 }
 background();fit('Wordmark',85,68,413,183);
 box('Steel',84,281,415,358,27,27);['ПРОДОЛЖИТЬ','НОВАЯ ИГРА','ЗАГРУЗИТЬ','ВЫХОД'].forEach((t,i)=>key(t,110,310+i*76,363,69,i?'Key':'KeyBrass'));
 save('menu');
 frame('СОХРАНЕНИЯ','КУРЬЕР   /   ПОЛЕВОЙ ТЕРМИНАЛ');
 box('Inset',115,115,409,496);fit('Cartridge',162,207,308,232);txt('QUICK',320,533,22,ivory,'center',true);
 box('Terminal',531,115,625,496,40,43);section('ЯЧЕЙКА СОХРАНЕНИЯ',597,198);
 txt('Quick',597,272,32,ivory,'left',true);txt('Ячейка занята.',597,334);txt('При записи предыдущее сохранение',597,404,19);txt('в этой ячейке будет заменено.',597,437,19);
 key('ЗАГРУЗИТЬ',586,492,244);key('СОХРАНИТЬ',844,492,246,58,'KeyBrass');back();save('saves');
 scene(416);box('Window',220,13,840,390,60,37,.18,.16);img('Amber',299,71,26,26);txt('ПЕРЕЗАПИСАТЬ СОХРАНЕНИЕ?',347,93,22,ivory,'left',true);
 box('Terminal',291,120,697,134,40,24);txt('Текущая запись Quick будет потеряна.',640,195,20,green,'center');
 key('ОТМЕНА',308,278,302,63);key('ПЕРЕЗАПИСАТЬ',671,278,302,63,'KeyRed');save('confirm');
 frame('ПРИЦЕЛЬНЫЙ ВЫСТРЕЛ','ПИСТОЛЕТ    /    06 из 12');
 box('Terminal',115,115,685,500,40,34);
 fit('GuardScan',315,156,279,419);
 const zones=[
  ['Голова',448,170,165,207],['Правая рука',382,288,165,310],['Пах',456,360,165,397],['Правая нога',413,467,165,508],
  ['Глаза',458,193,610,228],['Торс',455,262,610,292],['Левая рука',537,314,610,375],['Левая нога',499,464,610,500]
 ];
 zones.forEach(([name,x,y,l,k],i)=>{
  let color=i===5?amber:green;let end=l<400?308:596;
  g.strokeStyle=color;g.lineWidth=1;g.beginPath();g.moveTo(x,y);g.lineTo(end+(l<400?26:-26),k-5);g.lineTo(end,k-5);g.stroke();
  g.fillStyle=color;g.fillRect(x-2,y-2,5,5);txt(name,l,k,17,color)
 });fit('Reticle',418,225,74,74);
 box('Inset',805,115,350,500);fit('Left',842,157,42,42);fit('Right',1075,157,42,42);txt('ЧАСОВОЙ',979,184,19,ivory,'center',true);
 fit('Pistol',905,213,147,107);section('ТОРС',850,373);
 ;[['Шанс','78%'],['Стоимость','5 ОД'],['Урон','~12']].forEach(([t,v],i)=>{txt(t,850,421+i*40,18,ivory);txt(v,1110,421+i*40,20,green,'right')});
 key('ВЫСТРЕЛ',843,527,271,59,'KeyRed');back('ОТМЕНА');key('БЕЗ ОРУЖИЯ',493,621,211);key('ОБЫЧНЫЙ',707,621,210);key('ПРИЦЕЛЬНЫЙ',920,621,229,58,'KeyBrass');save('targeting');
})()
