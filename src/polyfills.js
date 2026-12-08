globalThis.TextEncoder=class {encode(s=""){return Uint8Array.from(unescape(encodeURIComponent(String(s))),c=>c.charCodeAt(0));}};
globalThis.TextDecoder=class {constructor(label="utf-8"){if(!/^utf-?8$/i.test(label))throw Error("unsupported encoding");}decode(b=new Uint8Array()){return decodeURIComponent(Array.from(b,c=>"%"+c.toString(16).padStart(2,"0")).join(""));}};
globalThis.Headers=class {
 constructor(init={}){this.m=new Map();for(const [k,v] of (init[Symbol.iterator]?init:Object.entries(init)))this.append(k,v);}
 append(k,v){k=String(k).toLowerCase();this.m.set(k,this.m.has(k)?this.m.get(k)+", "+v:String(v));}
 set(k,v){this.m.set(String(k).toLowerCase(),String(v));}
 get(k){return this.m.get(String(k).toLowerCase())??null;}
 has(k){return this.m.has(String(k).toLowerCase());}
 delete(k){this.m.delete(String(k).toLowerCase());}
 entries(){return this.m.entries();} keys(){return this.m.keys();} values(){return this.m.values();}
 [Symbol.iterator](){return this.entries();} forEach(fn,self){for(const [k,v] of this.m)fn.call(self,v,k,this);}
};
// Initial compatibility shim: English names and UTC only. Reject unknown locales
// and zones rather than silently misinterpreting chapter dates.
globalThis.Intl={DateTimeFormat:class {
 constructor(locale="en",opts={}){if(!/^en(?:-|$)/i.test(locale)|| (opts.timeZone&&opts.timeZone!=="UTC"))throw RangeError("unsupported locale or time zone");this.opts=opts;}
 formatToParts(date){
  const o=this.opts, d=new Date(date), parts=[];
  const months="January February March April May June July August September October November December".split(" ");
  const days="Sunday Monday Tuesday Wednesday Thursday Friday Saturday".split(" ");
  for(const [type,val] of [["year",d.getUTCFullYear()],["month",o.month==="long"?months[d.getUTCMonth()]:o.month==="short"?months[d.getUTCMonth()].slice(0,3):d.getUTCMonth()+1],["weekday",o.weekday==="short"?days[d.getUTCDay()].slice(0,3):days[d.getUTCDay()]],["day",d.getUTCDate()],["hour",d.getUTCHours()],["minute",d.getUTCMinutes()],["second",d.getUTCSeconds()]])if(o[type])parts.push({type,value:String(val)});
  return parts;
 }
 format(d){return this.formatToParts(d).map(p=>p.value).join(" ");}
}};
if(typeof __decode==="function")globalThis.TextDecoder=class {constructor(label="utf-8"){if(!/^utf-?8$/i.test(label))throw Error("unsupported encoding");}decode(b=new Uint8Array()){return __decode(b);}};
if(typeof __encode==="function")globalThis.TextEncoder=class {encode(s=""){return __encode(String(s));}};
