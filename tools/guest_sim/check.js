/* The browser's side of check.py, in a headless Edge or Chrome. JOB says what to do:
 *   shapes   JOB.text, one file: the pictures of JOB.seeds visits, the same as guest_test.cpp makes
 *   bad      made-up files: wrong ones, and odd ones that must be allowed
 *   take     the files JOB.texts as they are
 *   damaged  1000 of the files JOB.texts, each with one to three places damaged by chance
 * All but the first give [name, text, taken?, message] for every file. The answer is the page's text. */
"use strict";
const lcg=seed=>()=>(seed=seed*16807%2147483647)/2147483647;
function shapes(){
  const A=[.70,.75,.84],U=[.42,.40,.35],l=Math.hypot(.10,.85,.35),D=[.10/l,.85/l,.35/l],KIND=["fill","line","glow","wash","mask","trail"],f=new Guests.File(JOB.text),out=[];
  const B=[.74,.66,.62],lit=(c,n,through=.35,high)=>{const d=n[0]*D[0]+n[1]*D[1]+n[2]*D[2],s=d>0?d:-d*through;return c.map((v,i)=>v*Math.min((high?Math.max(A[i],B[i]):A[i])+U[i]*s,1.15));},dull=c=>c.map((v,i)=>v*A[i]);
  for(let k=0;k<JOB.seeds;k++){
    const random=lcg(1+k*7919);for(let i=0;i<9;i++)random();
    const r=new Guests.Run(f,{W:PW,H:PH,wind:k%6,side:k&1?.9:-.9,temp:33,night:k>>1&1,month:7,moon:k%3?[300,70]:null,open:(x,y,far)=>(.5+.5*Math.sin(x*.02+y*.05))*(far?.8:1),glare:()=>.3,random,lit,dull});
    let T=0;while(T<300&&!r.ends(T))T++;
    const o={T,P:[]};
    for(let i=0;i<JOB.pictures;i++)o.P.push(r.picture(T*(i+.5)/JOB.pictures,JOB.K,{shapes:1300,points:3000}).map(s=>[KIND.indexOf(s.kind),255*s.a,255*(s.a2??s.a),s.c,s.c2??s.c,
      [...s.p.flat().map(v=>v*16),...(s.kind==="line"?[s.w*8,0]:s.kind==="fill"||s.kind==="trail"?[]:[s.r*(s.kind==="glow"?51.2:16),0])]]));
    out.push(o);
  }
  return out;
}
const tried=[];
function go(name,text){let ok=true,m="";try{Guests.trial(new Guests.File(text));}catch(e){ok=false;m=(e instanceof GuestError?"":"NOT A GuestError: ")+e.message;}tried.push([name,text,ok,m]);}
function made(){
const TEXTS=JOB.texts,T=o=>JSON.stringify(o);
const base=()=>({format:1,id:"x",name:{de:"x",en:"x"},end:"t > 5",draw:[{oval:["10 * t",50,8,8],color:"#ff0000"}]});
const bad={"empty":"", "no JSON":"hallo", "a comma is missing":TEXTS[0].replace('"weight": 3,','"weight": 3'), "cut off":TEXTS[0].slice(0,-40), "too large":T({...base(),note:"x".repeat(17000)}), "a list, not an object":"[1,2]", "null":"null"};
const B=(n,f)=>{const o=base();f(o);bad[n]=T(o);};
B("format 2",o=>o.format=2);
B("id with a path",o=>o.id="../x");
B("no name",o=>delete o.name.en);
B("unknown entry",o=>o.colour=1);
B("temperature not a range",o=>o.when={temp:30});
B("rain not a range",o=>o.when={sky:["rain"],rain:2});
B("rain without rain in the sky",o=>o.when={rain:[2,null]});
B("too much rain",o=>o.when={sky:["rain"],rain:[2,51]});
B("odd: rain, one side open",o=>o.when={sky:["rain","fog"],rain:[2,null]});
B("wrong sky",o=>o.when={sky:["sunny"]});
B("a distance of 3 m",o=>o.distance=3);
B("a distance in words",o=>o.distance="far");
B("wrong date",o=>o.when={dates:["13-40"]});
B("Easter not two days",o=>o.when={easter:3});
B("Easter the wrong way round",o=>o.when={easter:[2,-1]});
B("Easter too far",o=>o.when={easter:[0,61]});
B("half a day of Easter",o=>o.when={easter:[0,.5]});
B("a trail without length",o=>o.draw=[{trail:[0,9,0],color:"#ffffff"}]);
B("wrong light",o=>o.draw[0].light="low");
B("wrong colour",o=>o.draw[0].color="red");
B("unknown name",o=>o.draw[0].oval[0]="10 * tt");
B("a bracket is missing",o=>o.end="(t > 5");
B("unknown function",o=>o.end="foo(t)");
B("too few values",o=>o.end="mix(t, 1)");
B("empty expression",o=>o.end="");
B("rnd in the picture",o=>o.draw[0].oval[0]="rnd(0, 9)");
B("name taken",o=>o.start={sin:1});
B("no such part",o=>o.draw.push({use:"leg"}));
B("a part uses itself",o=>{o.parts={a:{draw:[{use:"a"}]}};o.draw.push({use:"a"});});
B("a function uses itself",o=>o.functions={"f(x)":"f(x) + 1"});
B("65 times",o=>o.draw=[{times:65,repeat:o.draw}]);
B("too many points",o=>o.draw=[{fill:{v:[0,1,49],x:"v",y:"v"},color:"#ffffff"}]);
B("line without width",o=>o.draw=[{line:[0,0,9,9],color:"#ffffff"}]);
B("y is missing",o=>o.draw=[{fill:[0,0,1,1,2],color:"#ffffff"}]);
B("many signs",o=>o.end="-".repeat(3000)+"1");
B("parts 11 deep",o=>{o.parts={};for(let i=0;i<11;i++)o.parts["p"+i]={draw:i?[{use:"p"+(i-1)}]:o.draw.slice()};o.draw.push({use:"p10"});});
B("null as a value",o=>o.weight=null);
B("13 dates",o=>o.when={dates:Array(13).fill("01-01")});
B("too many sorted",o=>o.draw=[{at:[200,100],size:50,sort:true,solid:[{times:64,as:"i",repeat:[{times:3,as:"k",repeat:[{face:[[0,0,0],[1,0,0],[0,1,"i + k"]],color:"#ffffff"}]}]}]}]);
B("unknown bird",o=>o.draw.push({bird:"x",at:[0,0],span:9}));
B("bird with 2 rows",o=>o.birds={x:{wing:[[0,0,0],[1,0,0]]}});
B("rnd in choose",o=>o.choose={tries:3,best:"rnd(0, 1)"});
B("solid in solid",o=>o.draw=[{at:[9,9],size:9,solid:[{at:[9,9],size:9,solid:[]}]}]);
B("never ends",o=>o.end=0);
B("never seen",o=>o.draw[0].oval[1]=900);
B("nothing drawn",o=>o.draw=[]);
B("many empty repeats",o=>{let d=[];for(let i=0;i<7;i++)d=[{times:64,as:"i"+i,repeat:d}];o.draw=d;});
B("functions multiply",o=>{o.functions={};let l="x";for(let i=0;i<7;i++){o.functions[`f${i}(x)`]=Array(9).fill(i?`f${i-1}(x)`:"x").join(" + ");}o.draw[0].oval[0]="f6(t)";});
B("functions 9 deep",o=>{o.functions={};for(let i=0;i<9;i++)o.functions[`f${i}(x)`]=i?`f${i-1}(x)`:"x";});
B("100 brackets",o=>o.end="(".repeat(100)+"t"+")".repeat(100));
B("too many shapes",o=>o.draw=[{times:64,as:"a",repeat:[{times:16,as:"b",repeat:[{oval:["a * 8","b * 12",2,2],color:"#ffffff"}]}]}]);
B("200 names",o=>{o.start={};for(let i=0;i<200;i++)o.start["n"+i]=i;});
B("9 groups deep",o=>{let d=o.draw;for(let i=0;i<9;i++)d=[{group:d}];o.draw=d;});
for(const[n,t]of Object.entries(bad))go(n,t);
const odd=(n,f)=>{const o=base();f(o);go("odd: "+n,T(o));};
odd("divided by nothing",o=>o.draw[0].oval[0]="t / 0 + 5");
odd("root of -1",o=>o.draw[0].oval[2]="8 + sqrt(-1)");
odd("huge",o=>o.draw[0].oval[2]="t * 1e6".replace("1e6","1000000 * 1000000 * 1000000 * 1000000 * 1000000 * 1000000 * 1000000"));
odd("snow and fog",o=>{o.when={sky:["snow","fog"]};o.distance=500;});
odd("Easter",o=>o.when={easter:[-1,1]});
odd("a trail of no size",o=>o.draw=[{trail:[99,99,"t / 0"],length:-5,color:"#ffffff"},{scale:0,group:[{trail:[9,9,45],length:"t * 1000000",color:"#ffffff"}]},...o.draw]);
odd("size 0",o=>o.draw=[{scale:0,group:[...o.draw]},...o.draw]);
/* What the display counts itself is counted here just the same: the last file that fits, and the first one that does not. */
const edge=(n,f)=>{const text=k=>{const o=base();f(o,k);return T(o);},fits=k=>{try{new Guests.File(text(k));return true;}catch(e){return false;}};let a=1,b=1600;while(b-a>1){const m=a+b>>1;if(fits(m))a=m;else b=m;}go(`odd: ${n}, just enough`,text(a));go(`${n}, one too many`,text(b));};
edge("memory for parts",(o,k)=>{o.parts={a:{draw:[{if:0,...o.draw[0]}]}};for(;k;k--)o.draw.push({use:"a"});});
edge("memory for all there is",(o,k)=>{const c="#ffffff";o.birds={b:{wing:[[0,0,0],[1,1,1],[2,1,1]],wrist:.5,wing_color:[c,c],body:[[0,1],[1,1]],color:[c,c],glide:[0,0],flap:[1,1]}};
  o.functions={"f(x)":"x + 1"};o.start={s:"2 * 3"};o.parts={a:{with:["p"],set:{q:"p"},draw:[{if:0,line:[{v:[0,9,3],x:"v",y:"q"},5,"f(p)"],width:1,color:[c,c],alpha:.5}]}};
  o.draw=[{at:[200,100],size:50,solid:[{face:[[0,0,0],[1,0,0],[0,1,0]],color:c},{rod:[[0,0,0],[1,1,1]],width:1,color:c}]},{at:[9,9],scale:2,turn:3,group:o.draw},{bird:"b",at:[99,50],span:30}];for(let i=0;i<k;i++)o.draw.push({use:"a",with:{p:i}});
  o.each={z:"t"+" + 1".repeat(k%50)};});
edge("calculating",(o,k)=>{o.each={};for(let i=0;i<41;i++)o.each["n"+i]=i;o.each.z="-t"+" + t".repeat(k);o.draw[0].color=["#ff0000","2 + 3 * 4"];});
return tried;
}
function damaged(){
  const random=lcg(1+JOB.part*77777),chars='0123456789{}[]",:()+-*/<>?tvxy# .';for(let i=0;i<9;i++)random();const R=n=>Math.floor(random()*n);
  for(let i=0;i<1000;i++){
    let s=JOB.texts[i%JOB.texts.length];
    for(let k=1+R(3);k;k--){const p=R(s.length),w=R(4),c=chars[R(chars.length)];
      s=w===0?s.slice(0,p)+s.slice(p+1+R(12)):w===1?s.slice(0,p)+c+s.slice(p+1):w===2?s.slice(0,p)+c+s.slice(p):s.slice(0,p)+s.slice(R(s.length)).slice(0,1+R(20))+s.slice(p);}
    go("damaged "+i,s);
  }
  return tried;
}
let answer;try{answer=JOB.what==="shapes"?shapes():JOB.what==="bad"?made():JOB.what==="take"?(JOB.texts.forEach((t,i)=>go(String(i),t)),tried):damaged();}catch(e){answer="ERROR "+(e.stack??e.message);}
document.body.textContent=btoa(unescape(encodeURIComponent(JSON.stringify(answer,(k,v)=>typeof v==="number"?Math.round(v*1000)/1000:v).replace(/[\ud800-\udfff]/g,"?"))));
