/* Pack the transparent base and wheel sheets into small, aligned PNG frames. */
const fs = require('node:fs');
const sharp = require('sharp');
const frames = ['walk1','walk2','walk3','walk4','idle','tap','grab','call','sit','sleep','dizzy','jump'];
const roles=['Nailoong','Penguin'];
const scroll=['crouch','launch','slide','land'];
// The gaze is a two-joint animation on the original idle sprite. UV coordinates
// are local to its two green irises. Keep every other texel, including alpha.
async function gaze(dir){
  const {data,info}=await sharp(dir+'idle.png').ensureAlpha().raw().toBuffer({resolveWithObject:true});
  const {width,height}=info;
  if(width!==144||height!==144)throw Error('Expected 144px idle sprite');
  fs.copyFileSync(dir+'idle.png',dir+'look1.png');
  for(const [index,t] of [[2,.30],[3,.72],[4,1]]){
    const pixels=Buffer.from(data);
    for(const [cx,cy,rx,ry,px,py,pr,travel] of [
        [74,13.6,4.46,4.05,74.58,13.75,2.29,2.63],
        [90.2,13.5,2.27,3.50,90.91,13.92,1.99,1.64]]){
      for(let y=9;y<18;y++)for(let x=Math.floor(cx-rx);x<=cx+rx;x++){
        if(((x-cx)/rx)**2+((y-cy)/ry)**2>1)continue;
        const pos=4*(y*width+x);
        const old=Math.hypot(x-px,y-py);
        const distance=Math.hypot(x-px+t*travel,y-py+t*.17);
        if(Math.min(old,distance)>pr+.74)continue;
        const coverage=Math.min(1,Math.max(0,pr+.52-distance));
        // Sample the original iris gradient and pupil from the same frame.
        const iris=4*(Math.min(16,Math.max(11,y))*width+71);
        const pupil=4*(13*width+75);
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
  const moves=id==='Moves', idle=id==='Idle', rows=roles.includes(id)||idle?3:2;
  const {data,info:{width:w,height:h}}=await sharp('art/'+id+'.png').ensureAlpha().raw().toBuffer({resolveWithObject:true});
  const icons=[];
  for(let i=0;i<rows*4;++i){
    // Only use the penguin row from the two mixed sheets. Use the original
    // Nailoong model throughout, including the body of the eye-only poses.
    if(i<4 && (idle||id==='Push'||id==='Wheel'))continue;
    const role=idle||moves?'Nailoong':rows===2?'Penguin':id;
    const push=id==='Push'||(moves&&i<4),wheel=id==='Wheel'||(moves&&i>=4);
    const name=wheel?scroll[i%4]:idle?'laugh'+(i-3):push?'push'+(i%4+1):frames[i];
    const dir='dist/Characters/'+role+'/';
    fs.mkdirSync(dir,{recursive:true});
    const cut=j=>id==='Push'?[0,473,878,1362,w][j]:Math.round(w*j/4);
    const x0=cut(i%4), x1=cut(i%4+1);
    const y0=Math.round(h*Math.floor(i/4)/rows), y1=Math.round(h*(Math.floor(i/4)+1)/rows);
    let l=x1,t=y1,r=0,b=0;
    for(let y=y0;y<y1;++y)for(let x=x0;x<x1;++x) if(data[(y*w+x)*4+3]>=95){
      l=Math.min(l,x); r=Math.max(r,x); t=Math.min(t,y); b=Math.max(b,y);
    }
    console.log(role,name,r-l,b-t,'margins',l-x0,x1-r,t-y0,y1-b);
    l=Math.max(x0,l-2); t=Math.max(y0,t-2); r=Math.min(x1,r+3); b=Math.min(y1,b+3);
    const scale=push?(moves ? 0.93 : 1.04):idle||wheel?0.95:(i>=8 && i!==9 ? 0.96 : 0.90);
    const px=144, fit=(px-6)/Math.max(r-l,b-t,h/rows * scale);
    const width=Math.round((r-l)*fit), height=Math.round((b-t)*fit);
    const left=push?px-width-3:Math.floor((px-width)/2), top=px-3-height;
    const sprite=await sharp(data,{raw:{width:w,height:h,channels:4}})
      .extract({left:l,top:t,width:r-l,height:b-t}).resize(width,height,{fit:'fill'})
      .extend({left,top,bottom:px-height-top,right:px-width-left,background:'#00000000'})
      .png({palette:true,quality:97,dither:0.35,compressionLevel:9}).toBuffer();
    fs.writeFileSync(dir+name+'.png',sprite);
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
  for (const id of [...roles,'Wheel','Push','Idle','Moves']) await pack(id);
  await gaze('dist/Characters/Nailoong/');
})().catch(e=>{console.error(e);process.exit(1)});
