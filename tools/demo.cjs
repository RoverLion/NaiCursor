const sharp=require('sharp'), fs=require('node:fs');
const w=560,h=232,side=88,frameMs=20;
const rgba={width:w,height:h,channels:4};
const sprite={width:side,height:side,channels:4};
const manifest=fs.readFileSync('src/pose_names.h','utf8');
const names=Array.from(manifest.matchAll(/"([^"]+\.png)"/g),match=>match[1]);
if(names[0]!=='idle.png')throw new Error('Missing pose manifest');
const labels=['跟随鼠标','连续出拳','拖动 · 蹬地向前推','上滚 · 跃起','连续上滚 · 腾空',
              '下滚 · 坐滑','连续下滚 · 滑行','右键 · 起手式','连续调节音量','快速摇晃 · 竖中指',
              '坐下休息','进入梦乡','起身','惊鸿一瞥','捧腹大笑','听到了，听到了',
              '按住左键 · 蹬地前推','停住 · 双手扶稳','反向拖动 · 转身接力','继续推行','松开 · 收手站稳'];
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
// Sharp crops each rotated sprite to a different size. Align both snapshots
// around their center before crossfading, just like the fixed desktop DIB.
const turnSize=Math.ceil(Math.SQRT2*side)+3;
function padTurn({input,raw:{width,height}}){
    if(width===turnSize&&height===turnSize)return input;
    const out=Buffer.alloc(turnSize*turnSize*4);
    const x=(turnSize>>1)-(width>>1),y=(turnSize>>1)-(height>>1);
    for(let row=0;row<height;row++)
        input.copy(out,((row+y)*turnSize+x)*4,row*width*4,(row+1)*width*4);
    return out;
}
async function loadFrames(){
    const root='dist/Characters/Nailoong/';
    const frames=[];
    for(const name of names){
        frames.push(await sharp(root+name).resize(side,side,{fit:'contain',background:'#00000000'}).ensureAlpha().raw().toBuffer());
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
// A still frame held for 600ms only needs one buffer and a longer GIF delay.
// Keep the original-to-compacted index map for the review sheet.
function clip(index,file,samples){
    const rows=trace.filter(row=>row[9]===index);
    const frames=[],delays=[],indices=[];
    let last;
    for(const row of rows){
        if(row[14]===255)row[13]=row[4];
        row[10]=Math.min(11,row[10]);
        const key=row.join(',');
        if(key!==last){frames.push(row);delays.push(0);last=key;}
        indices.push(frames.length-1);
        delays[frames.length-1]+=frameMs;
    }
    // Pick actual rendered poses for the contact sheet. Prefer a settled frame
    // over a mid-blend if the animation timing changes between versions.
    return {file,frames,delays,samples:samples.map(([tag,offset,pose])=>{
        const start=rows.findIndex(row=>row[8]===tag);
        if(start<0||rows[start+offset]?.[8]!==tag)throw new Error('Invalid review frame for '+labels[tag]);
        let best=-1,score=Infinity;
        for(let i=start;rows[i]?.[8]===tag;++i){
            const row=rows[i];
            if(pose&&!pose.test(names[row[4]]))continue;
            const cost=Math.abs(i-start-offset)+(510-row[14]-row[15])/32;
            if(cost<score){best=i;score=cost;}
        }
        if(best<0)throw new Error('Missing review pose '+pose+' for '+labels[tag]);
        return indices[best];
    })};
}
const bytes=w*h*4;
async function render({file,frames,delays,samples},pictures,poses,bg,titles,panels){
    const cache=new Map();
    let last,interrupted,turnSource;
    for(const [i,row] of frames.entries()){
        const [mx,my,x,y,p,flip,angle,alpha,title,,pulse,dir,repeated,prev,mix,turn=255]=row;
        if(!last||p!==last.p||prev!==last.prev||mix<last.mix){
            interrupted=last&&last.mix!==255&&prev===last.p?last.pixels:null;
        }
        const pixels=mix===255?poses[p]:blend(interrupted||poses[prev],poses[p],mix);
        const key=[p,flip,angle].join('-');
        let shown=mix===255?cache.get(key):null;
        if(!shown){
            let src=sharp(pixels,{raw:sprite});
            if(flip)src=src.flop();
            if(angle)src=src.rotate(angle,{background:'#00000000'});
            const {data,info}=await src.raw().toBuffer({resolveWithObject:true});
            shown={input:data,raw:{width:info.width,height:info.height,channels:4}};
            if(mix===255)cache.set(key,shown);
        }
        if(turn===255)turnSource=null;
        else if(last&&last.flip!==flip)turnSource=padTurn(last.shown);
        if(turnSource){
            shown={input:blend(turnSource,padTurn(shown),turn),
                   raw:{width:turnSize,height:turnSize,channels:4}};
        }
        last={p,prev,mix,pixels,flip,shown};
        const pet={...shown},text=titles[title];
        if(alpha<255){
            pet.input=Buffer.from(shown.input);
            for(let j=3;j<pet.input.length;j+=4)pet.input[j]=Math.round(pet.input[j]*alpha/255);
        }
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
    const spec={raw:{...rgba,height:h*frames.length,pageHeight:h}};
    await sharp(pictures.subarray(0,bytes*frames.length),spec)
        .gif({loop:0,delay:delays,colours:192,dither:0.35,effort:6}).toFile(file);
    const meta=await sharp(file,{animated:true}).metadata();
    const duration=meta.delay.reduce((a,b)=>a+b,0);
    if(duration!==delays.reduce((a,b)=>a+b,0))throw new Error('Unexpected GIF duration: '+duration);
    console.log(file,meta.pages,duration);
    for(const i of samples){
        const j=panels.length;
        const input=Buffer.from(pictures.subarray(i*bytes,(i+1)*bytes));
        panels.push({input,raw:rgba,top:Math.floor(j/3)*h,left:(j%3)*w});
    }
}
async function demo(){
    const poses=await loadFrames(),titles=[],panels=[];
    const bg=await sharp(background).ensureAlpha().raw().toBuffer();
    const font=process.platform==='win32'
        ?{font:'Microsoft YaHei Bold 15',fontfile:'C:/Windows/Fonts/msyhbd.ttc'}
        :{font:process.platform==='darwin'?'PingFang SC SemiBold 15':'Noto Sans CJK SC Bold 15'};
    for(const label of labels){
        const text={text:'<span foreground="#EAF1FA">'+label+'</span>',...font,rgba:true};
        titles.push(await sharp({text}).png().toBuffer({resolveWithObject:true}));
    }
    const clips=[
        clip(0,'Preview.gif',[
            [0,15],[1,6],[2,20],[3,11],[4,27],[5,12],
            [6,27],[7,18],[8,20],
            [9,26],[9,54,/^finger7\./],[9,90,/^finger[2-6]\./],
            [9,106,/^return[12]\./],[9,118,/^return[34]\./],[9,134,/^idle\./]
        ]),
        clip(1,'Idle.gif',[
            [10,21],[11,50],[12,12],[13,41,/^look4\./],
            [14,96,/^comic3\./],[14,133,/^roar4\./],[14,210,/^roll4\./],
            [14,247,/^situp[12]\./],[14,267,/^situp[34]\./],[14,298,/^sit\./],
            [15,29,/^bob4\./],[15,75,/^bob6\./]
        ]),
        clip(2,'Push.gif',[[16,29],[18,44],[20,22]])
    ];
    const pictures=Buffer.allocUnsafe(bytes*Math.max(...clips.map(c=>c.frames.length)));
    for(const c of clips)await render(c,pictures,poses,bg,titles,panels);
    await sharp({create:{width:w*3,height:h*Math.ceil(panels.length/3),channels:4,background:'#212633'}})
        .composite(panels).png().toFile('build/review.png');
}
demo().catch(err=>{console.error(err);process.exitCode=1;});
