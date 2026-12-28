"use strict";
/* What the sky brings along for its guests: sizes, chance, the light of each sky (as guests_sky() in
 * src/sky_guests.cpp has it), and the rain. Lengths in pixels of 800 x 480; the sky is PW x PH of them. */
const PW=520,PH=236,TAU=Math.PI*2,rad=d=>d*Math.PI/180,clamp=(v,a,b)=>v<a?a:v>b?b:v,mix=(a,b,t)=>a+(b-a)*t,step=(a,b,v)=>{v=clamp((v-a)/(b-a),0,1);return v*v*(3-2*v);};
let rnd=Math.random;const between=(a,b)=>a+(b-a)*rnd();
const hash=i=>{const x=Math.sin(i*127.1+3.3)*43758.5453;return x-Math.floor(x);},noise=v=>{const i=Math.floor(v),f=v-i;return mix(hash(i),hash(i+1),f*f*(3-2*f));};
const norm=v=>{const l=Math.hypot(...v)||1;return v.map(c=>c/l);},dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
/* the light of each sky: from all sides, from the sun, and where the sun stands */
const LIGHT={clear:{amb:[.70,.75,.84],sun:[.42,.40,.35],L:norm([.1,.85,.35])},clouds:{amb:[.68,.71,.77],sun:[.30,.29,.26],L:norm([.1,.85,.35])},overcast:{amb:[.70,.73,.78],sun:[0,0,0],L:[0,1,0]},
 dusk:{amb:[.36,.37,.46],sun:[.72,.46,.24],L:norm([1,.16,.1])},gale:{amb:[.56,.59,.64],sun:[0,0,0],L:[0,1,0]}};
for(const k of["clearnight","cloudynight","overcastnight","newyear","xmas","halloween"])LIGHT[k]={amb:[.52,.56,.72],sun:[0,0,0],L:[0,1,0]};
/* rain, snow and fog as guests_sky() in sky_guests.cpp has them */
const dim=(l,k)=>({...l,amb:l.amb.map(v=>v*k)});
Object.assign(LIGHT,{rain:dim(LIGHT.overcast,.82),rainnight:dim(LIGHT.clearnight,.82),wind:LIGHT.clouds,frost:LIGHT.clear,snow:dim(LIGHT.overcast,1.05),snownight:dim(LIGHT.clearnight,1.05),fog:dim(LIGHT.overcast,.93),fognight:dim(LIGHT.clearnight,.86)});LIGHT.hot=LIGHT.clear;let light=LIGHT.clear;
const HIGH=[.74,.66,.62],lit=(c,n,through=.35,high)=>{const d=dot(n,light.L),s=d>0?d:-d*through;return c.map((v,i)=>v*Math.min(1.15,(high?Math.max(light.amb[i],HIGH[i]):light.amb[i])+light.sun[i]*s));};
const css=(c,a=1)=>`rgba(${c.map(v=>clamp(Math.round(v),0,255)).join()},${a})`;

