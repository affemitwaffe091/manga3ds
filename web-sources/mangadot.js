/* MangaDot public server-rendered loader data. Never evaluate remote JS.
 * Decode only ordinary JSON references; unknown encodings fail closed. */
globalThis.__tsuyoushi={create(host,meta){
 const base=new URL(meta.baseUrl).origin;
 if(base!=="https://mangadot.net")throw Error("Invalid MangaDot origin");
 const validId=x=>/^[1-9][0-9]{0,11}$/.test(String(x));
 const id=x=>{if(!validId(x))throw Error("Invalid ID");return String(x);};
 let last=0,blockedUntil=0;
 async function request(path,params,accept){
  if(Date.now()<blockedUntil)throw Error("MangaDot rate limited; try later");
  const wait=350-(Date.now()-last);if(wait>0)await new Promise(r=>setTimeout(r,wait));
  const u=new URL(path,base);for(const [k,v] of Object.entries(params||{}))u.searchParams.set(k,String(v));
  last=Date.now();
  const r=await host.fetch(u.href,{method:"GET",headers:{Accept:accept}});
  if(r.headers["cf-mitigated"]==="challenge")throw Error("MangaDot browser challenge");
  if(r.status===429){blockedUntil=Date.now()+60000;throw Error("MangaDot HTTP 429; wait a minute");}
  if(r.status!==200)throw Error("MangaDot HTTP "+r.status);
  if(new URL(r.url).origin!==base)throw Error("Unexpected MangaDot origin");
  return r;
 }
 async function data(path,params,route){
  const r=await request(path,params,"text/html");
  const html=new TextDecoder().decode(r.body);
  const m=/streamController\.enqueue\(("(?:\\.|[^"\\])*")\)/.exec(html);
  if(!m)throw Error("MangaDot loader missing");
  const a=JSON.parse(JSON.parse(m[1]));
  if(!Array.isArray(a)||a.length>80000)throw Error("Loader limit");
  let nodes=0;
  function val(i,depth=0){
   if(++nodes>150000||depth>32||!Number.isInteger(i)||i>=a.length)throw Error("Loader reference limit");
   if(i===-5||i===-7)return null;if(i<0)throw Error("Unsupported loader value");
   const v=a[i];
   if(Array.isArray(v))return v.map(x=>val(x,depth+1));
   if(v&&typeof v==="object"){const o=Object.create(null);for(const [k,x] of Object.entries(v)){
    if(!/^_[0-9]+$/.test(k))throw Error("Unsupported loader key");
    const name=a[Number(k.slice(1))];if(typeof name!=="string")throw Error("Invalid loader key");
    o[name]=val(x,depth+1);
   }return o;}
   return v;
  }
  function ref(i,key,optional=false){const v=a[i];if(!v||typeof v!=="object"||Array.isArray(v))throw Error("Loader shape");const k=Object.keys(v).find(k=>/^_[0-9]+$/.test(k)&&a[Number(k.slice(1))]===key);if(k===undefined){if(optional)return null;throw Error("Missing loader field "+key);}return v[k];}
  const i=ref(ref(0,"loaderData"),route);
  return {field(k,optional=false){const n=ref(i,k,optional);return n===null?null:val(n);}};
 }
 let cursors=Object.create(null);
 async function catalogue(page,mode,q){
  const key=JSON.stringify([mode,q]);
  const params={content_rating:"safe",lang:"en",sortOrder:"desc",limit:28};
  if(mode==="search"){params.search=q;params.sortBy="relevance";}
  else params.sortBy=mode==="popular"?"views":"latest";
  if(page>1){
   if(!cursors[key+":"+page])return {mangas:[],hasNextPage:false};
   params.cursor=cursors[key+":"+page];
  }
  // The website's public catalogue API supports cursor pagination. The
  // HTML search route is only a first-page fallback, since it ignores cursors.
  let p,api=true;
  try{
   const r=await request("/api/search",params,"application/json");
   if(!/^application\/json\b/i.test(r.headers["content-type"]||""))throw Error("Unexpected catalogue response");
   p=JSON.parse(new TextDecoder().decode(r.body));
   if(!p||!Array.isArray(p.manga_list))throw Error("Invalid catalogue response");
  }catch(error){
   if(page>1||/HTTP (?:401|403|429|451)|browser challenge|rate limited|cancelled/i.test(String(error)))throw error;
   const d=await data("/search",params,"pages/SearchPage");p=d.field("payload");api=false;
  }
  if(!Array.isArray(p.manga_list))throw Error("Invalid MangaDot catalogue");
  // Validate rows before replacing cursor state, retaining the current
  // navigation chain if a refresh or a new search fails.
  const mangas=p.manga_list.filter(x=>x?.content_rating==="safe"&&!x.is_adult&&validId(x.id)&&typeof x.title==="string"&&x.title.trim()).map(x=>({title:x.title,url:id(x.id),cover:typeof x.photo==="string"&&/^\/uploads\/[a-zA-Z0-9_./-]+\.(?:jpg|jpeg|png|webp|avif)$/i.test(x.photo)?base+x.photo:""}));
  if(page===1)cursors=Object.create(null);
  else for(const entry of Object.keys(cursors)){
   if(entry.startsWith(key+":")&&Number(entry.slice(key.length+1))>page)delete cursors[entry];
  }
  const next=p.pagination?.next_cursor;
  if(api&&typeof next==="string"&&next.length>0&&next.length<=4096&&!Object.values(cursors).includes(next))cursors[key+":"+(page+1)]=next;
  else delete cursors[key+":"+(page+1)];
  return {mangas,hasNextPage:!!cursors[key+":"+(page+1)]};
 }
 function chapterRows(rows){
  const seen=new Set(), chapters=[];
  for(const row of rows){
   if(row?.language!=="en"||row.source!=="user"||!Number.isInteger(row.page_count)||row.page_count<1||row.page_count>1000||
      !validId(row.id)||seen.has(id(row.id)))continue;
   seen.add(id(row.id));
   const groups=Array.isArray(row.groups)?row.groups.map(g=>g?.name).filter(Boolean):[];
   chapters.push({
    name:("Ch. "+row.chapter_number+" "+(row.chapter_title||"")).trim(),
    url:id(row.id),
    credit:groups.join(", ")||row.group_name||row.scanlator_name||"",
   });
  }
  return chapters;
 }
 async function chapters(m){
  const path="/manga/"+id(m.url);
  const d=await data(path,{},"pages/MangaDetailPage");
  const info=d.field("mangaData"),head=d.field("chapterHead");
  if(info.manga?.content_rating!=="safe"||info.manga?.is_adult)throw Error("Title not safe-rated");
  if(!Array.isArray(head.rows))throw Error("Chapter preview unavailable");
  const summary=typeof info.manga.description==="string"?info.manga.description.replace(/<[^>]*>/g," ").replace(/\s+/g," ").trim().slice(0,500):"";
  if(head.complete===true)return {chapters:chapterRows(head.rows),summary};

  // The public English chapter endpoint returns the whole upload list.
  // Keep the already loaded preview if the separate metadata request fails.
  try{
   const r=await request("/api"+path+"/chapters/list",{lang:"en"},"application/json");
   if(!/^application\/json\b/i.test(r.headers["content-type"]||""))throw Error("Unexpected chapter response");
   const rows=JSON.parse(new TextDecoder().decode(r.body));
   if(!Array.isArray(rows)||(!rows.length&&chapterRows(head.rows).length))throw Error("Invalid chapter list");
   const result=chapterRows(rows);
   return {chapters:result.slice(0,10000),more:result.length>10000,summary};
  }catch(error){
   if(/cancelled/i.test(String(error)))throw error;
   return {chapters:chapterRows(head.rows),more:true,summary};
  }
 }
 async function pages(ch){
  const d=await data("/chapter/"+id(ch.url),{source:"user"},"pages/ChapterReaderPage");
  /* Do not bypass signed delivery or follow external publisher chapters. */
  if(d.field("signing",true))throw Error("Signed reader delivery unsupported");
  const a=d.field("chapter");
  if(!a||a.source!=="user"||String(a.chapter?.id)!==id(ch.url)||
     a.manga?.content_rating!=="safe"||a.manga?.is_adult||
     !Array.isArray(a.images)||!a.images.length||a.images.length>1000||
     a.images.length!==a.chapter?.page_count)throw Error("Incomplete or unsafe chapter data");
  return a.images.map(x=>{
   if(typeof x?.url!=="string"||!/^\/chapters\/[a-zA-Z0-9_/-]+\.(?:webp|jpe?g|png|avif)$/i.test(x.url))throw Error("Unsupported page URL");
   return {imageUrl:base+x.url};
  });
 }
 return {getPopularManga:p=>catalogue(p,"popular",""),getLatestUpdates:p=>catalogue(p,"latest",""),getSearchManga:(p,q)=>catalogue(p,"search",q),getFilterList:()=>[],fetchMangaUpdate:chapters,getPageList:pages,
 async getImage(p){
  if(Date.now()<blockedUntil)throw Error("MangaDot rate limited; try later");
  const u=new URL(p.imageUrl);
  if(u.origin!==base||u.username||u.password||u.search||u.hash||
     !/^\/chapters\/[a-zA-Z0-9_/-]+\.(?:webp|jpe?g|png|avif)$/i.test(u.pathname))throw Error("Invalid public MangaDot image");
  const r=await host.fetch(u.href,{method:"GET",headers:{Accept:"image/*"}});
  if(new URL(r.url).origin!==base)throw Error("Unexpected MangaDot image server");
  if(r.headers["cf-mitigated"]==="challenge")throw Error("MangaDot browser challenge");
  if(r.status===429){blockedUntil=Date.now()+60000;throw Error("MangaDot HTTP 429; wait a minute");}
  return {isSuccessful:r.status===200,code:r.status,bytes:()=>r.body};
 }};
}};
