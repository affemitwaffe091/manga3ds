/* Native web adapter ABI 1. Uses the documented MangaDex API, not APK code. */
globalThis.__tsuyoushi={create(host,meta){
 const base=new URL(meta.baseUrl).origin,lang=meta.lang||"en";
 if(base!=="https://api.mangadex.org")throw Error("MangaDex API origin mismatch");
 const uuid=x=>{if(typeof x!=="string"||!/^[a-f0-9-]{36}$/i.test(x))throw Error("Invalid MangaDex ID");return x;};
 const pageName=file=>typeof file==="string"&&file.length>0&&file.length<=256&&
  !file.includes("/")&&!file.includes("\\")&&file!=="."&&file!=="..";
 let last=0,blockedUntil=0,lastSaverPage;
 async function get(path,params){
  if(Date.now()<blockedUntil)throw Error("MangaDex rate limited; try later");
  const wait=300-(Date.now()-last);if(wait>0)await new Promise(r=>setTimeout(r,wait));
  const u=new URL(path,base);
  for(const [k,v] of params||[])u.searchParams.append(k,String(v));
  last=Date.now();
  const r=await host.fetch(u.href,{method:"GET",headers:{Accept:"application/json"}});
  if(r.status===429){blockedUntil=Date.now()+60000;throw Error("MangaDex HTTP 429; wait a minute");}
  if(r.status!==200)throw Error("MangaDex HTTP "+r.status);
  const j=JSON.parse(new TextDecoder().decode(r.body));
  if(j.result!=="ok")throw Error("MangaDex API error");return j;
 }
 const safe=[["contentRating[]","safe"],["availableTranslatedLanguage[]",lang],["hasAvailableChapters","true"]];
 async function list(page,mode,q){
  const limit=30,offset=(page-1)*limit;
  if(offset<0||offset>=10000)return {mangas:[],hasNextPage:false};
  const params=[...safe,["limit",limit],["offset",offset],["includes[]","cover_art"]];
  if(mode==="search")params.push(["title",q]);
  else params.push([mode==="latest"?"order[latestUploadedChapter]":"order[followedCount]","desc"]);
  const j=await get("/manga",params);
  return {mangas:j.data.map(x=>({title:x.attributes.title[lang]||x.attributes.title.en||Object.values(x.attributes.title)[0]||"Untitled",url:uuid(x.id),cover:(()=>{const f=x.relationships?.find(r=>r.type==="cover_art")?.attributes?.fileName;return typeof f==="string"&&/^[a-zA-Z0-9._-]+$/.test(f)?"https://uploads.mangadex.org/covers/"+uuid(x.id)+"/"+f+".256.jpg":"";})()})),hasNextPage:offset+limit<Math.min(j.total,10000)};
 }
 async function chapters(manga){
  let all=[],offset=0,total=0;const seen=new Set();
  do{
   const j=await get("/manga/"+uuid(manga.url)+"/feed",[["translatedLanguage[]",lang],["limit",100],["offset",offset],["order[chapter]","desc"],["includes[]","scanlation_group"]]);
   if(!Array.isArray(j.data)||!Number.isFinite(j.total)||j.total<0)throw Error("Invalid chapter feed");
   total=j.total;
   for(const x of j.data){
    const a=x.attributes;if(!a||a.externalUrl||!a.pages||seen.has(x.id))continue;
    seen.add(uuid(x.id));
    const groups=x.relationships.filter(y=>y.type==="scanlation_group").map(y=>y.attributes?.name||"Unknown group");
    const credit=groups.join(", ")||"Uploader (no group)";
    all.push({url:uuid(x.id),name:"Ch. "+(a.chapter??"?")+" "+(a.title||""),credit});
   }
   offset+=j.data.length;if(!j.data.length||offset>=j.total)break;
  }while(offset<1000);
  return {chapters:all,more:offset<total};
 }
 return {
  getPopularManga:p=>list(p,"popular",""),getLatestUpdates:p=>list(p,"latest",""),getFilterList:()=>[],
  getSearchManga:(p,q)=>list(p,"search",q),fetchMangaUpdate:chapters,
  async getPageList(ch){
   const j=await get("/at-home/server/"+uuid(ch.url),[["forcePort443","true"]]);
   const server=new URL(j.baseUrl);
   if(server.protocol!=="https:"||server.port||server.search||server.hash||
      !j.chapter||!/^[0-9a-f]{32}$/i.test(j.chapter.hash))throw Error("Invalid chapter server");
   const {hash,data,dataSaver}=j.chapter;
   if(!Array.isArray(data)||!data.length||data.length>1000||!data.every(pageName))throw Error("Invalid chapter pages");
   const root=server.href.replace(/\/+$/,"");
   const saver=Array.isArray(dataSaver)&&dataSaver.length===data.length&&dataSaver.every(pageName);
   return data.map((file,i)=>({
    imageUrl:root+"/data/"+hash+"/"+encodeURIComponent(file),
    saverUrl:saver?root+"/data-saver/"+hash+"/"+encodeURIComponent(dataSaver[i]):undefined,
   }));
  },
  async getImage(p){
   // Standard single HTTPS GET, do not split requests against the volunteer CDN.
   const options={method:"GET",headers:{}};
   let r;lastSaverPage=undefined;
   try{r=await host.fetch(p.imageUrl,options);}
   catch(error){
    if(error.name!=="ResponseLimitError"||!p.saverUrl)throw error;
    lastSaverPage=p;
    r=await host.fetch(p.saverUrl,options);
   }
   return {isSuccessful:r.status===200,code:r.status,bytes:()=>r.body};
  },
  async getFallbackImage(p){
   // Do not fetch the same lower-resolution variant twice after a size fallback.
   if(!p.saverUrl||lastSaverPage===p)return null;
   lastSaverPage=p;
   const r=await host.fetch(p.saverUrl,{method:"GET",headers:{}});
   return {isSuccessful:r.status===200,code:r.status,bytes:()=>r.body};
  }
 };
}};
