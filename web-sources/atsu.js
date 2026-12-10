/* Atsumaru: public search index and read metadata; no login or unlocking. */
globalThis.__tsuyoushi={create(host,meta){
 const base=new URL(meta.baseUrl).origin;
 if(base!=="https://atsu.moe")throw Error("Invalid Atsumaru origin");
 let last=0,blockedUntil=0;
 const validId=x=>typeof x==="string"&&/^[a-zA-Z0-9_-]{1,80}$/.test(x);
 const ident=x=>{if(!validId(x))throw Error("Invalid ID");return x;};
 async function get(path,params){
  if(Date.now()<blockedUntil)throw Error("Atsumaru rate limited; try later");
  const wait=350-(Date.now()-last);if(wait>0)await new Promise(r=>setTimeout(r,wait));
  const u=new URL(path,base);for(const [k,v] of Object.entries(params||{}))u.searchParams.set(k,String(v));
  last=Date.now();const r=await host.fetch(u.href,{method:"GET",headers:{Accept:"application/json"}});
  if(r.status===429){blockedUntil=Date.now()+60000;throw Error("Atsumaru HTTP 429; wait a minute");}
  if(r.status!==200)throw Error("Atsumaru HTTP "+r.status);
  if(new URL(r.url).origin!==base)throw Error("Unexpected Atsumaru origin");
  return JSON.parse(new TextDecoder().decode(r.body));
 }
 async function catalogue(p,mode,q){
  const size=20;
  const j=await get("/collections/manga/documents/search",{
   q:mode==="search"&&q?q:"*",query_by:"title,otherNames",
   filter_by:"isAdult:=false && mbContentRating:=Safe && hidden:=false && medium:=Comic",
   sort_by:mode==="search"?"_text_match:desc,views:desc":mode==="latest"?"dateAdded:desc":"views:desc",
   per_page:size,page:p
  });
  if(!Array.isArray(j.hits)||!Number.isFinite(j.found)||j.found<0)throw Error("Unexpected search response");
  const seen=new Set(),mangas=[];
  for(const hit of j.hits){
   const x=hit?.document;
   if(!x||x.isAdult!==false||x.hidden!==false||x.mbContentRating!=="Safe"||x.medium!=="Comic"||
      !(x.chapterCount>0)||!validId(x.id)||typeof x.title!=="string"||!x.title.trim()||seen.has(x.id))continue;
   seen.add(x.id);
   mangas.push({title:x.title,url:x.id,cover:typeof x.poster==="string"&&/^\/static\/posters\/[a-zA-Z0-9_.-]+\.(?:jpg|jpeg|png|webp|avif)$/i.test(x.poster)?"https://cdn.atsu.moe"+x.poster:""});
  }
  return {mangas,hasNextPage:j.hits.length>0&&p*size<j.found};
 }
 async function chapters(m){
  const id=ident(m.url),d=await get("/api/manga/page",{id}),info=d.mangaPage;
  if(!info||info.id!==id||info.isAdult!==false||info.medium!=="Comic")throw Error("Safe comic unavailable");
  const groups=new Map((Array.isArray(info.scanlators)?info.scanlators:[]).filter(x=>x&&validId(x.id)&&typeof x.name==="string").map(x=>[x.id,x.name]));
  const j=await get("/api/manga/allChapters",{mangaId:id});
  if(!Array.isArray(j.chapters))throw Error("Unexpected chapter response");
  const locked=new Set((Array.isArray(info.lockedChapters)?info.lockedChapters:[]).map(x=>x?.id));
  const seen=new Set();
  const available=j.chapters.filter(x=>{
   if(!x||!validId(x.id)||!(x.pageCount>0)||locked.has(x.id)||seen.has(x.id))return false;
   seen.add(x.id);return true;
  });
  const chapters=available.slice(0,10000).map(x=>({
   name:typeof x.title==="string"&&x.title.trim()?x.title:("Chapter "+(x.number??"?")),url:id+"/"+ident(x.id),credit:groups.get(x.scanlationMangaId)||""
  }));
  const summary=typeof info.synopsis==="string"?info.synopsis.replace(/<[^>]*>/g," ").replace(/\s+/g," ").trim().slice(0,500):"";
  return {chapters,summary,more:chapters.length<available.length};
 }
 async function pages(ch){
  const parts=ch.url.split("/");if(parts.length!==2)throw Error("Invalid chapter reference");
  const [m,c]=parts;
  const j=await get("/api/read/chapter",{mangaId:ident(m),chapterId:ident(c)});
  const a=j.readChapter;
  if(!a||a.id!==c||!Array.isArray(a.pages)||!a.pages.length||a.pages.length>1000)throw Error("Unavailable chapter pages");
  // Use explicit page numbers if the service provides a complete,
  // unique sequence. Otherwise retain the response order.
  const numbers=a.pages.map(p=>p?.number);
  const ordered=numbers.every(n=>Number.isSafeInteger(n)&&n>=0)&&
    new Set(numbers).size===numbers.length&&Math.max(...numbers)-Math.min(...numbers)===numbers.length-1
    ?[...a.pages].sort((a,b)=>a.number-b.number):a.pages;
  return ordered.map(p=>{
   let path=p?.image;
   if(typeof path!=="string")throw Error("Invalid page URL");
   if(path.startsWith("https://cdn.atsu.moe/static/"))path=path.slice("https://cdn.atsu.moe/static/".length);
   else if(path.startsWith("/static/"))path=path.slice(8);
   if(!/^pages\/[a-zA-Z0-9_/-]+\.(?:avif|webp|jpe?g|png)$/i.test(path))throw Error("Unsupported public image format");
   return {imageUrl:"https://cdn.atsu.moe/static/"+path};
  });
 }
 return {getPopularManga:p=>catalogue(p,"popular",""),getLatestUpdates:p=>catalogue(p,"latest",""),getSearchManga:(p,q)=>catalogue(p,"search",q),getFilterList:()=>[],fetchMangaUpdate:chapters,getPageList:pages,
 async getImage(p){const r=await host.fetch(p.imageUrl,{method:"GET",headers:{}});return {isSuccessful:r.status===200,code:r.status,bytes:()=>r.body};}};
}};
