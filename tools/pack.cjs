/* Pack the transparent base and wheel sheets into small, aligned PNG frames. */
const fs = require('node:fs');
const sharp = require('sharp');
const frames = ['walk1','walk2','walk3','walk4','idle','tap','grab','call','sit','sleep','dizzy','jump'];
const roles=['Nailoong'];
const scroll=['crouch','launch','slide','land'];
// The gaze is a two-joint animation on the hands-on-belly pose. UV coordinates
// are local to its two green irises. Keep every other texel, including alpha.
async function gaze(dir){
  const {data,info}=await sharp(dir+'hold4.png').ensureAlpha().raw().toBuffer({resolveWithObject:true});
  const {width,height}=info;
  if(width!==144||height!==144)throw Error('Expected 144px idle sprite');
  fs.copyFileSync(dir+'hold4.png',dir+'look1.png');
  for(const [index,t] of [[2,.30],[3,.72],[4,1]]){
    const pixels=Buffer.from(data);
    for(const [cx,cy,rx,ry,px,py,pr,travel] of [
        [74.5,16.6,4.1,3.9,74.86,16.6,2.16,2.75],
        [89.4,16.3,2.10,3.30,90.25,16.5,1.8,1.52]]){
      for(let y=13;y<=20;y++)for(let x=Math.floor(cx-rx);x<=cx+rx;x++){
        if(((x-cx)/rx)**2+((y-cy)/ry)**2>1)continue;
        const pos=4*(y*width+x);
        const old=Math.hypot(x-px,y-py);
        const distance=Math.hypot(x-px+t*travel,y-py+t*.17);
        if(Math.min(old,distance)>pr+.74)continue;
        const coverage=Math.min(1,Math.max(0,pr+.52-distance));
        // Sample the original iris gradient and pupil from the same frame.
        const iris=4*(Math.min(19,Math.max(14,y))*width+72);
        const pupil=4*(16*width+75);
        for(let c=0;c<3;c++){
          const col=old>pr+.68?data[pos+c]:data[iris+c];
          pixels[pos+c]=Math.round(col*(1-coverage)+data[pupil+c]*coverage);
        }
      }
    }
    await sharp(pixels,{raw:{width,height,channels:4}}).png({compressionLevel:9}).toFile(dir+'look'+index+'.png');
  }
}
async function pack(id){
  const moves=id==='Moves', idle=id==='Idle', rows=roles.includes(id)||idle||id==='Acting'?3:2;
  const {data,info:{width:w,height:h}}=await sharp('art/'+id+'.png').ensureAlpha().raw().toBuffer({resolveWithObject:true});
  const icons=[];
  for(let i=0;i<rows*4;++i){
    if(i<4 && idle)continue;
    const role='Nailoong';
    const push=moves&&i<4,wheel=moves&&i>=4;
    let name=wheel?scroll[i%4]:idle?'laugh'+(i-3):push?'push'+(i%4+1):frames[i];
    if(id==='Rest')name=(i<4?'sit':'lie')+(i%4+1);
    if(id==='Arms')name=(i<4?'cheer':'hold')+(i%4+1);
    if(id==='Acting')name=i<4?'hear'+(i+1):'comic'+(i-3);
    const dir='dist/Characters/'+role+'/';
    fs.mkdirSync(dir,{recursive:true});
    const cut=j=>Math.round(w*j/4)-(id==='Acting'&&i>=8?(j===2?40:j===3?16:0):0);
    const x0=cut(i%4), x1=cut(i%4+1);
    const margin=id==='Rest'?16:0;
    const y0=i<4?0:Math.round(h*Math.floor(i/4)/rows)+margin;
    const y1=Math.min(h,Math.round(h*(Math.floor(i/4)+1)/rows)+margin);
    let l=x1,t=y1,r=0,b=0;
    for(let y=y0;y<y1;++y)for(let x=x0;x<x1;++x) if(data[(y*w+x)*4+3]>=95){
      l=Math.min(l,x); r=Math.max(r,x); t=Math.min(t,y); b=Math.max(b,y);
    }
    console.log(role,name,r-l,b-t,'margins',l-x0,x1-r,t-y0,y1-b);
    l=Math.max(x0,l-2); t=Math.max(y0,t-2); r=Math.min(x1,r+3); b=Math.min(y1,b+3);
    const scale=push?0.93:idle||wheel||id==='Acting'?0.95:id==='Rest'||id==='Arms'?0.91:(i>=8&&i!==9 ? 0.96:0.90);
    const px=144, fit=(px-6)/Math.max(r-l,b-t,h/rows * scale);
    const width=Math.round((r-l)*fit), height=Math.round((b-t)*fit);
    const left=push?px-width-3:Math.floor((px-width)/2), top=px-3-height;
    const sprite=await sharp(data,{raw:{width:w,height:h,channels:4}})
      .extract({left:l,top:t,width:r-l,height:b-t}).resize(width,height,{fit:'fill'})
      .extend({left,top,bottom:px-height-top,right:px-width-left,background:'#00000000'})
      .png({palette:true,quality:97,dither:0.35,compressionLevel:9}).toBuffer();
    fs.writeFileSync(dir+name+'.png',sprite);
    if(name==='hear4')await sharp(dir+'hear3.png').flop().png({palette:true}).toFile(dir+name+'.png');
    if(i===4 && id==='Nailoong'){
      for(const sz of [16,24,32,48,64,128]){
        const face=await sharp(sprite).extract({left:32,top:1,width:80,height:80}).resize(sz,sz)
          .composite([{input:Buffer.from('<svg width="'+sz+'" height="'+sz+'"><circle cx="50%" cy="50%" r="49.8%" fill="white"/></svg>'),blend:'dest-in'}])
          .png().toBuffer();
        icons.push([sz,face]);
      }
    }
  }
  if(icons.length){
    const header=Buffer.alloc(6+icons.length*16);header[2]=1; header[4]=icons.length;
    let end=header.length;
    icons.forEach(([sz,buf],i)=>{const p=6+i*16;header[p]=header[p+1]=sz;header[p+4]=1;header[p+6]=32;header.writeUInt32LE(buf.length,p+8);header.writeUInt32LE(end,p+12);end+=buf.length;});
    fs.writeFileSync('src/pet.ico',Buffer.concat([header,...icons.map(([s,b])=>b)]));
  }
}
(async()=>{
  for (const id of [...roles,'Idle','Moves','Rest','Acting','Arms']) await pack(id);
  const dir='dist/Characters/Nailoong/';
  if(process.argv[2])await sharp(process.argv[2]).trim({threshold:12}).resize(138,138,{fit:'contain',background:'#00000000'}).extend({top:3,bottom:3,left:3,right:3,background:'#00000000'}).png({compressionLevel:9}).toFile(dir+'right.png');
  await gaze(dir);
})().catch(e=>{console.error(e);process.exit(1)});
