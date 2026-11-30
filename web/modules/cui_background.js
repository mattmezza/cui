/* SPDX-License-Identifier: MIT */
export const CUI_DRAW_V2=2, CUI_BACKGROUND_CENTER_RGBA8=1, CUI_BACKGROUND_COMMAND=9;

export function prepareBackgrounds(wasm, commands, width, height, scale) {
  const images=new Map(), clips=[];
  const viewport=[0,0,width/scale,height/scale];
  let clip=viewport, remaining=8*1024*1024;
  const intersect=(a,b)=>[Math.max(a[0],b[0]),Math.max(a[1],b[1]),
    Math.min(a[2],b[2]),Math.min(a[3],b[3])];
  const edge=logical=>Math.ceil(logical*scale-.5);
  for(const [index,command] of commands.entries()){
    if(command.type==='clipPush'){
      const [x,y,w,h]=command.bounds;
      if(!command.bounds.every(Number.isFinite)||w<0||h<0||clips.length>=64)
        throw Error('CUI invalid background clip');
      clips.push(clip);clip=intersect(clip,[x,y,x+w,y+h]);continue;
    }
    if(command.type==='clipPop'){
      if(!clips.length)throw Error('CUI background clip underflow');
      clip=clips.pop();continue;
    }
    if(command.type!=='background')continue;
    const [x,y,right,bottom]=clip;
    if(right<=x||bottom<=y)continue;
    if(!wasm.gallery_prepare_background(index,width,height,scale,x,y,right-x,bottom-y,remaining))
      throw Error('CUI background preparation failed');
    const [px,py,w,h]=[0,1,2,3].map(i=>wasm.gallery_background_raster_field(i)>>>0);
    if(!w||!h)continue;
    const bytes=w*h*4, pointer=wasm.gallery_background_raster_pixels()>>>0;
    const memory=wasm.memory.buffer;
    if(px+w>width||py+h>height||!pointer||bytes>remaining||pointer+bytes>memory.byteLength)
      throw Error('CUI invalid prepared background range');
    remaining-=bytes;
    const l=Math.max(px,edge(x)),t=Math.max(py,edge(y));
    const r=Math.min(px+w,edge(right)),b=Math.min(py+h,edge(bottom));
    if(r<=l||b<=t)continue;
    const pixels=new Uint8ClampedArray(new Uint8ClampedArray(memory,pointer,bytes));
    const image=new OffscreenCanvas(w,h);
    image.getContext('2d').putImageData(new ImageData(pixels,w,h),0,0);
    images.set(index,{image,sx:l-px,sy:t-py,x:l,y:t,w:r-l,h:b-t});
  }
  if(clips.length)throw Error('CUI background unmatched clips');
  return {draw(index,target){
    const entry=images.get(index);
    if(!entry)return;
    const {image,sx,sy,x,y,w,h}=entry;
    target.save();
    target.setTransform(1,0,0,1,0,0);
    target.imageSmoothingEnabled=false;
    target.drawImage(image,sx,sy,w,h,x,y,w,h);
    target.restore();
  }};
}