/* The rain of the display: drops on the pane that merge and run down, and streaks behind it. */
class Rain{constructor(K,W,H,d,bft,am=.72){Object.assign(this,{K,W,H,d,bft,am,g:[]});const f=.8+1.1*am,m=520*Math.pow(clamp(am-.42,0,1),1.2);this.trail=new Float32Array(W*H);this.p=[[m*.95|0,34*f,2.2*K,.14+.16*am,700],[m*.2|0,64*f,3.6*K,.10+.10*am,1000]].map(q=>({q,d:Array.from({length:q[0]},()=>[Math.random()*1.6-.3,Math.random(),Math.random(),Math.random()])}));for(let i=0;i<160;i++)this.wet(.1);}
 wet(dt){const{K,W,H,am,g}=this,R=Math.random,cap=34+760*Math.pow(am,2.3),big=(.78+Math.pow(am,1.4))*K;let n=dt*cap/9;n=(n|0)+(R()<n%1);if(R()<dt*7*Math.pow(clamp(am-.5,0,1),1.4)*2)g.push({x:R()*W,y:R()*H*.5-20,r:(5.4+1.6*R())*K,a:R()*6.28,run:1,v:30,go:1,s:0});
  while(n--){const r=(.8+1.5*R()*R()+(R()<.10?1.3+2*R():0))*big,x=R()*W,y=R()*H,hit=g.find(o=>Math.abs(o.x-x)<o.r+r*.4&&Math.abs(o.y-y)<o.r+r*.4);if(hit)hit.r=Math.cbrt(hit.r**3+r**3);else g.push({x,y,r,a:R()*6.28,run:0,v:0,go:1,s:0});}
  for(let i=g.length-1;i>=0;i--){const o=g[i];if(!o.run){if(o.r>(5.1+.8*Math.sin(o.a))*K)o.run=1;else if(o.r<2.4*K)o.r-=dt*K*(.012+(g.length>cap?.25:0));if(o.r<.6*K){g.splice(i,1);continue;}}
   if(o.run){o.go=clamp(o.go+(R()-.5)*dt*9,.12,1.5);const v=(30+(o.r/K-3.5)*42)*o.go*K;o.v+=(v-o.v)*Math.min(1,dt*6);const dy=o.v*dt;o.y+=dy;o.x+=(R()-.5)*dy*.5+this.d*this.bft*.018*dy;o.s+=dy;o.r-=dy*.0045;const tw=o.r*.95;
    for(let y=Math.max(0,o.y-dy-2|0);y<Math.min(H,o.y);y++)for(let x=Math.max(0,o.x-tw|0);x<=Math.min(W-1,o.x+tw);x++){const u=(x+.5-o.x)/tw,f=(1-u*u)**2;if(Math.abs(u)<1&&f>this.trail[y*W+x])this.trail[y*W+x]=f;}
    if(o.s>(6+9*R())*K){o.s=0;const q=(.8+.8*R())*K;g.push({x:o.x+(R()-.5)*2,y:o.y-o.r*1.9,r:q,a:R()*6.28,run:0,v:0,go:1,s:0});o.r=Math.cbrt(Math.max(1,o.r**3-q**3));}if(o.r<3.3*K)o.run=0;if(o.y>H+9*K){g.splice(g.indexOf(o),1);continue;}}}
  for(const o of g)if(o.run)for(let i=g.length-1;i>=0;i--){const q=g[i];if(q===o||q.r>o.r||q.y<o.y-o.r)continue;const m=o.r+q.r*.6;if(Math.abs(q.x-o.x)<m&&Math.abs(q.y-o.y)<m*1.1){o.r=Math.min(7.6*K,Math.cbrt(o.r**3+q.r**3));g.splice(i,1);}}
  const k=Math.exp(-dt*.2);for(let i=0;i<this.trail.length;i++)if(this.trail[i]>.01)this.trail[i]*=k;}
 lens(o,B,C,M){const{W,H,K}=this,L=[222,228,236],ry=o.r*(o.run?1.38:1.08+.10*Math.sin(o.a)),e=o.r+1.2;for(let y=Math.max(0,o.y-ry-1.2|0);y<=Math.min(H-1,o.y+ry+1.6);y++)for(let x=Math.max(0,o.x-e|0);x<=Math.min(W-1,o.x+e);x++){const v=(y+.5-o.y)/ry,w=o.r*(o.run?1-.38*Math.max(0,-v):1+.09*Math.sin(3*v+o.a)),u=(x+.5-o.x)/w,d=Math.sqrt(u*u+v*v),i=y*W+x,a=clamp((1-d)*o.r+.5,0,1)*(M[i*4+2]<200?.62:.95);
   if(a<=0){if(d<1.45&&v>0)for(let c=0;c<3;c++)B[i*3+c]*=1-.16*(1.45-d)/.45;continue;}const z=Math.sqrt(Math.max(0,1-d*d)),q0=(16+o.r*5),sx=clamp(x-u*q0|0,0,W-1),sy=clamp(y-v*q0|0,0,H-1),q=(sy*W+sx)*3,t=clamp(v*.5+.5,0,1),sh=(.42+.86*t*t*(3-2*t))*(.62+.42*z),h=Math.max(0,1-((u+.34)**2+(v+.42)**2)*(o.r>2*K?11:7))*.62+(o.r>1.8*K?Math.max(0,1-((u-.12)**2*2.2+(v-.66)**2*14))*.30:0),g=Math.min(1,h);
   for(let c=0;c<3;c++){const m=M[i*4+c]/255,k=(C[q+c]*sh*(1-g)+L[c]*g)*m;B[i*3+c]+=(k-B[i*3+c])*a;}}}
 draw(dt,B,C,M){const{W,H,K}=this,t=this.trail,tan=this.d*.62,L=[206,214,224];for(let i=0;i<W*H;i++)if(t[i]>.01){const k=1-.10*t[i];for(let c=0;c<3;c++)B[i*3+c]*=k;}
  for(const{q,d}of this.p){const[,len0,w,al,v]=q,sp=H+len0*K,hw=w/2*Math.sqrt(1+tan*tan);for(const o of d){o[1]+=dt*v*K*(.88+.24*o[2])/sp;if(o[1]>=1){o[1]%=1;o[0]=Math.random()*1.6-.3;}const len=len0*K*(.6+.8*o[2]),y0=o[1]*sp-len0*K,x0=o[0]*W+(y0-H/2)*tan,A=al*(.35+.65*o[3]);
    for(let r=Math.max(0,Math.ceil(y0)),e=Math.min(H,y0+len);r<e;r++){const f=(r-y0)/len,cx=x0+(r-y0)*tan,a0=A*(f<.75?.25+f:4*(1-f));for(let x=Math.max(0,Math.floor(cx-hw-.5));x<=Math.min(W-1,cx+hw+.5);x++){const cov=clamp(hw+.5-Math.abs(x+.5-cx),0,1),a=a0*cov*.8*(1-Math.abs(x+.5-cx)/(hw+.5));if(a<=0)continue;const i=r*W+x;for(let c=0;c<3;c++)B[i*3+c]+=(L[c]*M[i*4+c]/255-B[i*3+c]*.55)*a;}}}}
  if(dt)for(let k=Math.ceil(dt/.05),i=0;i<k;i++)this.wet(dt/k);for(const o of this.g)this.lens(o,B,C,M);}}

