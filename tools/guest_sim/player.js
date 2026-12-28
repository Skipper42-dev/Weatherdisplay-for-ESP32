/* Guests from files: reads a guest file, checks it, and makes for each picture the list of shapes the
   firmware can draw (sky_guests.h). Written so that it can be put into C++ as it is: expressions
   become short programs for a stack machine, nothing is kept from one picture to the next but the
   values of "start", and every size has a limit. */
const GUEST_LIMITS={bytes:16384,names:160,program:3000,path:48,times:64,depth:8,nested:10,sorted:128,shapes:{W:800,P:1300},points:{W:2000,P:3000},steps:30000,seconds:300,memory:65536};
class GuestError extends Error{constructor(where,what){super(where?where+": "+what:what);this.where=where;}}

const Guests=(()=>{
const D2R=Math.PI/180,sat=(v,a,b)=>v<a?a:v>b?b:v,fin=v=>Number.isFinite(v)?v:0,lin=(a,b,v)=>sat((v-a)/((b-a)||1e-6),0,1);
const bytes=c=>[c>>16&255,c>>8&255,c&255],packed=c=>c.reduce((s,v)=>s*256+sat(Math.round(v),0,255),0);
const BUILTIN=["t","W","H","wind","side","temp","night","month","moon","moon_x","moon_y"];
/* The same numbers here and on the display, whatever its processor. */
const hash=n=>{n=Math.imul(sat(n,-1e9,1e9)|0,0x9E3779B1);n^=n>>>15;n=Math.imul(n,0x85EBCA77);n^=n>>>13;return(n>>>8)/16777216;};
const noise=v=>{const i=Math.floor(v),f=v-i,a=hash(i);return a+(hash(i+1)-a)*f*f*(3-2*f);};
/* name: [arguments, what it does]; -1: any number from 2 on */
const FN={sin:[1,a=>Math.sin(a*D2R)],cos:[1,a=>Math.cos(a*D2R)],acos:[1,a=>Math.acos(sat(a,-1,1))/D2R],atan2:[2,(a,b)=>Math.atan2(a,b)/D2R],sqrt:[1,a=>Math.sqrt(Math.max(a,0))],abs:[1,Math.abs],floor:[1,Math.floor],
 min:[2,Math.min],max:[2,Math.max],clamp:[3,sat],mix:[3,(a,b,t)=>a+(b-a)*t],linear:[3,lin],smooth:[3,(a,b,v)=>{v=lin(a,b,v);return v*v*(3-2*v);}],noise:[1,v=>noise(v)],
 shade:[2,(c,k)=>packed(bytes(c).map(v=>v*k))],blend:[3,(a,b,t)=>{const p=bytes(a),q=bytes(b);t=sat(t,0,1);return packed(p.map((v,i)=>v+(q[i]-v)*t));}],
 pick:[-1,(i,...a)=>a[((Math.floor(i)%a.length)+a.length)%a.length]]};
const BIN={"+":(a,b)=>a+b,"-":(a,b)=>a-b,"*":(a,b)=>a*b,"/":(a,b)=>b?a/b:0,"%":(a,b)=>b?a-Math.floor(a/b)*b:0,"<":(a,b)=>+(a<b),">":(a,b)=>+(a>b),"<=":(a,b)=>+(a<=b),">=":(a,b)=>+(a>=b),"==":(a,b)=>+(a===b),"!=":(a,b)=>+(a!==b),"&&":(a,b)=>+(!!a&&!!b),"||":(a,b)=>+(!!a||!!b)};
const LEVEL=[["||"],["&&"],["==","!="],["<",">","<=",">="],["+","-"],["*","/","%"]];

class File{
 constructor(text){
  const size=new TextEncoder().encode(text).length;if(size>GUEST_LIMITS.bytes)throw new GuestError("",`Datei zu groß: ${size} Byte, erlaubt sind ${GUEST_LIMITS.bytes}`);
  let j;try{j=JSON.parse(text);}catch(e){const m=/position (\d+)/.exec(e.message),f=/line (\d+) column (\d+)/.exec(e.message),p=m?+m[1]:-1,l=p>=0?text.slice(0,p).split("\n"):null;throw new GuestError(f?`Zeile ${f[1]}, Spalte ${f[2]}`:l?`Zeile ${l.length}, Spalte ${l[l.length-1].length+1}`:"","kein gültiges JSON (oft fehlt ein Komma, eine Klammer oder ein Anführungszeichen)");}
  this.size=size;this.memory=0;this.names=new Map();this.slots=0;this.program=0;this.fns=new Map();this.parts=new Map();BUILTIN.forEach(n=>this.names.set(n,this.slots++));
  this.keys(j,"",["format","id","name","note","when","weight","peak","behind","distance","start","choose","each","functions","birds","parts","draw","end"],["format","id","name","draw","end"]);
  if(j.format!==1)throw new GuestError("format","muss 1 sein");
  if(typeof j.id!=="string"||!/^[a-z0-9-]{1,24}$/.test(j.id))throw new GuestError("id","1 bis 24 Zeichen aus a-z, 0-9 und -");this.id=j.id;
  this.keys(j.name,"name",["de","en"],["de","en"]);for(const l of["de","en"])if(typeof j.name[l]!=="string"||!j.name[l].trim()||new TextEncoder().encode(j.name[l]).length>60)throw new GuestError("name."+l,"ein Text mit höchstens 60 Byte (Umlaute zählen doppelt)");this.name=j.name;
  this.when=this.readWhen(j.when??{});this.weight=j.weight??3;if(typeof this.weight!=="number"||!(this.weight>0&&this.weight<=20))throw new GuestError("weight","eine Zahl über 0 bis 20");
  if(j.peak!==undefined){this.keys(j.peak,"peak",["dates","weight"],["dates","weight"]);this.readWhen({dates:j.peak.dates},"peak");if(typeof j.peak.weight!=="number"||!(j.peak.weight>0&&j.peak.weight<=20))throw new GuestError("peak.weight","eine Zahl über 0 bis 20");}this.peak=j.peak;
  if(j.behind!==undefined&&!["clouds","moon-front"].includes(j.behind))throw new GuestError("behind",'"clouds" oder "moon-front"');this.behind=j.behind;if(j.distance!==undefined&&(typeof j.distance!=="number"||j.distance<5||j.distance>500))throw new GuestError("distance","eine Zahl von 5 bis 500 (Meter)");this.distance=j.distance??40;
  const g=this.names;this.start=this.assign(j.start,"start",g,true);this.take(64*28);
  /* functions may use what is known by now, and those before them */
  this.each=[];this.lateFns=j.functions;for(const[k,v]of Object.entries(this.obj(j.functions,"functions"))){const m=/^ *([a-z_]\w*) *\( *([a-z_]\w*(?: *, *[a-z_]\w*)*) *\)$/i.exec(k);if(!m)throw new GuestError("functions."+k,'der Name muss wie "f(x)" oder "f(x, y)" aussehen');
   if(FN[m[1]]||["rnd","hash","open","glare"].includes(m[1])||this.fns.has(m[1]))throw new GuestError("functions."+k,`"${m[1]}" gibt es schon`);const s=new Map(g),args=m[2].split(",").map(a=>this.name1(a.trim(),s,"functions."+k));if(args.length>8)throw new GuestError("functions."+k,"höchstens 8 Werte");const code=this.expr(v,"functions."+k,s),deep=1+Math.max(0,...code.filter(c=>c[0]==="call").map(c=>this.fns.get(c[1]).deep));if(deep>8)throw new GuestError("functions."+k,"zu viele Funktionen ineinander");this.fns.set(m[1],{args,code,deep});}
  if(j.choose!==undefined){this.keys(j.choose,"choose",["tries","best"],["tries","best"]);if(!Number.isInteger(j.choose.tries)||j.choose.tries<2||j.choose.tries>24)throw new GuestError("choose.tries","eine ganze Zahl von 2 bis 24");this.choose={tries:j.choose.tries,best:this.expr(j.choose.best,"choose.best",g)};}
  this.each=this.assign(j.each,"each",g,false);this.birds=new Map(Object.entries(this.obj(j.birds,"birds")).map(([k,v])=>[k,this.readBird(v,"birds."+k)]));
  for(const[k,v]of Object.entries(this.obj(j.parts,"parts"))){const p="parts."+k;this.keys(v,p,["with","set","draw","note"],["draw"]);this.take(32,p);const s=new Map(g),w=v.with??[];if(!Array.isArray(w)||w.some(a=>typeof a!=="string")||w.length>12)throw new GuestError(p+".with","eine Liste von höchstens 12 Namen");
   const args=w.map(a=>[a,this.name1(a,s,p+".with")]);const set=this.assign(v.set,p+".set",s,false);this.deepest=1;const draw=this.list(v.draw,p+".draw",s,1);this.parts.set(k,{args,set,draw,deep:this.deepest});}
  this.draw=this.list(j.draw,"draw",g,0);this.end=this.expr(j.end,"end",g);
 }
 /*  What the display needs for it, as in guest_file.cpp: `size` bytes. */
 take(size,w=""){this.memory+=size+7&~7;if(this.memory>GUEST_LIMITS.memory)throw new GuestError(w,"zu viel für den Speicher");}
 /*  What stands there if the file says nothing. */
 plain(v,w){this.take(8,w);return[["n",v]];}
 /*  A program that is kept: a number takes two words. */
 keep(code,w){if((this.program+=code.length)>GUEST_LIMITS.program)throw new GuestError(w,"die Datei rechnet zu viel");this.take(4*code.reduce((n,c)=>n+(c[0]==="n"?2:1),0),w);return code;}
 obj(v,w){if(v===undefined)return{};if(typeof v!=="object"||v===null||Array.isArray(v))throw new GuestError(w,"hier gehört ein Objekt { … } hin");return v;}
 keys(o,w,may,must=[]){if(typeof o!=="object"||o===null||Array.isArray(o))throw new GuestError(w,"hier gehört ein Objekt { … } hin");for(const k of Object.keys(o)){if(!may.includes(k))throw new GuestError(w,`unbekannter Eintrag "${k}" (erlaubt: ${may.join(", ")})`);if(o[k]===null)throw new GuestError(w,`"${k}" ist leer`);}for(const k of must)if(o[k]===undefined)throw new GuestError(w,`"${k}" fehlt`);}
 name1(n,scope,w){if(!/^[a-z_]\w{0,15}$/i.test(n))throw new GuestError(w,`"${n}" ist kein Name (Buchstaben, Ziffern und _, höchstens 16)`);if(BUILTIN.includes(n)||FN[n]||["rnd","hash","open","glare"].includes(n))throw new GuestError(w,`"${n}" ist schon vergeben`);if(this.slots>=GUEST_LIMITS.names)throw new GuestError(w,`mehr als ${GUEST_LIMITS.names} Namen`);scope.set(n,this.slots);return this.slots++;}
 assign(o,w,scope,random){return Object.entries(this.obj(o,w)).map(([k,v])=>{const code=this.expr(v,w+"."+k,scope,random),slot=scope.has(k)&&!BUILTIN.includes(k)&&w==="each"?scope.get(k):this.name1(k,scope,w);this.take(16,w);return[slot,code];});}

 /*  When it may come. A range is [from, to], null leaves a side open.  */
 readWhen(o,w="when"){this.keys(o,w,["temp","wind","rain","sky","light","hours","months","easter","dates"]);const r=(k,a,b)=>{const v=o[k];if(v===undefined)return;if(!Array.isArray(v)||v.length!==2||v.some(x=>x!==null&&(typeof x!=="number"||x<a||x>b)))throw new GuestError("when."+k,`zwei Zahlen von ${a} bis ${b}, null lässt eine Seite offen`);};
  r("temp",-50,60);r("wind",0,12);r("rain",0,50);r("hours",0,24);r("months",1,12);for(const k of["hours","months"])if(o[k]&&o[k].includes(null))throw new GuestError("when."+k,"braucht beide Zahlen");
  if(o.easter!==undefined&&(!Array.isArray(o.easter)||o.easter.length!==2||o.easter.some(v=>!Number.isInteger(v)||v<-60||v>60)||o.easter[0]>o.easter[1]))throw new GuestError(w+".easter","zwei Tage von -60 bis 60, 0 ist Ostersonntag");
  if(o.sky!==undefined&&(!Array.isArray(o.sky)||!o.sky.length||o.sky.some(s=>!["clear","clouds","overcast","rain","snow","fog"].includes(s))))throw new GuestError("when.sky",'eine Liste aus "clear", "clouds", "overcast", "rain", "snow", "fog"');
  if(o.rain!=null&&!o.sky?.includes("rain"))throw new GuestError("when.rain",'braucht "rain" in "sky"');
  if(o.light!==undefined&&!["day","night"].includes(o.light))throw new GuestError("when.light",'"day" oder "night"');
  if(o.dates!==undefined&&(!Array.isArray(o.dates)||!o.dates.length||o.dates.length>12||o.dates.some(d=>typeof d!=="string"||!/^(0[1-9]|1[0-2])-(0[1-9]|[12]\d|3[01])(\.\.(0[1-9]|1[0-2])-(0[1-9]|[12]\d|3[01]))?$/.test(d))))throw new GuestError(w+".dates",'eine Liste wie "12-24" oder "08-10..08-14"');return o;}

 /*  A bird: its wings from the body to the tip as [half span, front, rear], its body as [along, radius], in parts of the span.  */
 readBird(o,w){this.keys(o,w,["note","wing","wrist","wing_color","body","color","tail","tail_color","glide","flap","through"],["wing","wrist","wing_color","body","color","glide","flap"]);this.take(296,w);const num=v=>typeof v==="number"&&Math.abs(v)<=360,rows=(k,a,b,n)=>{const v=o[k];if(!Array.isArray(v)||v.length<a||v.length>b||v.some(r=>!Array.isArray(r)||r.length!==n||!r.every(num)))throw new GuestError(`${w}.${k}`,`${a} bis ${b} Zeilen mit je ${n} Zahlen`);return v;},two=k=>{const v=o[k];if(!Array.isArray(v)||v.length!==2||!v.every(num))throw new GuestError(`${w}.${k}`,"zwei Zahlen");return v;},col=(c,p)=>{if(typeof c!=="string"||!/^#[0-9a-f]{6}$/i.test(c))throw new GuestError(p,'eine Farbe wie "#d8dce3"');return parseInt(c.slice(1),16);};
  const b={wing:rows("wing",3,6,3),body:rows("body",2,9,2),glide:two("glide"),flap:two("flap"),wrist:o.wrist,through:o.through??.35};for(const k of["wrist","through"])if(!num(b[k])||b[k]<0||b[k]>1)throw new GuestError(`${w}.${k}`,"eine Zahl von 0 bis 1");
  if(!Array.isArray(o.wing_color)||o.wing_color.length!==b.wing.length-1)throw new GuestError(w+".wing_color",`${b.wing.length-1} Farben, eine je Flügelstück`);b.parts=o.wing_color.map((c,i)=>col(c,`${w}.wing_color[${i}]`));if(!Array.isArray(o.color)||o.color.length!==2)throw new GuestError(w+".color","zwei Farben: [oben, unten]");b.color=o.color.map((c,i)=>col(c,`${w}.color[${i}]`));if(o.tail!==undefined){b.tail=two("tail");b.fan=col(o.tail_color,w+".tail_color");}return b;}

 /*  An expression: a number, or a text that becomes a program.  */
 expr(v,w,scope,random=false){
  if(typeof v==="number"){if(!Number.isFinite(v))throw new GuestError(w,"keine Zahl");return this.keep([["n",v]],w);}
  if(typeof v!=="string")throw new GuestError(w,"hier gehört eine Zahl oder ein Ausdruck in Anführungszeichen hin");
  const toks=[];const re=/\s*(?:(#[0-9a-f]{6}\b)|(\d+\.?\d*|\.\d+)|([a-z_]\w*)|(<=|>=|==|!=|&&|\|\||[-+*/%<>!?:(),]))/iy;let p=0;const end=v.trimEnd().length;while(p<end){re.lastIndex=p;const m=re.exec(v);if(!m)throw new GuestError(w,`"${v}": unerwartet bei "${v.slice(p,p+8).trim()}"`);p=re.lastIndex;toks.push(m[1]?{n:parseInt(m[1].slice(1),16)}:m[2]?{n:+m[2]}:m[3]?{id:m[3]}:{op:m[4]});}
  const code=[];let i=0,deep=0;const bad=s=>{throw new GuestError(w,`"${v.length>50?v.slice(0,47)+"…":v}": ${s}`);},is=o=>toks[i]&&toks[i].op===o,need=o=>{if(!is(o))bad(`"${o}" fehlt`);i++;};
  const tern=()=>{if(++deep>12)bad("zu tief verschachtelt");level(0);if(is("?")){i++;const j=["jz",0],e=["jmp",0];code.push(j);const a=code.length;tern();need(":");code.push(e);j[1]=code.length-a;const b=code.length;tern();e[1]=code.length-b;}deep--;};
  const level=l=>{if(l===LEVEL.length)return unary();level(l+1);while(toks[i]&&LEVEL[l].includes(toks[i].op)){const o=toks[i++].op;level(l+1);code.push([o]);}};
  const unary=()=>{const s=[];while(is("-")||is("!")){if(s.length===4)bad("zu viele Vorzeichen");s.push(is("-")?"neg":"not");i++;}prim();while(s.length)code.push([s.pop()]);};
  const prim=()=>{const k=toks[i++];if(!k)bad("bricht mittendrin ab");if(k.n!==undefined){code.push(["n",k.n]);return;}if(k.op==="("){tern();need(")");return;}if(!k.id)bad(`"${k.op}" steht an der falschen Stelle`);
   if(!is("(")){if(!scope.has(k.id))bad(`der Name "${k.id}" ist hier nicht bekannt`);code.push(["v",scope.get(k.id)]);return;}
   i++;let n=0;if(!is(")"))for(;;){tern();n++;if(!is(","))break;i++;}need(")");const f=k.id,want=(a)=>{if(a===-1?n<2||n>9:n!==a)bad(`${f}() braucht ${a===-1?"2 bis 9":a} Werte, nicht ${n}`);};
   if(f==="rnd"){if(!random)bad('rnd() gibt es nur in "start"; für viele gleiche Teile nimm hash(n)');want(2);code.push(["rnd"]);}else if(f==="hash"){want(1);code.push(["hash"]);}
   else if(f==="open"||f==="glare"){want(2);code.push(["sky",f]);}
   else if(FN[f]){want(FN[f][0]);code.push(["f",f,n]);}else if(this.fns.has(f)){want(this.fns.get(f).args.length);code.push(["call",f,n]);}else bad(`die Funktion "${f}" gibt es nicht`);};
  if(!toks.length)bad("leer");tern();if(i<toks.length)bad(`unerwartet: "${toks[i].op??toks[i].id??toks[i].n}"`);
  if(!code.some(c=>["v","rnd","hash","call","sky"].includes(c[0]))){if(this.program+code.length>GUEST_LIMITS.program)throw new GuestError(w,"die Datei rechnet zu viel");return this.keep([["n",new Run(this).run(code)]],w);}
  {let h=0;for(const c of code){h+=["n","v","rnd"].includes(c[0])?1:["neg","not","hash"].includes(c[0])?0:c[0]==="jz"||c[0]==="jmp"||c[0]==="sky"?-1:c[0]==="f"||c[0]==="call"?1-c[2]:-1;if(c[0]==="rnd")h-=2;if(h>24)bad("zu viele Zwischenwerte");}}return this.keep(code,w);}
 color(v,w,s){if(v===undefined)throw new GuestError(w,'"color" fehlt');if(!Array.isArray(v)){const c=this.expr(v,w,s);return[c,c];}if(v.length!==2)throw new GuestError(w,"eine Farbe oder zwei: [oben, unten]");return v.map((c,i)=>this.expr(c,`${w}[${i}]`,s));}
 pair(v,w,s,one){if(one&&!Array.isArray(v)){const c=this.expr(v,w,s);return[c,c];}if(!Array.isArray(v)||v.length!==2)throw new GuestError(w,"zwei Werte: [x, y]");return v.map((c,i)=>this.expr(c,`${w}[${i}]`,s));}
 /*  Points one by one, or a curve: v from, to, how many.  */
 path(v,w,s){if(!Array.isArray(v))v=[v];const out=[];let n=0;for(let i=0;i<v.length;){if(typeof v[i]==="object"&&v[i]!==null){const c=v[i],p=`${w}[${i}]`;this.keys(c,p,["v","x","y"],["v","x","y"]);if(!Array.isArray(c.v)||c.v.length!==3||!Number.isInteger(c.v[2])||c.v[2]<2||c.v[2]>GUEST_LIMITS.path)throw new GuestError(p+".v",`[von, bis, Anzahl], Anzahl 2 bis ${GUEST_LIMITS.path}`);
    this.take(40,p);const q=new Map(s),from=this.expr(c.v[0],p+".v[0]",s),to=this.expr(c.v[1],p+".v[1]",s),slot=this.name1("v",q,p);out.push({from,to,n:c.v[2],slot,x:this.expr(c.x,p+".x",q),y:this.expr(c.y,p+".y",q)});n+=c.v[2];i++;}
   else{if(i+1>=v.length||typeof v[i+1]==="object")throw new GuestError(`${w}[${i}]`,"zu diesem x fehlt das y");this.take(40,`${w}[${i}]`);out.push({x:this.expr(v[i],`${w}[${i}]`,s),y:this.expr(v[i+1],`${w}[${i+1}]`,s)});n++;i+=2;}}return{list:out,n};}
 list(a,w,scope,depth){if(!Array.isArray(a))throw new GuestError(w,"hier gehört eine Liste [ … ] hin");if(depth>GUEST_LIMITS.depth)throw new GuestError(w,"zu tief verschachtelt");this.deepest=Math.max(this.deepest??0,depth);return a.map((o,i)=>this.item(o,`${w}[${i}]`,scope,depth));}
 item(o,w,scope,depth){
  const KIND=scope.solid?{face:["through"],body:[],rod:["width"],glow:[],repeat:["times","as","set"]}:{fill:["round"],oval:[],line:["width","round"],glow:[],wash:[],trail:["length"],bird:["at","span","heading","bank","view","beat","flap","shade"],group:["at","scale","turn","set","warp"],solid:["at","size","heading","bank","view","tumble","sort","set"],repeat:["times","as","set"],use:["with"]};
  if(typeof o!=="object"||o===null||Array.isArray(o))throw new GuestError(w,"hier gehört ein Objekt { … } hin");const k=Object.keys(o).filter(x=>KIND[x]);if(k.length!==1)throw new GuestError(w,`braucht genau eines von: ${Object.keys(KIND).join(", ")}`);
  const kind=k[0],shape=!["group","repeat","use","solid","bird"].includes(kind);this.keys(o,w,[kind,"note","if",...(kind==="repeat"||kind==="use"?[]:["alpha"]),...(shape?["color","light"]:[]),...KIND[kind]]);this.take(148,w);const n={kind},X=(v,q,s=scope)=>this.expr(v,w+"."+q,s);
  if(o.if!==undefined&&kind!=="repeat")n.if=X(o.if,"if");
  if(shape){n.color=this.color(o.color,w+".color",scope);if(o.alpha!==undefined)n.alpha=this.pair(o.alpha,w+".alpha",scope,true);if(o.light!==undefined&&!["own","shade","high"].includes(o.light))throw new GuestError(w+".light",'"own": leuchtet selbst, "shade": liegt im Schatten, "high": so hoch, dass abends noch die Sonne scheint');n.own=o.light==="own"||kind==="glow"||kind==="wash"?1:o.light==="shade"?2:o.light==="high"?3:0;}
  if(scope.solid&&shape){const R=(v,q,m)=>{if(!Array.isArray(v)||v.length!==m)throw new GuestError(q,`${m} Werte`);return v.map((x,i)=>this.expr(x,`${q}[${i}]`,scope));};if(kind==="glow")n.v=R(o.glow,w+".glow",4);
   else{const[a,b,m]=kind==="face"?[3,8,3]:kind==="body"?[2,9,2]:[2,8,3];if(!Array.isArray(o[kind])||o[kind].length<a||o[kind].length>b)throw new GuestError(`${w}.${kind}`,`${a} bis ${b} Punkte`);this.take(8*m*o[kind].length,`${w}.${kind}`);n.p=o[kind].map((v,i)=>R(v,`${w}.${kind}[${i}]`,m));if(kind==="rod"){if(o.width===undefined)throw new GuestError(w,'"width" fehlt');n.width=X(o.width,"width");}n.through=o.through??.35;if(typeof n.through!=="number"||n.through<0||n.through>1)throw new GuestError(w+".through","eine Zahl von 0 bis 1");}return n;}
  if(kind==="bird"){n.bird=this.birds.get(o.bird);if(!n.bird)throw new GuestError(w+".bird",`den Vogel "${o.bird}" gibt es nicht in "birds"`);n.at=this.pair(o.at,w+".at",scope);if(o.span===undefined)throw new GuestError(w,'"span" fehlt');for(const[k,d]of[["span",0],["heading",0],["bank",0],["view",40],["beat",0],["flap",1],["shade",1]])n[k]=o[k]===undefined?this.plain(d,w):X(o[k],k);if(o.alpha!==undefined)n.alpha=X(o.alpha,"alpha");return n;}
  if(kind==="solid"){const s=new Map(scope);n.set=this.assign(o.set,w+".set",s,false);n.at=this.pair(o.at,w+".at",s);if(o.size===undefined)throw new GuestError(w,'"size" fehlt');n.size=X(o.size,"size",s);if(o.alpha!==undefined)n.alpha=X(o.alpha,"alpha",s);if(o.tumble!==undefined){if(!Array.isArray(o.tumble)||o.tumble.length!==3)throw new GuestError(w+".tumble","drei Winkel");n.tumble=o.tumble.map((v,i)=>X(v,`tumble[${i}]`,s));}else for(const[k,d]of[["heading",0],["bank",0],["view",40]])n[k]=o[k]===undefined?this.plain(d,w):X(o[k],k,s);if(o.sort!==undefined&&typeof o.sort!=="boolean")throw new GuestError(w+".sort","true oder false");n.sort=!!o.sort;s.solid=true;n.draw=this.list(o.solid,w+".solid",s,depth+1);return n;}
  if(kind==="fill"||kind==="line"){n.path=this.path(o[kind],w+"."+kind,scope);n.round=o.round??1;if(!Number.isInteger(n.round)||n.round<1||n.round>4)throw new GuestError(w+".round","1 bis 4");const c=kind==="fill"?n.path.n*n.round:(n.path.n-1)*n.round+1;if(n.path.n<(kind==="fill"?3:2))throw new GuestError(w,"zu wenige Punkte");if(c>GUEST_LIMITS.path)throw new GuestError(w,`${c} Punkte, erlaubt sind ${GUEST_LIMITS.path}`);if(kind==="line"){if(o.width===undefined)throw new GuestError(w,'"width" fehlt');n.width=X(o.width,"width");}}
  else if(kind==="oval"){if(!Array.isArray(o.oval)||o.oval.length<4||o.oval.length>5)throw new GuestError(w+".oval","[x, y, Radius x, Radius y] oder dazu die Drehung in Grad");n.v=o.oval.map((v,i)=>X(v,`oval[${i}]`));}
  else if(shape){if(!Array.isArray(o[kind])||o[kind].length!==3)throw new GuestError(`${w}.${kind}`,kind==="trail"?"[x, y, Richtung in Grad]":"[x, y, Radius]");n.v=o[kind].map((v,i)=>X(v,`${kind}[${i}]`));if(kind==="trail"){if(o.length===undefined)throw new GuestError(w,'"length" fehlt');n.v.push(X(o.length,"length"));}}
  else if(kind==="group"){const s=new Map(scope);n.set=this.assign(o.set,w+".set",s,false);if(o.at!==undefined)n.at=this.pair(o.at,w+".at",s);if(o.scale!==undefined)n.scale=this.pair(o.scale,w+".scale",s,true);if(o.turn!==undefined)n.turn=X(o.turn,"turn",s);if(o.alpha!==undefined)n.alpha=X(o.alpha,"alpha",s);
   if(o.warp!==undefined){const q=new Map(s);n.wx=this.slots;q.set("x",this.slots++);q.set("y",this.slots++);if(this.slots>GUEST_LIMITS.names)throw new GuestError(w+".warp",`mehr als ${GUEST_LIMITS.names} Namen`);n.warp=this.pair(o.warp,w+".warp",q);}n.draw=this.list(o.group,w+".group",s,depth+1);}
  else if(kind==="repeat"){if(!Number.isInteger(o.times)||o.times<1||o.times>GUEST_LIMITS.times)throw new GuestError(w+".times",`eine ganze Zahl von 1 bis ${GUEST_LIMITS.times}`);const s=new Map(scope);s.solid=scope.solid;n.times=o.times;n.slot=this.name1(o.as??"i",s,w+".as");n.set=this.assign(o.set,w+".set",s,false);if(o.if!==undefined)n.each=X(o.if,"if",s);n.draw=this.list(o.repeat,w+".repeat",s,depth+1);}
  else{const p=this.parts.get(o.use);if(!p)throw new GuestError(w+".use",`das Teil "${o.use}" gibt es nicht (oder erst weiter unten)`);n.part=p;if(depth+p.deep>GUEST_LIMITS.nested)throw new GuestError(w,"zu tief verschachtelt");this.deepest=Math.max(this.deepest,depth+p.deep);const g=this.obj(o.with,w+".with"),miss=p.args.filter(a=>g[a[0]]===undefined).map(a=>a[0]),extra=Object.keys(g).filter(x=>!p.args.some(a=>a[0]===x));if(miss.length)throw new GuestError(w+".with",`"${miss[0]}" fehlt`);if(extra.length)throw new GuestError(w+".with",`"${extra[0]}" kennt das Teil nicht`);this.take(8*p.args.length,w+".with");n.args=p.args.map(([a,slot])=>[slot,X(g[a],"with."+a)]);}
  return n;}
}

/*  One visit of a guest: its values, and the shapes of a picture.  */
class Run{
 constructor(file,env){this.file=file;this.v=new Float32Array(GUEST_LIMITS.names+64);this.steps=0;this.seed=1;this.stack=[];if(!env)return;this.env=env;this.seed=env.random?.()??Math.random();this.rnd=env.random??Math.random;[0,env.W,env.H,env.wind,env.side,env.temp,env.night,env.month??7,+!!env.moon,env.moon?.[0]??0,env.moon?.[1]??0].forEach((x,i)=>this.v[i]=x);let best=-1e30,keep=null;for(let k=0;k<(file.choose?.tries??1);k++){this.steps=0;for(const[s,c]of file.start)this.v[s]=this.run(c);if(!file.choose)break;const q=this.run(file.choose.best);if(q>best||!keep){best=q;keep=this.v.slice();}}if(keep)this.v.set(keep);}
 run(code){if(this.steps>GUEST_LIMITS.steps){this.cut=true;return 0;}const S=this.stack,base=S.length;for(let i=0;i<code.length;i++){const c=code[i];this.steps++;switch(c[0]){case"n":S.push(c[1]);break;case"v":S.push(this.v[c[1]]);break;case"neg":S.push(-S.pop());break;case"not":S.push(+!S.pop());break;case"jz":if(!S.pop())i+=c[1];break;case"jmp":i+=c[1];break;
   case"rnd":{const b=S.pop(),a=S.pop();S.push(a+(b-a)*this.rnd());break;}case"sky":{const y=S.pop(),x=S.pop();S.push(fin(c[1]==="open"?this.env.open?.(x,y,this.file.behind==="clouds")??1:this.env.glare?.(x,y)??0));break;}case"hash":S.push(hash(Math.floor(S.pop())+Math.floor(this.seed*4096)));break;case"f":S.push(fin(FN[c[1]][1](...S.splice(S.length-c[2],c[2]))));break;
   case"call":{const f=this.file.fns.get(c[1]),a=S.splice(S.length-c[2],c[2]);f.args.forEach((s,k)=>this.v[s]=a[k]);S.push(this.run(f.code));break;}default:{const b=S.pop(),a=S.pop();S.push(fin(BIN[c[0]](a,b)));}}}
  const r=S.pop();S.length=base;return r;}
 /*  Whether it is over at t seconds.  */
 ends(t){this.v[0]=t;this.steps=0;this.cut=false;for(const[s,c]of this.file.each)this.v[s]=this.run(c);return!!this.run(this.file.end);}
 /*  The picture at t seconds, K pixels for one of the page of 800 x 480.  */
 picture(t,K,limits){this.v[0]=t;this.steps=0;this.out=[];this.points=0;this.max=limits;this.cut=false;this.K=K;for(const[s,c]of this.file.each)this.v[s]=this.run(c);this.over=!!this.run(this.file.end)||t>GUEST_LIMITS.seconds;this.items(this.file.draw,{m:[1,0,0,1,0,0],size:1,up:null,warp:null},1);return this.out;}
 place(f,x,y){while(f){if(f.warp){this.v[f.wx]=x;this.v[f.wx+1]=y;const X=this.run(f.warp[0]);y=this.run(f.warp[1]);x=X;}const m=f.m;[x,y]=[m[0]*x+m[2]*y+m[4],m[1]*x+m[3]*y+m[5]];f=f.up;}return[sat(x*this.K,-1900,1900),sat(y*this.K,-1900,1900)];}
 add(s,n){if(this.out.length>=this.max.shapes||this.points+n>this.max.points||this.steps>GUEST_LIMITS.steps){this.cut=true;return;}const r=s.kind==="line"?s.w/2+1:s.kind==="glow"?3.2*s.r:s.kind==="wash"||s.kind==="trail"?s.r:0,q=s.kind==="trail"?s.p.slice(0,2):s.p,xs=q.map(p=>p[0]),ys=q.map(p=>p[1]);if(Math.max(...xs)+r<0||Math.max(...ys)+r<0||Math.min(...xs)-r>=PW*this.K||Math.min(...ys)-r>=PH*this.K)return;this.out.push(s);this.points+=n;}
 tone(c,own,n=[0,1,0],through=.35){const b=bytes(c);return own===1?b:own===2?this.env.dull(b):this.env.lit(b,n,through,own===3);}
 /*  What an airliner leaves behind it: ten parts, as the display draws them (trail_row() in sky_guests.cpp).  */
 trail(f,[x,y,dir,length],c,a){const p=this.place(f,x,y),q=this.place(f,x-Math.cos(dir*D2R),y-Math.sin(dir*D2R)),k=Math.max(Math.hypot(p[0]-q[0],p[1]-q[1]),1e-3),ux=(p[0]-q[0])/k,uy=(p[1]-q[1])/k,len=sat(length,10,1000),at=s=>[sat(p[0]-ux*s*k,-1900,1900),sat(p[1]-uy*s*k,-1900,1900)];
  for(let i=0;i<10;i++){const to=len*(i+1)/10;this.add({kind:"trail",p:[at(len*i/10),at(to),p,[ux*1875,uy*1875],[Math.min(k,15)*128,len]],r:(3.6+.0275*to)*k,a,a2:i/255,c,c2:[hash(Math.floor(this.seed*4096))*255,0,0]},5);}}
 /*  What flies: heading (0 to the right, 90 away from the viewer), bank to its right, seen from below at an angle.  */
 frame(psi,bank,e){const c=Math.cos(psi),s=Math.sin(psi),cb=Math.cos(bank),sb=Math.sin(bank),ce=Math.cos(e),se=Math.sin(e);return{h:[c,0,s],r:[s*cb,-sb,-c*cb],u:[s*sb,cb,-c*sb],ce,se};}
 tumbled(a,b,c){const T=([x,y,z])=>{[x,z]=[x*Math.cos(c)-z*Math.sin(c),x*Math.sin(c)+z*Math.cos(c)];[y,z]=[y*Math.cos(b)-z*Math.sin(b),y*Math.sin(b)+z*Math.cos(b)];return[x*Math.cos(a)-y*Math.sin(a),x*Math.sin(a)+y*Math.cos(a),z];};return{h:T([1,0,0]),r:T([0,0,1]),u:T([0,1,0]),ce:1,se:0};}
 polygon(f,p,c,c2,a){this.add({kind:"fill",p:p.map(q=>this.place(f,q[0],q[1])),a,a2:a,c,c2},p.length);}
 face(f,F,x,y,s,p,c,through,a,k=1){const sub=(u,v)=>u.map((q,i)=>q-v[i]),A=sub(p[1],p[0]),B=sub(p[p.length-1],p[0]);let n=[A[1]*B[2]-A[2]*B[1],A[2]*B[0]-A[0]*B[2],A[0]*B[1]-A[1]*B[0]];const l=1/Math.max(Math.hypot(...n),1e-6);n=n.map(v=>v*l);if(-(n[1]*F.se+n[2]*F.ce)<0)n=n.map(v=>-v);
  const col=(c.length?c:bytes(c)).map(v=>v*k),q=through.own?this.tone(c,through.own,n,through.through):this.env.lit(col,n,through);this.polygon(f,p.map(v=>[x+v[0]*s,y-(v[1]*F.ce-v[2]*F.se)*s]),q,q,a);}
 body(f,F,x,y,s,axis,top,under,a,k=1){const dx=F.h[0],dy=-(F.h[1]*F.ce-F.h[2]*F.se),l=Math.max(Math.hypot(dx,dy),1e-3),side=dy/l>0?1:-1,nx=-dy/l*side,ny=dx/l*side,P=[],Q=[];for(const[u,r]of axis){const e=Math.max(r,.28/s),px=x+dx*u*s,py=y+dy*u*s;P.push([px-nx*e*s,py-ny*e*s]);Q.unshift([px+nx*e*s,py+ny*e*s]);}
  this.polygon(f,[...P,...Q],typeof top==="number"?this.env.lit(bytes(top).map(v=>v*k),F.u,.6):top,typeof under==="number"?this.env.lit(bytes(under).map(v=>v*k),[0,0,-1],.3):under,a);}
 bird(f,n,alpha){const[x,y]=n.at.map(c=>this.run(c)),[span,psi,bank,e,t,flap,k]=["span","heading","bank","view","beat","flap","shade"].map(q=>this.run(n[q])),B=n.bird,F=this.frame(psi*D2R,bank*D2R,e*D2R),a=alpha*(n.alpha?sat(this.run(n.alpha),0,1):1);if(a<=.004||span<=0)return;
  const a1=(B.glide[0]+flap*B.flap[0]*Math.sin(t*D2R))*D2R,a2=(B.glide[1]+flap*B.flap[1]*Math.sin(t*D2R-1.25))*D2R,c1=Math.cos(a1),s1=Math.sin(a1),c2=Math.cos(a1+a2),s2=Math.sin(a1+a2),at=(X,Y,Z)=>[0,1,2].map(i=>F.h[i]*X+F.r[i]*Y+F.u[i]*Z);
  const wing=side=>{const p=B.wing.map(([s,fwd,aft])=>{const i=Math.min(s,B.wrist)/2,o=Math.max(0,s-B.wrist)/2,w=side*(i*c1+o*c2),h=i*s1+o*s2+.012;return[at(fwd,w,h),at(aft,w,h)];});for(let i=0;i<p.length-1;i++)this.face(f,F,x,y,span,[p[i][0],p[i+1][0],p[i+1][1],p[i][1]],B.parts[i],B.through,a,k);};
  const near=F.r[2]<0?1:-1,over=a1<-.05;wing(-near);if(B.tail){const[b,w]=B.tail;this.face(f,F,x,y,span,[[-.1,.03],[-b*.89,w],[-b*.975,w*.53],[-b,0],[-b*.975,-w*.53],[-b*.89,-w],[-.1,-.03]].map(q=>at(q[0],q[1],.004)),B.fan,B.through,a,k);}if(!over)wing(near);this.body(f,F,x,y,span,B.body,B.color[0],B.color[1],a,k);if(over)wing(near);}
 solid(list,f,G,alpha){const{F,x,y,s}=G,at=q=>[0,1,2].map(i=>F.h[i]*q[0]+F.r[i]*q[1]+F.u[i]*q[2]),flat=v=>[x+v[0]*s,y-(v[1]*F.ce-v[2]*F.se)*s],deep=v=>v[1]*F.se+v[2]*F.ce;
  for(const n of list){if(++this.steps>GUEST_LIMITS.steps){this.cut=true;return;}if(n.kind==="repeat"){for(let i=0;i<n.times;i++){if(++this.steps>GUEST_LIMITS.steps){this.cut=true;return;}this.v[n.slot]=i;for(const[q,c]of n.set)this.v[q]=this.run(c);if(n.each&&!this.run(n.each))continue;this.solid(n.draw,f,G,alpha);}continue;}
   if(n.if&&!this.run(n.if))continue;const a=(n.alpha?sat(this.run(n.alpha[0]),0,1):1)*alpha;if(a<=.004)continue;const c0=this.run(n.color[0]),c1=this.run(n.color[1]),from=this.out.length;let z=0;
   if(n.kind==="glow"){const v=n.v.map(c=>this.run(c)),q=at(v);z=deep(q);this.add({kind:"glow",p:[this.place(f,...flat(q))],r:Math.max(v[3],0)*f.size*this.K,a,a2:a,c:bytes(c0),c2:bytes(c0)},2);}
   else if(n.kind==="body"){const p=n.p.map(q=>q.map(c=>this.run(c)));z=p.reduce((m,q)=>m+deep(at([q[0],0,0])),0)/p.length;this.body(f,F,x,y,s,p,n.own?this.tone(c0,n.own,F.u,.6):c0,n.own?this.tone(c1,n.own,[0,0,-1],.3):c1,a);}
   else{const p=n.p.map(q=>at(q.map(c=>this.run(c))));z=p.reduce((m,q)=>m+deep(q),0)/p.length;if(n.kind==="face")this.face(f,F,x,y,s,p,c0,n.own?{own:n.own,through:n.through}:n.through,a);
    else{const w=Math.max(this.run(n.width),0)*f.size*this.K,c=this.tone(c0,n.own,[0,0,-1]),q=p.map(v=>this.place(f,...flat(v)));for(let i=0;i+1<q.length;i++)this.add({kind:"line",p:[q[i],q[i+1]],w,c,c2:c,a,a2:a},3);}}
   for(let i=from;i<this.out.length;i++)this.out[i].z=z;}}
 items(list,f,alpha){for(const n of list){if(++this.steps>GUEST_LIMITS.steps){this.cut=true;return;}if(n.if&&!this.run(n.if))continue;
   if(n.kind==="group"){for(const[s,c]of n.set)this.v[s]=this.run(c);const a=alpha*(n.alpha?sat(this.run(n.alpha),0,1):1);if(a<=.004)continue;const at=n.at?n.at.map(c=>this.run(c)):[0,0],sc=n.scale?n.scale.map(c=>this.run(c)):[1,1],w=n.turn?this.run(n.turn)*D2R:0,c=Math.cos(w),s=Math.sin(w);
     this.items(n.draw,{m:[sc[0]*c,sc[1]*s,-sc[0]*s,sc[1]*c,at[0],at[1]],size:f.size*Math.sqrt(Math.abs(sc[0]*sc[1])),up:f,warp:n.warp,wx:n.wx},a);continue;}
   if(n.kind==="bird"){this.bird(f,n,alpha);continue;}
   if(n.kind==="solid"){for(const[s,c]of n.set)this.v[s]=this.run(c);const a=alpha*(n.alpha?sat(this.run(n.alpha),0,1):1);if(a<=.004)continue;const[x,y]=n.at.map(c=>this.run(c)),s=this.run(n.size);if(s<=0)continue;const w=(n.tumble??[n.heading,n.bank,n.view]).map(c=>this.run(c)*D2R),from=this.out.length;this.solid(n.draw,f,{F:n.tumble?this.tumbled(...w):this.frame(...w),x,y,s},a);
     if(n.sort){const l=this.out.splice(from);if(l.length>GUEST_LIMITS.sorted)this.cut=true;else for(let i=1;i<l.length;i++)for(let j=i;j>0&&l[j].z>l[j-1].z;j--){this.steps++;[l[j],l[j-1]]=[l[j-1],l[j]];}this.out.push(...l);}continue;}
   if(n.kind==="repeat"){for(let i=0;i<n.times;i++){if(++this.steps>GUEST_LIMITS.steps){this.cut=true;return;}this.v[n.slot]=i;for(const[s,c]of n.set)this.v[s]=this.run(c);if(n.each&&!this.run(n.each))continue;this.items(n.draw,f,alpha);}continue;}
   if(n.kind==="use"){const a=n.args.map(([,c])=>this.run(c));n.args.forEach(([s],i)=>this.v[s]=a[i]);for(const[s,c]of n.part.set)this.v[s]=this.run(c);this.items(n.part.draw,f,alpha);continue;}
   const a=(n.alpha?n.alpha.map(c=>sat(this.run(c),0,1)):[1,1]).map(x=>x*alpha);if(a[0]<=.004&&a[1]<=.004)continue;const[c0,c1]=n.color.map(c=>this.tone(this.run(c),n.own)),s={kind:n.kind,a:a[0],a2:a[1],c:c0,c2:c1};
   if(n.kind==="glow"||n.kind==="wash"){const[x,y,r]=n.v.map(c=>this.run(c));s.p=[this.place(f,x,y)];s.r=Math.max(r,0)*f.size*this.K;this.add(s,2);continue;}
   if(n.kind==="trail"){this.trail(f,n.v.map(c=>this.run(c)),c0,a[0]);continue;}
   if(n.kind==="oval"){const[x,y,rx,ry,q=0]=n.v.map(c=>this.run(c)),big=Math.max(Math.abs(rx),Math.abs(ry))*f.size*this.K,N=big<3?10:big<12?14:24,co=Math.cos(q*D2R),si=Math.sin(q*D2R);s.kind="fill";s.p=[];for(let i=0;i<N;i++){const e=i/N*2*Math.PI,u=rx*Math.cos(e),v=ry*Math.sin(e);s.p.push(this.place(f,x+u*co-v*si,y+u*si+v*co));}this.add(s,N);continue;}
   let p=[];for(const q of n.path.list){if(!q.n){p.push([this.run(q.x),this.run(q.y)]);continue;}const from=this.run(q.from),to=this.run(q.to);for(let i=0;i<q.n;i++){this.v[q.slot]=from+(to-from)*i/(q.n-1);p.push([this.run(q.x),this.run(q.y)]);}}
   if(n.round>1){const o=[],N=p.length,shut=n.kind==="fill",at=i=>shut?p[(i+N)%N]:p[sat(i,0,N-1)];for(let i=0;i<(shut?N:N-1);i++)for(let k=0;k<n.round;k++){const t=k/n.round,A=at(i-1),B=at(i),C=at(i+1),E=at(i+2);o.push([0,1].map(j=>.5*(2*B[j]+(C[j]-A[j])*t+(2*A[j]-5*B[j]+4*C[j]-E[j])*t*t+(3*B[j]-A[j]-3*C[j]+E[j])*t*t*t)));}if(!shut)o.push(p[N-1]);p=o;}
   p=p.map(q=>this.place(f,q[0],q[1]));if(n.kind==="fill"){s.p=p;this.add(s,p.length);continue;}
   const w=Math.max(this.run(n.width),0)*f.size*this.K,N=p.length-1,mixc=t=>c0.map((v,i)=>v+(c1[i]-v)*t);for(let i=0;i<N;i++)this.add({kind:"line",p:[p[i],p[i+1]],w,c:mixc(i/N),c2:mixc((i+1)/N),a:a[0]+(a[1]-a[0])*i/N,a2:a[0]+(a[1]-a[0])*(i+1)/N},3);}}
}

/*  A part of a trail, pixel by pixel: two lines that spread into one and break up.  */
const ROUGH=Array.from({length:256},(_,i)=>{const x=Math.sin(i*127.1+3.3)*43758.5453;return x-Math.floor(x);}),rough=v=>{const i=Math.floor(v),f=v-i;return ROUGH[i&255]+(ROUGH[i+1&255]-ROUGH[i&255])*f*f*(3-2*f);};
function trailOnto(g,s){const[A,B,P,U,Q]=s.p,ux=U[0]/1875,uy=U[1]/1875,k=Q[0]/128,len=Q[1],off=s.c2[0]*.8,part=Math.round(s.a2*255),K=g.canvas.width/PW,soft=(a,b,v)=>{v=lin(a,b,v);return v*v*(3-2*v);};
 const x0=Math.max(0,Math.floor(Math.min(A[0],B[0])-s.r)),y0=Math.max(0,Math.floor(Math.min(A[1],B[1])-s.r)),W=Math.min(g.canvas.width,Math.ceil(Math.max(A[0],B[0])+s.r))-x0,H=Math.min(g.canvas.height,Math.ceil(Math.max(A[1],B[1])+s.r))-y0;if(W<1||H<1)return;
 const o=new ImageData(W,H);for(let j=0,i=0;j<H;j++)for(let n=0;n<W;n++,i+=4){const x=x0+n,u=x+.5-P[0],v=y0+j+.5-P[1],d=-(u*ux+v*uy)/k,q=(v*ux-u*uy)/k;if(d<0||Math.floor(d*10/len)!==part)continue;const w=.62+d*.0125,h=1.45*Math.exp(-d/60),e=1/(2*w*w),a=(q-h)**2*e,b=(q+h)**2*e;if(Math.min(a,b)>5)continue;
  const left=1-d/len,X=off+x/K,r=rough(X/15+q*.12)*.65+rough(X/6+7)*.35,l=Math.min(1,(Math.exp(-a)+Math.exp(-b))*.8)*soft(0,7,d)*left*(.85+.15*left)*(1+(.45+r-1)*soft(20,150,d))*(.72/(.62+d*.0042));if(l<.01)continue;for(let c=0;c<3;c++)o.data[i+c]=s.c[c];o.data[i+3]=255*s.a*l;}
 const c=new OffscreenCanvas(W,H);c.getContext("2d").putImageData(o,0,0);g.drawImage(c,x0,y0);}
/*  The list onto a canvas whose unit is a pixel of the panel.  */
function paint(g,list){const css=(c,a)=>`rgba(${c.map(v=>sat(Math.round(v),0,255)).join()},${a.toFixed(3)})`;for(const s of list){
  if(s.kind==="fill"){let y0=1e9,y1=-1e9;g.beginPath();s.p.forEach((p,i)=>{i?g.lineTo(p[0],p[1]):g.moveTo(p[0],p[1]);y0=Math.min(y0,p[1]);y1=Math.max(y1,p[1]);});g.closePath();if(y1-y0<.5||(s.a===s.a2&&s.c.every((v,i)=>v===s.c2[i])))g.fillStyle=css(s.c,s.a);else{const k=g.createLinearGradient(0,y0,0,y1);k.addColorStop(0,css(s.c,s.a));k.addColorStop(1,css(s.c2,s.a2));g.fillStyle=k;}g.fill();}
  else if(s.kind==="line"){const[p,q]=s.p;if(s.a===s.a2&&s.c.every((v,i)=>v===s.c2[i]))g.strokeStyle=css(s.c,s.a);else{const k=g.createLinearGradient(p[0],p[1],q[0]+.01,q[1]);k.addColorStop(0,css(s.c,s.a));k.addColorStop(1,css(s.c2,s.a2));g.strokeStyle=k;}g.lineWidth=Math.max(s.w,.2);g.lineCap="round";g.beginPath();g.moveTo(p[0],p[1]);g.lineTo(q[0]+(p[0]===q[0]&&p[1]===q[1]?.01:0),q[1]);g.stroke();}
  else if(s.kind==="trail")trailOnto(g,s);
  else{const[x,y]=s.p[0],R=Math.max(s.kind==="glow"?s.r*3.2:s.r,.1),k=g.createRadialGradient(x,y,0,x,y,R);if(s.kind==="glow"){const w=css(s.c.map(v=>v+(255-v)*.65),s.a);k.addColorStop(0,w);k.addColorStop(.2,w);k.addColorStop(.36,css(s.c,s.a*.62));k.addColorStop(.6,css(s.c,s.a*.16));}else for(let i=0;i<=5;i++)k.addColorStop(i/6,css(s.c,s.a*(1-(i/6)**2)**2));k.addColorStop(1,css(s.c,0));g.fillStyle=k;g.fillRect(x-R,y-R,2*R,2*R);}}}

/*  A trial before a file is taken: it has to end, to show something, and to keep within the limits of the
    smaller displays, whatever chance and wind make of it. First its length, then 40 pictures spread over it. */
function trial(file){const m={shapes:GUEST_LIMITS.shapes.W,points:GUEST_LIMITS.points.W},o={lasts:0,shapes:0,points:0,steps:0},s=t=>String(Math.round(t*10)/10).replace(".",",")+" s";let seen=false;const wind=file.when.wind??[0,12];
 for(let n=0;n<4;n++){let q=1+n*7919;const random=()=>(q=q*16807%2147483647)/2147483647;for(let i=0;i<9;i++)random();const run=new Run(file,{W:PW,H:PH,wind:(n&1?wind[1]:wind[0])??(n&1?12:0),side:n&2?.9:-.9,temp:file.when.temp?.[0]??20,night:file.when.light?+(file.when.light==="night"):n>>1,random,month:file.when.months?.[0]??7,moon:n&1?[300,70]:null,lit:c=>c,dull:c=>c});
  let T=0;while(T<=GUEST_LIMITS.seconds&&!run.ends(T))T++;if(run.cut)throw new GuestError("",`rechnet zu viel für ein Bild (mehr als ${GUEST_LIMITS.steps} Schritte)`);if(T>GUEST_LIMITS.seconds)throw new GuestError("end",`wird in ${GUEST_LIMITS.seconds} s nicht erreicht`);o.lasts=Math.max(o.lasts,T);
  for(let i=0;i<40;i++){const t=T*(i+.5)/40,l=run.picture(t,n&1?1.25:1,m);seen=seen||l.length>0;o.shapes=Math.max(o.shapes,l.length);o.points=Math.max(o.points,run.points);o.steps=Math.max(o.steps,run.steps);
   if(run.cut)throw new GuestError("",run.steps>GUEST_LIMITS.steps?`rechnet nach ${s(t)} zu viel für ein Bild (mehr als ${GUEST_LIMITS.steps} Schritte)`:`braucht nach ${s(t)} zu viele Formen (erlaubt: ${m.shapes} Formen mit ${m.points} Punkten)`);}}
 if(!seen)throw new GuestError("draw","es ist nie etwas zu sehen");return o;}

/*  Easter Sunday of a year as [month, day], and how many days after it a day is.  */
function easter(y){const a=y%19,b=Math.floor(y/100),c=y%100,f=Math.floor,d=(19*a+b-f(b/4)-f((b-f((b+8)/25)+1)/3)+15)%30,e=(32+2*(b%4)+2*f(c/4)-d-c%4)%7,n=d+e-7*f((a+11*d+22*e)/451)+114;return[f(n/31),n%31+1];}
function easterDay(y,month,day){const[m,d]=easter(y);return Math.round((Date.UTC(y,month-1,day)-Date.UTC(y,m-1,d))/864e5);}

/*  The hours it comes in; past midnight, but by day only, are a morning and an evening.  */
function hours(w){const[a,b]=w.hours.map(h=>{const m=Math.round(h*60);return Math.floor(m/60)+(m%60?":"+String(m%60).padStart(2,"0"):"");});return w.hours[0]>w.hours[1]&&w.light==="day"?`bis ${b} und ab ${a} Uhr`:`von ${a} bis ${b} Uhr`;}

/*  Why it does not come now; an empty list: it may.  */
function why(w,c){const no=[],f=v=>String(v).replace(".",","),r=(k,v,name,unit)=>{const q=w[k];if(!q)return;if(q[0]!==null&&v<q[0])no.push(`${name} ${f(v)}${unit}, nötig ab ${f(q[0])}${unit}`);if(q[1]!==null&&v>q[1])no.push(`${name} ${f(v)}${unit}, erlaubt bis ${f(q[1])}${unit}`);};
 r("temp",c.temp,"Temperatur"," °C");r("wind",c.wind,"Wind"," Bft");if(c.sky==="rain"&&w.sky?.includes("rain"))r("rain",c.rain,"Regen"," mm/h");const SKY={clear:"klar",clouds:"wolkig",overcast:"bedeckt",rain:"Regen",snow:"Schnee",fog:"Nebel"},s=w.sky??["clear","clouds","overcast"];if(!s.includes(c.sky))no.push(`Himmel ${SKY[c.sky]??"anders"}, nötig: ${s.map(x=>SKY[x]).join(" oder ")}`);
 if(w.light&&w.light!==c.light)no.push(w.light==="day"?"nur am Tag":"nur in der Nacht");const inside=(v,a,b,half)=>a<=b?v>=a&&(half?v<b:v<=b):v>=a||(half?v<b:v<=b);if(w.hours&&!inside(c.hour,...w.hours,true))no.push("nur "+hours(w));if(w.months&&!inside(c.month,...w.months))no.push(`nur in den Monaten ${w.months.join(" bis ")}`);
 if(w.easter&&(c.easter<w.easter[0]||c.easter>w.easter[1])){const s=v=>(v<0?"":"+")+v;no.push(`nur um Ostern (Tag ${s(w.easter[0])} bis ${s(w.easter[1])}, 0 = Ostersonntag)`);}
 if(w.dates){const d=c.month*100+c.day,n=x=>+x.slice(0,2)*100+ +x.slice(3,5);if(!w.dates.some(x=>{const[a,b]=x.split("..");return inside(d,n(a),n(b??a));}))no.push(`nur am ${w.dates.map(x=>x.split("..").map(y=>`${+y.slice(3,5)}.${+y.slice(0,2)}.`).join(" bis ")).join(", ")}`);}return no;}
return{File,Run,paint,why,hours,trial,easter,easterDay};})();
