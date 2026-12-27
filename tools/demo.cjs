const sharp=require('sharp'), fs=require('node:fs');
const w=560,h=232,side=88,frameMs=20;
const rgba={width:w,height:h,channels:4};
const sprite={width:side,height:side,channels:4};
const names=['idle','walk1','walk2','walk3','walk4','tap','grab','call','sit','sleep',
             'dizzy','jump','crouch','launch','slide','land',
             'push1','push2','push3','push4',...Array.from({length:8},(_,i)=>'laugh'+(i+1)),
             'look1','look2','look3','look4'];
const labels=['跟随鼠标','连续点击','拖动 · 蹬地向前推','向上滚动 · 跃起','连续上滚 · 空中停留',
              '向下滚动 · 坐滑','连续下滚 · 持续滑行','右键跳跃','调节音量','坐下休息',
              '进入梦乡','唤醒','切换角色','站着发呆 · 惊鸿一瞥','待机彩蛋 · 捧腹大笑'];
const trace=fs.readFileSync('build/trace.txt','utf8').trim().split(/\r?\n/).map(row=>row.trim().split(/\s+/).map(Number));
const svg=(width,height,s)=>Buffer.from('<svg xmlns="http://www.w3.org/2000/svg" width="'+width+'" height="'+height+'">'+s+'</svg>');
const background=svg(w,h,'<defs><radialGradient id="bg" cx=".5" cy=".48" r=".65"><stop stop-color="#354458"/><stop offset="1" stop-color="#202836"/></radialGradient><pattern id="p" width="18" height="18" patternUnits="userSpaceOnUse"><circle cx="9" cy="9" r=".8" fill="#566070" opacity=".55"/></pattern></defs><rect width="100%" height="100%" fill="url(#bg)"/><rect width="100%" height="100%" fill="url(#p)"/>');
const cursor=svg(25,30,'<path d="M2 2L20 17 12 17 16 26 12 28 8 19 2 25Z" fill="white" stroke="#141B25" stroke-width="1.6" stroke-linejoin="round"/>');

// Sharp supplies straight RGBA. Interpolate in premultiplied space, then divide
// by the mixed alpha so Sharp can apply the same flip, rotation and opacity.
function blend(from,to,mix){
    const out=Buffer.alloc(to.length);
    for(let j=0;j<out.length;j+=4){
        const a=from[j+3]*(255-mix),b=to[j+3]*mix,total=a+b;
        if(!total)continue;
        out[j+3]=Math.round(total/255);
        for(let c=j;c<j+3;++c)out[c]=Math.round((from[c]*a+to[c]*b)/total);
    }
    return out;
}
async function loadFrames(folder){
    const root='dist/Characters/'+folder+'/';
    const frames=[];
    for(const name of names){
        const path=root+name+'.png';
        frames.push(fs.existsSync(path)
            ?await sharp(path).resize(side,side,{fit:'contain',background:'#00000000'}).ensureAlpha().raw().toBuffer()
            :frames[0]);
    }
    return frames;
}
function scrollCue(dir,repeated,pulse){
    const path='M5 14L12 7L19 14'+(repeated?' M5 22L12 15L19 22':'');
    const delta=Math.min(pulse/9,1);
    const opacity=.45+.55*(1-delta);
    const transform=(dir>0?'translate(0 0)':'translate(0 32) scale(1 -1)')+' translate(0 '+(3-6*delta)+')';
    return svg(24,32,'<g transform="'+transform+'" fill="none" stroke-linecap="round" stroke-linejoin="round" opacity="'+opacity+'"><path d="'+path+'" stroke="#162135" stroke-width="4.6"/><path d="'+path+'" stroke="white" stroke-width="2.4"/></g>');
}
async function demo(){
    const sets=await Promise.all(['Nailoong','Penguin'].map(loadFrames));
    const cache=new Map(),titles=[];
    const bg=await sharp(background).ensureAlpha().raw().toBuffer();
    const bytes=w*h*4,pictures=Buffer.allocUnsafe(bytes*trace.length);
    for(const label of labels){
        const text={text:'<span foreground="#EAF1FA">'+label+'</span>',font:'Microsoft YaHei Bold 15',fontfile:'C:/Windows/Fonts/msyhbd.ttc',rgba:true};
        titles.push(await sharp({text}).png().toBuffer({resolveWithObject:true}));
    }
    for(const [i,row] of trace.entries()){
        const [mx,my,x,y,p,flip,angle,alpha,title,who,pulse,dir,repeated,prev,mix]=row;
        const key=[who,p,flip,angle,alpha,mix===255?p:prev,mix].join('-');
        if(!cache.has(key)){
            const poses=sets[who];
            const pixels=mix===255?poses[p]:blend(poses[prev],poses[p],mix);
            let src=sharp(pixels,{raw:sprite});
            if(flip)src=src.flop();
            if(angle)src=src.rotate(angle,{background:'#00000000'});
            const {data,info}=await src.raw().toBuffer({resolveWithObject:true});
            if(alpha<255)for(let j=3;j<data.length;j+=4)data[j]=Math.round(data[j]*alpha/255);
            cache.set(key,{input:data,raw:{width:info.width,height:info.height,channels:4}});
        }
        const pet=cache.get(key),text=titles[title];
        const layers=[{...pet,left:x-(pet.raw.width>>1),top:y-(pet.raw.height>>1)}];
        if(dir){
            // Put the cue on the unoccupied side of the pointer.
            layers.push({input:scrollCue(dir,repeated,pulse),left:mx+(x<mx?25:-30),top:my-6});
        }else if(pulse>=0&&pulse<11){
            const progress=pulse/11;
            const ring=svg(64,64,'<circle cx="32" cy="32" r="'+(5+23*progress)+'" stroke="#FFDB7F" stroke-width="2" opacity="'+(1-progress)+'" fill="none"/>');
            layers.push({left:mx-32,top:my-32,input:ring});
        }
        layers.push({input:cursor,left:mx-2,top:my-2},
                    {input:text.data,top:196,left:(w-text.info.width)>>1});
        const pic=await sharp(bg,{raw:rgba}).composite(layers).raw().toBuffer();
        pic.copy(pictures,bytes*i);
    }
    const spec={raw:{...rgba,height:h*trace.length,pageHeight:h}};
    await sharp(pictures,spec).gif({loop:0,delay:Array(trace.length).fill(frameMs),colours:192,dither:0.35,effort:6}).toFile('Preview.gif');
    const meta=await sharp('Preview.gif',{animated:true}).metadata();
    const duration=meta.delay.reduce((a,b)=>a+b,0);
    if(duration!==trace.length*frameMs)throw new Error('Unexpected GIF duration: '+duration);
    console.log(meta.pages,duration);
    const scenes=[[2,18],[2,32],[3,11],[5,12],[9,18],[13,41],[14,19],[14,28]];
    const panels=scenes.map(([tag,offset],j)=>{
        const i=trace.findIndex(row=>row[8]===tag)+offset;
        return {input:pictures.subarray(i*bytes,(i+1)*bytes),raw:rgba,top:(j>>1)*h,left:(j%2)*w};
    });
    await sharp({create:{width:w*2,height:h*4,channels:4,background:'#212633'}}).composite(panels).png().toFile('build/review.png');
}
demo().catch(err=>{console.error(err);process.exitCode=1;});
