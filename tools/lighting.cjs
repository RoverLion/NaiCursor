// Render the desktop shader in preview GIFs. Compile tools/demo.cpp to
// build/demo (build/demo.exe on Windows) before running the preview tools.
const sharp=require('sharp'), fs=require('node:fs'), {execFileSync}=require('node:child_process');
const names=Array.from(fs.readFileSync('src/pose_names.h','utf8').matchAll(/"([^"]+\.png)"/g),m=>m[1]);
if(names[0]!=='idle.png')throw Error('Missing pose manifest');
async function loadFrames(side){
    const frames=[];
    for(const name of names){
        const rgba=await sharp('dist/Characters/Nailoong/'+name)
            .resize(side,side,{fit:'contain',background:'#00000000'}).ensureAlpha().raw().toBuffer();
        frames.push(rgba);
    }
    // Sharp works in straight RGBA. Match the premultiplied BGRA surface
    // for lighting and round-trip only changed channels to avoid edge noise.
    const input=Buffer.concat(frames);
    for(let i=0;i<input.length;i+=4){
        const a=input[i+3]/255, r=input[i];
        input[i]=Math.round(input[i+2]*a);
        input[i+1]=Math.round(input[i+1]*a);
        input[i+2]=Math.round(r*a);
    }
    const exe=process.platform==='win32'?'build/demo.exe':'build/demo';
    const out=execFileSync(exe,['--light',String(side)],{input,maxBuffer:input.length+1024});
    if(out.length!==input.length||!input.subarray(0,frames[0].length).equals(out.subarray(0,frames[0].length)))
        throw Error('Unexpected frame count or changed standing pose');
    let i=0;
    for(const frame of frames)for(let j=0;j<frame.length;j+=4,i+=4){
        if(out[i+3]!==input[i+3])throw Error('Changed transparency');
        const a=out[i+3];
        for(let k=0;k<3;k++){
            if(out[i+k]>a)throw Error('Invalid premultiplied pixel');
            if(out[i+k]!==input[i+k])frame[j+2-k]=Math.round(out[i+k]*255/a);
        }
    }
    return frames;
}
module.exports={names,loadFrames};

// Sample opaque gold only. Dark hands, iris and pale belly have different
// coverage as the character faces the viewer or rolls onto its side.
function level(image){
    const gold=[];
    for(let j=0;j<image.length;j+=4){
        const r=image[j],g=image[j+1],b=image[j+2];
        if(image[j+3]<245||r<150||r<=g||r-b<.44*r||(g-b)<.46*(r-b))continue;
        gold.push([.213*r+.715*g+.072*b,100*(r-b)/r]);
    }
    gold.sort((a,b)=>a[0]-b[0]);
    if(gold.length<25)throw Error('Insufficient sample');
    const avg=(k,f,t)=>{let a=gold.slice(Math.floor(gold.length*f),Math.ceil(gold.length*t));return a.reduce((s,p)=>s+p[k],0)/a.length};
    return [avg(0,.36,.64),avg(0,.85,.99),avg(1,.36,.64)];
}

// The corner reveal starts with just the fingertips. Its cropped poses have
// no representative belly or sunlit gold, so check the shared grip instead.
function checkGrip(peeks,side){
    if(peeks.length!==7)throw Error('Incomplete corner sequence');
    for(const [i,pose] of peeks.entries()){
        for(let y=Math.ceil(84*side/144);y<Math.floor(102*side/144);y++){
            if(pose[4*(y*side+Math.floor(136*side/144))+3]<128)
                throw Error('Missing corner grip in peek'+(i+1)+' at '+side+'px');
            // From first elbow contact onward, the native grip is identical.
            // Check before downsampling can mix in the moving arm.
            if(side===144&&i>=2){
                const start=4*(y*side+133), end=4*(y*side+142);
                if(!pose.subarray(start,end).equals(peeks[1].subarray(start,end)))
                    throw Error('Corner grip moved in peek'+(i+1)+' at row '+y);
            }
        }
    }
}

async function check(){
    const partial=name=>/^peek[1-7]\.png$/.test(name);
    const fullNames=names.filter(name=>!partial(name));
    for(const side of [36,52,72,96,144]){
        const frames=await loadFrames(side);
        checkGrip(frames.filter((_,i)=>partial(names[i])),side);
        const [idle,...animated]=frames.filter((_,i)=>!partial(names[i])).map(level);
        // Leave room for natural changes of self-shadow and silhouette.
        const tolerance=[12,11,6];
        const error=[0,0,0];
        for(const [j,pose] of animated.entries())for(let k=0;k<3;k++){
            const diff=Math.abs(pose[k]-idle[k]);
            if(diff>tolerance[k])throw Error('Lighting mismatch in '+fullNames[j+1]+' at '+side+'px');
            error[k]+=diff/animated.length;
        }
        if(error[0]>4||error[1]>4||error[2]>2.5)throw Error('Lighting drift at '+side+'px');
        console.log(side+'px mean absolute midtone / highlight / saturation error',error.map(v=>v.toFixed(2)));
    }
}
if(require.main===module)check().catch(e=>{console.error(e);process.exitCode=1;});
