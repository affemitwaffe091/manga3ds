/* Atsumaru: public search index and read metadata; no login or unlocking. */
globalThis.__tsuyoushi={create(host,meta){
 const base=new URL(meta.baseUrl).origin;
 if(base!=="https://atsu.moe")throw Error("Invalid Atsumaru origin");
 let last=0;
 const ident=x=>{if(typeof x!=="string"||!/^[a-zA-Z0-9_-]{1,80}$/.test(x))throw Error("Invalid ID");return x;};
 async function get(path,params){
  const wait=350-(Date.now()-last);if(wait>0)await new Promise(r=>setTimeout(r,wait));
  const u=new URL(path,base);for(const [k,v] of Object.entries(params||{}))u.searchParams.set(k,String(v));
  last=Date.now();const r=await host.fetch(u.href,{method:"GET",headers:{Accept:"application/json"}});
  if(r.status!==200)throw Error("Atsumaru HTTP "+r.status);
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
  if(!Array.isArray(j.hits))throw Error("Unexpected search response");
  return {mangas:j.hits.map(x=>x.document).filter(x=>x&&!x.isAdult&&!x.hidden&&x.mbContentRating==="Safe"&&x.medium==="Comic"&&x.chapterCount>0).map(x=>({title:x.title,url:ident(x.id),cover:typeof x.poster==="string"&&/^\/static\/posters\/[a-zA-Z0-9_.-]+\.(?:jpg|jpeg|png|webp)$/i.test(x.poster)?"https://cdn.atsu.moe"+x.poster:""})),hasNextPage:p*size<j.found};
 }
 async function chapters(m){
  const id=ident(m.url),d=await get("/api/manga/page",{id}),info=d.mangaPage;
  if(!info||info.id!==id||info.isAdult||info.medium!=="Comic")throw Error("Safe comic unavailable");
  const groups=new Map((info.scanlators||[]).map(x=>[x.id,x.name]));
  const j=await get("/api/manga/allChapters",{mangaId:id});
  if(!Array.isArray(j.chapters))throw Error("Unexpected chapter response");
  const locked=new Set((info.lockedChapters||[]).map(x=>x.id));
  const available=j.chapters.filter(x=>x.pageCount>0&&!locked.has(x.id));
  const chapters=available.slice(0,1000).map(x=>({
   name:x.title||("Chapter "+x.number),url:id+"/"+ident(x.id),credit:groups.get(x.scanlationMangaId)||""
  }));
  return {chapters,more:chapters.length<available.length};
 }
 async function pages(ch){
  const [m,c]=ch.url.split("/");
  const j=await get("/api/read/chapter",{mangaId:ident(m),chapterId:ident(c)});
  const a=j.readChapter;
  if(!a||a.id!==c||!Array.isArray(a.pages)||!a.pages.length||a.pages.length>1000)throw Error("Unavailable chapter pages");
  return a.pages.map(p=>{
   let path=p.image;
   if(typeof path!=="string")throw Error("Invalid page URL");
   if(path.startsWith("https://cdn.atsu.moe/static/"))path=path.slice("https://cdn.atsu.moe/static/".length);
   else if(path.startsWith("/static/"))path=path.slice(8);
   if(!/^pages\/[a-zA-Z0-9_/-]+\.(?:webp|jpe?g|png)$/i.test(path))throw Error("Unsupported public image format");
   return {imageUrl:"https://cdn.atsu.moe/static/"+path};
  });
 }
 return {getPopularManga:p=>catalogue(p,"popular",""),getLatestUpdates:p=>catalogue(p,"latest",""),getSearchManga:(p,q)=>catalogue(p,"search",q),getFilterList:()=>[],fetchMangaUpdate:chapters,getPageList:pages,
 async getImage(p){const r=await host.fetch(p.imageUrl,{method:"GET",headers:{}});return {isSuccessful:r.status===200,code:r.status,bytes:()=>r.body};}};
}};
