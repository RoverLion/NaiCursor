const sharp=require('sharp'),fs=require('node:fs');
const w=560,h=212;
const names=['idle','walk1','walk2','walk3','walk4','tap','grab','call','sit','sleep','dizzy','jump'];
const labels=['跟随','点击','拖拽','滚轮','调节音量','摇晃鼠标','坐下','睡觉','醒来','切换角色'];
const trace=fs.readFileSync('build/trace.txt','utf8').trim().split(/\r?\n/).map(row=>row.trim().split(' ').map(Number));
const svg=(width,height,s)=>Buffer.from('<svg xmlns="http://www.w3.org/2000/svg" width="'+width+'" height="'+height+'">'+s+'</svg>');
const background=svg(w,h,'<defs><radialGradient id="bg" cx=".5" cy=".51" r=".65"><stop stop-color="#354458"/><stop offset="1" stop-color="#202836"/></radialGradient><pattern id="p" width="18" height="18" patternUnits="userSpaceOnUse"><circle cx="9" cy="9" r=".8" fill="#566070" opacity=".55"/></pattern></defs><rect width="100%" height="100%" fill="url(#bg)"/><rect width="100%" height="100%" fill="url(#p)"/>');
const cursor=svg(25,30,'<path d="M2 2L20 17 12 17 16 26 12 28 8 19 2 25Z" fill="white" stroke="#141B25" stroke-width="1.6" stroke-linejoin="round"/>');
async function demo(){
 const pictures=[],cache=new Map();
 const bg=await sharp(background).png().toBuffer();
 const titles=[];
 for(const label of labels)titles.push(await sharp({text:{text:'<span foreground="#EAF1FA">'+label+'</span>',font:'Microsoft YaHei Bold 15',fontfile:'C:/Windows/Fonts/msyhbd.ttc',rgba:true}}).png().toBuffer({resolveWithObject:true}));
 for(const [i,[mx,my,x,y,p,flip,rotation,alpha,title,who,pulse]] of trace.entries()){
   const key=[p,flip,rotation,alpha,who].join('-');
   if(!cache.has(key)){
      let src=sharp('dist/Characters/'+(who?'Penguin':'Nailoong')+'/'+names[p]+'.png').resize(88,88);
      if(flip)src=src.flop();
      if(rotation)src=src.rotate(rotation,{background:'#00000000'});
      let {data,info}=await src.ensureAlpha().raw().toBuffer({resolveWithObject:true});
      if(alpha<255)for(let j=3;j<data.length;j+=4)data[j]=Math.round(data[j]*alpha/255);
      cache.set(key,{input:data,raw:{width:info.width,height:info.height,channels:4}});
   }
   let pet=cache.get(key),text=titles[title];
   const layers=[{...pet,left:x-(pet.raw.width>>1),top:y-(pet.raw.height>>1)}];
   if(pulse>=0)layers.push({left:mx-32,top:my-32,input:svg(64,64,'<circle cx="32" cy="32" r="'+(5+pulse*2.5)+'" stroke="#FFDB7F" stroke-width="2" opacity="'+(1-pulse/10)+'" fill="none"/>')});
   layers.push({input:cursor,left:mx-2,top:my-2},{input:text.data,top:171,left:(w-text.info.width)>>1});
   const pic=await sharp(bg).composite(layers).ensureAlpha().raw().toBuffer();
   pictures.push(pic);
 }
 const spec={raw:{width:w,height:h*pictures.length,pageHeight:h,channels:4}};
 await sharp(Buffer.concat(pictures),spec).gif({loop:0,delay:Array(pictures.length).fill(40),colours:192,dither:0.35,effort:6}).toFile('Preview.gif');
 let meta=await sharp('Preview.gif',{animated:true}).metadata();
 console.log(meta.pages,meta.delay.reduce((a,b)=>a+b,0));
 let list=[10,38,65,81,91,144,178,207];
 await sharp({create:{width:w*2,height:h*4,channels:4,background:'#212633'}}).composite(list.map((i,j)=>({input:pictures[i],raw:{width:w,height:h,channels:4},top:(j>>1)*h,left:(j%2)*w}))).png().toFile('build/review.png');
}
demo().catch(err=>{console.error(err);process.exitCode=1;});
