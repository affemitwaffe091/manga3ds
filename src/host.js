(function(){
 const prefs=new Map(),timers=new Map();let seq=0,source,mangas=[],chapters=[],pages=[];
 globalThis.setTimeout=(fn,ms=0,...args)=>{if(typeof fn!=="function"||timers.size>=32)throw Error("timer limit");const id=++seq;timers.set(id,{fn,args,due:__now()+Math.max(0,Math.min(15000,Number(ms)||0))});return id;};
 globalThis.clearTimeout=id=>timers.delete(id);
 globalThis.__discardTimers=()=>timers.clear();
 globalThis.__stepTimers=()=>{let id=0,first;for(const [k,v] of timers)if(!first||v.due<first.due){id=k;first=v;}if(!first)return -1;let wait=first.due-__now();if(wait>0)return wait;timers.delete(id);first.fn(...first.args);return 0;};
 const host={load:mangaLoad,userAgent:"Manga3DS/0.0.2",prefs:{get:k=>prefs.get(k),set:(k,v)=>prefs.set(k,v)},async fetch(url,init){
 if(typeof __trace==="function")__trace("host.fetch entered");const b=init.body===undefined?undefined:typeof init.body==="string"?new TextEncoder().encode(init.body):init.body;
 return __nativeFetch(String(url),String(init.method||"GET"),init.headers||{},b);
 }};
 function at(a,i){if(!Number.isInteger(i)||i<0||i>=a.length)throw Error("selection out of range");return a[i];}
 globalThis.__openSource=meta=>{source=__tsuyoushi.create(host,meta);return true;};
 globalThis.__catalog=async(mode,page,query)=>{
 const result=mode==="search"?await source.getSearchManga(page,query,source.getFilterList()):mode==="latest"?await source.getLatestUpdates(page):await source.getPopularManga(page);
 const next=result.mangas.slice(0,200);
 const serialized=JSON.stringify({items:next.map(x=>({name:String(x.title||"Untitled"),url:String(x.url||""),cover:typeof x.cover==="string"?x.cover.slice(0,1024):""})),more:!!result.hasNextPage});
 mangas=next;chapters=[];pages=[];return serialized;
 };
 globalThis.__chapters=async i=>{const result=await source.fetchMangaUpdate(at(mangas,i),[],true,true);chapters=result.chapters.slice(0,10000);pages=[];return JSON.stringify({items:chapters.map(x=>({name:String(x.name||"Chapter"),url:String(x.url||""),credit:String(x.credit||"").slice(0,512)})),more:!!result.more||result.chapters.length>chapters.length,summary:typeof result.summary==="string"?result.summary.slice(0,500):undefined,notice:typeof result.notice==="string"?result.notice.slice(0,120):undefined});};
 globalThis.__pages=async i=>{pages=(await source.getPageList(at(chapters,i))).slice(0,1000);return JSON.stringify({items:pages.map((x,i)=>({name:"Page "+(i+1),url:String(x.imageUrl||x.url||"")}))});};
 globalThis.__image=async i=>{let p=at(pages,i);if(!p.imageUrl&&p.url)p={...p,imageUrl:await source.getImageUrl(p)};const r=await source.getImage(p);if(!r.isSuccessful)throw Error("image HTTP "+r.code);return r.bytes();};
 globalThis.__imageFallback=async i=>{
  if(typeof source.getFallbackImage!=="function")return null;
  const r=await source.getFallbackImage(at(pages,i));
  if(!r)return null;
  if(!r.isSuccessful)throw Error("data saver image HTTP "+r.code);
  return r.bytes();
 };
})();
