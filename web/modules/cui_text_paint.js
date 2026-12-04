/* SPDX-License-Identifier: MIT */
const directionProbe=document.createElement('bdi');
directionProbe.dir='auto';
const directionSelectorSupported=CSS.supports('selector(:dir(rtl))');

export function canvasParagraphDirection(text){
 if(!directionSelectorSupported||!/[^\x00-\x7f]/.test(text))return 'ltr';
 if(/[\u2066-\u2069]/u.test(text)){
  // Unicode paragraph direction skips isolate contents. HTML dir=auto on a
  // raw text node can see those contents, so give it only the outer text.
  let outside='',depth=0,start=0;
  for(let i=0;i<text.length;i++){
   const code=text.charCodeAt(i);
   if(code>=0x2066&&code<=0x2068){
    if(depth===0)outside+=text.slice(start,i);
    depth++;
   }else if(code===0x2069&&depth>0){
    if(--depth===0)start=i+1;
   }
  }
  text=depth===0?outside+text.slice(start):outside;
 }
 directionProbe.textContent=text;
 const direction=directionProbe.matches(':dir(rtl)')?'rtl':'ltr';
 directionProbe.textContent='';
 return direction;
}

// Continuous glyph-mask paint. Stops/axis are already resolved by Core.
export function sampleTextPaint(p,x,y){
 const dx=p.x1-p.x0,dy=p.y1-p.y0,length=dx*dx+dy*dy;
 const t=length?((x-p.x0)*dx+(y-p.y0)*dy)/length:1;
 let right=0;while(right<p.stops.length&&p.stops[right][0]<=t)right++;
 if(!right)return p.stops[0].slice(1);
 if(right===p.stops.length)return p.stops[right-1].slice(1);
 const a=p.stops[right-1],b=p.stops[right],f=(t-a[0])/(b[0]-a[0]),alpha=a[4]+(b[4]-a[4])*f;
 if(alpha<=0)return [0,0,0,0];
 return [1,2,3].map(i=>Math.round(((1-f)*a[i]*a[4]+f*b[i]*b[4])/alpha)).concat(Math.round(alpha));
}
export function validTextPaint(p){
 if(!p||![p.x0,p.y0,p.x1,p.y1].every(Number.isFinite)||!Array.isArray(p.stops)||p.stops.length<2||p.stops.length>8)return false;
 let previous=0;for(const s of p.stops){if(s.length!==5||!s.every(Number.isFinite)||s[0]<previous||s[0]>1||s.slice(1).some(v=>v<0||v>255||!Number.isInteger(v)))return false;previous=s[0];}
 return true;
}
// clips are the active logical rectangles already installed on ctx. Round
// outwards for the mask and leave exact fractional clipping to Canvas.
export function paintGradientText(ctx,text,x,y,paint,clips=[]){
 if(!validTextPaint(paint))throw Error('Invalid CUI linear text paint');
 const transform=ctx.getTransform(),sx=transform.a,sy=transform.d,tx=transform.e,ty=transform.f;
 if(transform.b||transform.c||!(sx>0&&sy>0))throw Error('Unsupported CUI text paint transform');
 if(!text)return;
 const metrics=ctx.measureText(text);
 let x0=x-metrics.actualBoundingBoxLeft,y0=y-metrics.actualBoundingBoxAscent;
 let x1=x+metrics.actualBoundingBoxRight,y1=y+metrics.actualBoundingBoxDescent;
 for(const [cx,cy,cw,ch] of clips){
  x0=Math.max(x0,cx);y0=Math.max(y0,cy);
  x1=Math.min(x1,cx+cw);y1=Math.min(y1,cy+ch);
 }
 if(x1<=x0||y1<=y0)return;
 const pixelX=Math.max(0,Math.floor(x0*sx+tx)),pixelY=Math.max(0,Math.floor(y0*sy+ty));
 const width=Math.min(ctx.canvas.width,Math.ceil(x1*sx+tx))-pixelX;
 const height=Math.min(ctx.canvas.height,Math.ceil(y1*sy+ty))-pixelY;
 if(width<=0||height<=0)return;
 if(!Number.isFinite(width)||!Number.isFinite(height)||width*height>1048576)throw Error('CUI text paint mask exceeds 4 MiB');
 const mask=new OffscreenCanvas(width,height),out=mask.getContext('2d',{willReadFrequently:true});
 out.font=ctx.font;out.textBaseline=ctx.textBaseline;out.textAlign=ctx.textAlign;out.direction=ctx.direction;
 out.fontKerning=ctx.fontKerning;out.fontStretch=ctx.fontStretch;out.fontVariantCaps=ctx.fontVariantCaps;
 out.setTransform(sx,0,0,sy,tx-pixelX,ty-pixelY);out.fillStyle='white';out.fillText(text,x,y);
 const pixels=out.getImageData(0,0,width,height),data=pixels.data;
 for(let j=0;j<height;j++)for(let i=0;i<width;i++){
  const offset=(j*width+i)*4,coverage=data[offset+3];
  if(!coverage)continue;
  const color=sampleTextPaint(paint,(pixelX+i+.5-tx)/sx,(pixelY+j+.5-ty)/sy);
  data[offset]=color[0];data[offset+1]=color[1];data[offset+2]=color[2];data[offset+3]=Math.floor(color[3]*coverage/255);
 }
 out.putImageData(pixels,0,0);
 ctx.drawImage(mask,(pixelX-tx)/sx,(pixelY-ty)/sy,width/sx,height/sy);
}
