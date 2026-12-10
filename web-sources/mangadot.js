/* MangaDot public server-rendered loader data. Never evaluate remote JS.
 * Decode only ordinary JSON references; unknown encodings fail closed. */
globalThis.__tsuyoushi={create(host,meta){
 const base=new URL(meta.baseUrl).origin;
 if(base!=="https://mangadot.net")throw Error("Invalid MangaDot origin");
 const id=x=>{if(!/^[1-9][0-9]{0,11}$/.test(String(x)))throw Error("Invalid ID");return String(x);};
 let last=0;
 async function data(path,params,route){
  const wait=350-(Date.now()-last);if(wait>0)await new Promise(r=>setTimeout(r,wait));
  const u=new URL(path,base);for(const [k,v] of Object.entries(params||{}))u.searchParams.set(k,String(v));
  last=Date.now();const r=await host.fetch(u.href,{method:"GET",headers:{Accept:"text/html"}});
  if(r.status!==200)throw Error("MangaDot HTTP "+r.status);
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
  function ref(i,key){const v=a[i];if(!v||typeof v!=="object"||Array.isArray(v))throw Error("Loader shape");const k=Object.keys(v).find(k=>/^_[0-9]+$/.test(k)&&a[Number(k.slice(1))]===key);if(k===undefined)throw Error("Missing loader field "+key);return v[k];}
  const i=ref(ref(0,"loaderData"),route);
  return {field:k=>val(ref(i,k))};
 }
 let cursors=Object.create(null);
 async function catalogue(page,mode,q){
  const key=mode+"|"+q;if(page===1)cursors=Object.create(null);
  const params={content_rating:"safe",page,lang:"en"};
  if(mode==="search")params.search=q;else params.sort=mode==="popular"?"views":"latest";
  if(page>1&&cursors[key+page])params.cursor=cursors[key+page];
  const d=await data("/search",params,"pages/SearchPage"),p=d.field("payload");
  if(!Array.isArray(p.manga_list))throw Error("Invalid MangaDot catalogue");
  if(p.pagination?.next_cursor)cursors[key+(page+1)]=p.pagination.next_cursor;
  return {mangas:p.manga_list.filter(x=>x.content_rating==="safe"&&!x.is_adult).map(x=>({title:x.title,url:id(x.id)})),hasNextPage:!!p.pagination?.next_cursor};
 }
 async function chapters(m){
  const d=await data("/manga/"+id(m.url),{},"pages/MangaDetailPage");
  const info=d.field("mangaData"),head=d.field("chapterHead");
  if(info.manga?.content_rating!=="safe"||info.manga?.is_adult)throw Error("Title not safe-rated");
  if(!Array.isArray(head.rows))throw Error("Chapter preview unavailable");
  return {chapters:head.rows.filter(x=>x.language==="en"&&x.source==="user"&&x.page_count>0).map(x=>({name:"Ch. "+x.chapter_number+" "+(x.chapter_title||""),url:id(x.id),credit:(x.groups||[]).map(g=>g.name).join(", ")||x.group_name||""})),more:!head.complete};
 }
 async function pages(ch){
  const d=await data("/chapter/"+id(ch.url),{source:"user"},"pages/ChapterReaderPage");
  /* Do not bypass signed delivery or follow external publisher chapters. */
  if(d.field("signing"))throw Error("Signed reader delivery unsupported");
  const a=d.field("chapter");
  if(!a||!Array.isArray(a.images)||a.images.length!==a.chapter?.page_count)throw Error("Incomplete chapter data");
  return a.images.map(x=>{
   if(typeof x.url!=="string"||!/^\/chapters\/[a-zA-Z0-9_/-]+\.(?:webp|jpe?g|png)$/i.test(x.url))throw Error("Unsupported page URL");
   return {imageUrl:base+x.url};
  });
 }
 return {getPopularManga:p=>catalogue(p,"popular",""),getLatestUpdates:p=>catalogue(p,"latest",""),getSearchManga:(p,q)=>catalogue(p,"search",q),getFilterList:()=>[],fetchMangaUpdate:chapters,getPageList:pages,
 async getImage(p){const r=await host.fetch(p.imageUrl,{method:"GET",headers:{}});return {isSuccessful:r.status===200,code:r.status,bytes:()=>r.body};}};
}};
