const sharp=require('sharp');
const {names,loadFrames}=require('./lighting.cjs');
async function check(){
    const poses=await loadFrames(144);
    const read=name=>poses[names.indexOf(name+'.png')];
    const base=read('hold4'),frames=[base];
    for(let i=1;i<=4;++i){
        const frame=read('look'+i); let changed=0;
        for(let j=0;j<frame.length;++j){
            if(frame[j]===base[j])continue;
            const x=(j>>2)%144,y=Math.floor(j/576);
            if(j%4===3||!((x>=70&&x<=79||x>=87&&x<=92)&&y>=13&&y<=20))
                throw Error('Pixel outside eye mask at '+x+','+y);
            ++changed;
        }
        if((i===1)!==(changed===0))throw Error('Unexpected pupil state');
        console.log('look'+i+' changed RGB channels in eye masks:',changed,'outside: 0');
        frames.push(frame);
    }
    // A magnified view for checking the short pupil-only glance.
    const pics=[];
    for(const index of [0,2,3,4,3,2,0]){
        const head=await sharp(frames[index],{raw:{width:144,height:144,channels:4}})
            .extract({left:39,top:0,width:72,height:44})
            .flatten({background:'#303e51'}).resize(360,220).removeAlpha().raw().toBuffer();
        pics.push(head);
    }
    await sharp(Buffer.concat(pics),{raw:{width:360,height:220*pics.length,pageHeight:220,channels:3}})
        .gif({loop:0,delay:[900,40,50,600,70,80,600],dither:0}).toFile('Glance.gif');
}
check().catch(e=>{console.error(e);process.exitCode=1;});
