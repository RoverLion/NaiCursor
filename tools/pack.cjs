/* Pack the transparent 4x3 art sheets into small, aligned PNG frames. */
const fs = require('node:fs');
const sharp = require('sharp');
const frames = ['walk1','walk2','walk3','walk4','idle','tap','grab','call','sit','sleep','dizzy','jump'];
async function pack(id){
  const {data,info:{width:w,height:h}}=await sharp('art/'+id+'.png').ensureAlpha().raw().toBuffer({resolveWithObject:true});
  const dir='dist/Characters/'+id+'/';
  fs.mkdirSync(dir,{recursive:true});
  const icons=[];
  for(let i=0;i<12;++i){
    const x0=Math.round(w*(i%4)/4), x1=Math.round(w*(i%4+1)/4);
    const y0=Math.round(h*Math.floor(i/4)/3), y1=Math.round(h*(Math.floor(i/4)+1)/3);
    let l=x1,t=y1,r=0,b=0;
    for(let y=y0;y<y1;++y)for(let x=x0;x<x1;++x) if(data[(y*w+x)*4+3]>=95){
      l=Math.min(l,x); r=Math.max(r,x); t=Math.min(t,y); b=Math.max(b,y);
    }
    console.log(id,frames[i],r-l,b-t,'margins',l-x0,x1-r,t-y0,y1-b);
    l=Math.max(x0,l-2); t=Math.max(y0,t-2); r=Math.min(x1,r+3); b=Math.min(y1,b+3);
    const px=144, fit=(px-6)/Math.max(r-l,b-t, h/3 * (i>=8 && i!==9?0.96:0.90));
    const width=Math.round((r-l)*fit), height=Math.round((b-t)*fit);
    const left=Math.floor((px-width)/2), top=px-3-height;
    const sprite=await sharp(data,{raw:{width:w,height:h,channels:4}})
      .extract({left:l,top:t,width:r-l,height:b-t}).resize(width,height,{fit:'fill'})
      .extend({left,top,bottom:px-height-top,right:px-width-left,background:'#00000000'})
      .png({palette:true,quality:97,dither:0.35,compressionLevel:9}).toBuffer();
    fs.writeFileSync(dir+frames[i]+'.png',sprite);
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
(async()=>{for (const id of ['Nailoong','Penguin']) await pack(id)})().catch(e=>{console.error(e);process.exit(1)});
