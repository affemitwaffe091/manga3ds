/* Comix public initial-data catalogue. Secure reader API not implemented. */
globalThis.__tsuyoushi={create(host,meta){
 const base=new URL(meta.baseUrl).origin;if(base!=="https://comix.li")throw Error("Invalid Comix origin");
 let cached=null;
 async function home(){
  if(cached)return cached;
  const r=await host.fetch(base+"/",{method:"GET",headers:{Accept:"text/html"}});
  if(r.status!==200)throw Error("Comix HTTP "+r.status);
  const html=new TextDecoder().decode(r.body),m=/<script\b[^>]*\bid="initial-data"[^>]*>([\s\S]*?)<\/script>/.exec(html);
  if(!m)throw Error("Comix public catalogue unavailable");
  cached=JSON.parse(m[1]).queries;if(!cached||typeof cached!=="object")throw Error("Invalid Comix catalogue");return cached;
 }
 async function catalogue(page,mode,q){
  if(page>1)return {mangas:[],hasNextPage:false};
  const all=await home(),rows=[],seen=new Set();
  for(const [key,data] of Object.entries(all)){
   const k=JSON.parse(key);
   if(k[0]!=="manga")continue;
   if(mode==="popular"&&(k[1]!=="top"||k[2]?.type!=="trending"))continue;
   if(mode==="latest"&&(k[1]!=="list"||k[2]?.order?.chapter_updated_at!=="desc"))continue;
   for(const x of Array.isArray(data)?data:(data?.items||[])){
    if(x.contentRating!=="safe"||!x.hasChapters||typeof x.title!=="string"||!/^\/title\/[a-zA-Z0-9_-]+$/.test(x.url)||seen.has(x.url))continue;
    if(mode==="search"&&!([x.title,...(x.altTitles||[])].some(t=>typeof t==="string"&&t.toLowerCase().includes(q.toLowerCase()))))continue;
    seen.add(x.url);rows.push({title:x.title,url:x.url});
   }
  }
  return {mangas:rows,hasNextPage:false};
 }
 return {getPopularManga:p=>catalogue(p,"popular",""),getLatestUpdates:p=>catalogue(p,"latest",""),getSearchManga:(p,q)=>catalogue(p,"search",q),getFilterList:()=>[],
 fetchMangaUpdate:()=>{throw Error("Comix: catalogue preview only");},getPageList:()=>{throw Error("Comix reader not implemented");},getImage:()=>{throw Error("Comix reader not implemented");}};
}};