/* Snow and leaves, as set_layers(), draw_flakes() and draw_leaves() in weather_sky.cpp have them. */
class Snow{constructor(K,W,H,d,bft,am,lean,night){Object.assign(this,{K,W,H,d,bft});const z=lean?.85+.85*am:.8+.75*am,m=lean?24+560*Math.pow(am,1.9):26+1500*Math.pow(am,2.1),R=Math.random;this.c=[247,250,255].map(v=>v*(night?.62:1));
  this.l=[[.6,.8,.62,26],[.27,1.35,.8,40],[.1,2.3,.8,58],[.028,5,.45,84]].map(([n,w,a,v])=>({w:w*z,a,v,f:Array.from({length:m*n|0},()=>[R()*1.6-.3,R(),R(),R(),R()*6.28])}));}
 draw(dt,B,C,M){const{K,W,H,d,bft,c}=this;for(const{w,a,v,f}of this.l)for(const o of f){o[1]+=dt*v*(.75+.5*o[2])/252;o[4]+=dt*(.6+o[3]);o[0]+=dt*d*bft*(v/26)*(3.4+2*o[2])/520;if(o[1]>=1){o[1]%=1;o[0]=Math.random()*1.6-.3;}if(o[0]>1.3)o[0]-=1.6;if(o[0]<-.3)o[0]+=1.6;
  const r=w*(.65+.7*o[2]),R=r*K,e=R+(r>3?1:.5),cy=(o[1]*252-8)*K,cx=(o[0]*520+Math.sin(o[4])*(2+w*2))*K,al=a*(.5+.5*o[3]);
  for(let y=Math.max(0,Math.floor(cy-e));y<=Math.min(H-1,cy+e);y++)for(let x=Math.max(0,Math.floor(cx-e));x<=Math.min(W-1,cx+e);x++){const q=Math.hypot(x+.5-cx,y+.5-cy),k=al*clamp(r>3?1.15*(1-q/e):R+.5-q,0,1);if(k<=0)continue;const i=y*W+x;for(let z=0;z<3;z++)B[i*3+z]+=(c[z]*M[i*4+z]/255-B[i*3+z])*k;}}}}
class Leaves{constructor(K,W,H,d,bft){Object.assign(this,{K,W,H,d,bft});const R=Math.random;this.f=Array.from({length:Math.min(24,(bft-4)*3)},()=>[R()*1.6-.3,R(),R(),R(),R()*6.28]);}
 draw(dt,B,C,M){const{K,W,H,d,bft}=this,COL=[[158,84,26],[184,115,31],[115,61,23],[140,107,36],[153,56,20]];for(const o of this.f){const q=3+6.5*o[2]*o[2];o[0]+=dt*(d<0?-1:1)*(26+bft*(9+q*2.2))/520;o[4]+=dt*(2.2+4*o[3]);if(o[0]>1.3||o[0]<-.3){o[0]=d>0?-.05:1.05;o[1]=Math.random();}
  const s=q*K,b=s*(.18+.26*Math.abs(Math.sin(o[4]*1.3))),cx=o[0]*W,cy=(.08+.84*o[1])*H+Math.sin(o[4]*.8)*9*K,ca=Math.cos(o[4]),sa=Math.sin(o[4]),col=COL[Math.min(4,o[3]*5|0)];
  for(let y=Math.max(0,cy-s-1|0);y<=Math.min(H-1,cy+s+1);y++)for(let x=Math.max(0,cx-s-1|0);x<=Math.min(W-1,cx+s+1);x++){const dx=x+.5-cx,dy=y+.5-cy,u=(dx*ca+dy*sa)/s,v=Math.abs(dy*ca-dx*sa);if(Math.abs(u)>=1||v>b+.5)continue;const k=clamp(b*Math.pow(1-u*u,.8)+.5-v,0,1),g=v<.5*K?.72:1+.18*u,i=y*W+x;for(let z=0;z<3;z++)B[i*3+z]+=(col[z]*g*M[i*4+z]/255-B[i*3+z])*k;}}}}
