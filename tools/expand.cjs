// Slice the additional rendered keys. Normalize per sequence to keep weight
// changes, knee flexion and the low outline of the roll intact.
const sharp = require('sharp');
const root='dist/Characters/Nailoong/';
const series=(s,n=4)=>Array.from({length:n},(_,i)=>s+(i+1));
async function sheet(file,names){
  const {data,info:{width:w,height:h}}=await sharp('art/'+file+'.png').ensureAlpha().raw().toBuffer({resolveWithObject:true});
  const raw={width:w,height:h,channels:4};
  for(let i=0;i<12;i++){
    const name=names[i],col=i%4,row=Math.floor(i/4);
    const cut=x=>Math.round(x*w/4)-(row===2&&file==='Swing'?(x===2?23:x===3?35:0):0);
    const x0=cut(col),x1=cut(col+1);
    const y0=row===0?0:Math.round(row*h/3)-(file==='Gestures'?10:3);
    const y1=row===2?h:Math.round((row+1)*h/3)-(file==='Gestures'?10:3);
    let xMin=x1,yMin=y1,xMax=x0,yMax=y0;
    for(let y=y0;y<y1;y++)for(let x=x0;x<x1;x++)if(data[4*(w*y+x)+3]>123){
      xMin=Math.min(xMin,x);xMax=Math.max(xMax,x);
      yMin=Math.min(yMin,y);yMax=Math.max(yMax,y);
    }
    const gaps=[xMin-x0,x1-1-xMax,yMin-y0,y1-1-yMax];
    if(Math.min(...gaps)<3)console.warn(name,'crop margins',gaps);
    const left=Math.max(x0,xMin-2),top=Math.max(y0,yMin-2);
    const width=Math.min(x1,xMax+3)-left,height=Math.min(y1,yMax+3)-top;
    // Measure the new keys against the same ground line as idle, sit and
    // sleep. The body gets wider as the knees fold and the elbows come down.
    const heights=[122,115,108,108,106,102,98,94,89,84,78,69];
    const size=144,fit=file==='Settle'?Math.min(138/width,heights[i]/height):
      138/Math.max(width,height,h/3*(file==='Recovery'?[.9,1.01,.9][row]:.93));
    const dstW=Math.round(width*fit),dstH=Math.round(height*fit);
    const offset=file==='Settle'?[0,0,-2,0,-3,-3,-3,-3,1,2,2,0][i]:0;
    const padX=name.startsWith('drive')?size-3-dstW:Math.floor((size-dstW)/2)+offset;
    const padY=size-3-dstH;
    const frame=await sharp(data,{raw}).extract({left,top,width,height})
      .resize(dstW,dstH,{fit:'fill'}).extend({left:padX,right:size-dstW-padX,top:padY,bottom:3,background:'#00000000'})
      .png({palette:true,quality:98,dither:0.25,compressionLevel:9}).toBuffer();
    require('node:fs').writeFileSync(root+name+'.png',frame);
    if(name==='sway3'||name==='sway4')
      await sharp(frame).flop().png({palette:true,quality:98}).toFile(root+(name==='sway3'?'sway5':'sway6')+'.png');
    if(name==='bob3'||name==='bob4')
      await sharp(frame).flop().png({palette:true,quality:98}).toFile(root+(name==='bob3'?'bob5':'bob6')+'.png');
  }
}
async function expand(){
  await sheet('Gestures',[...series('guard',3),'right',...series('finger',8)]);
  await sheet('Swing',[...series('sway'),...series('roar'),...series('roll')]);
  await sheet('Stride',[...series('stride'),...series('drive'),...series('strike',2),...series('arc',2)]);
  await sheet('Recovery',[...series('return'),...series('situp'),...series('bob')]);
  await sheet('Settle',[...series('lower'),...series('reach'),...series('doze')]);
}
module.exports=expand;
if(require.main===module)expand().catch(err=>{console.error(err);process.exitCode=1});
