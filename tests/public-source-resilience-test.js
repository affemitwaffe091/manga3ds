const assert=require("node:assert/strict");
const encoder=new TextEncoder();
let now=100000;
Date.now=()=>now;
global.setTimeout=(fn,ms)=>{now+=ms;fn();};
function adapter(id,baseUrl,fetch){
 require("../web-sources/"+id+".js");
 return globalThis.__tsuyoushi.create({fetch},{baseUrl});
}
function reply(url,data,status=200,html=false){
 return {status,url,headers:{"content-type":html?"text/html":"application/json"},body:encoder.encode(html?'<script id="initial-data">'+JSON.stringify(data)+'</script>':JSON.stringify(data))};
}
async function atsu(){
 const base="https://atsu.moe";
 const safe={id:"one",title:"One",isAdult:false,hidden:false,mbContentRating:"Safe",medium:"Comic",chapterCount:3};
 let calls=0;
 const source=adapter("atsu",base,async url=>{
  calls++;const u=new URL(url);
  if(u.pathname.endsWith("/search")){
   if(u.searchParams.get("q")==="limit")return reply(url,{},429);
   return reply(url,{found:40,hits:[null,{document:safe},{document:safe},{document:{...safe,id:"bad/id"}},{document:{...safe,id:"unknown",isAdult:undefined}}]});
  }
  if(u.pathname.endsWith("/page"))return reply(url,{mangaPage:{id:"one",isAdult:false,medium:"Comic",synopsis:"<p>Example summary</p>",scanlators:[null,{id:"group",name:"Group"}],lockedChapters:[{id:"locked"}]}});
  if(u.pathname.endsWith("/allChapters"))return reply(url,{chapters:[null,{id:"ok",pageCount:2,number:1,scanlationMangaId:"group"},{id:"ok",pageCount:2},{id:"locked",pageCount:2},{id:"bad/id",pageCount:2}]});
  if(u.pathname.endsWith("/chapter"))return reply(url,{readChapter:{id:"ok",pages:[
   {number:1,image:"/static/pages/one/second.avif"},
   {number:0,image:"https://cdn.atsu.moe/static/pages/one/first.webp"}
  ]}});
  throw Error("Unexpected route");
 });
 const catalogue=await source.getPopularManga(1);
 assert.deepEqual(catalogue.mangas.map(x=>x.url),["one"]);
 assert.equal(catalogue.hasNextPage,true);
 const detail=await source.fetchMangaUpdate(catalogue.mangas[0]);
 assert.equal(detail.summary,"Example summary");
 assert.deepEqual(detail.chapters,[{name:"Chapter 1",url:"one/ok",credit:"Group"}]);
 const pages=await source.getPageList(detail.chapters[0]);
 assert.deepEqual(pages.map(x=>x.imageUrl),["https://cdn.atsu.moe/static/pages/one/first.webp","https://cdn.atsu.moe/static/pages/one/second.avif"]);
 await assert.rejects(source.getPageList({url:"one/ok/extra"}),/Invalid chapter reference/);
 await assert.rejects(source.getSearchManga(1,"limit"),/429/);
 const n=calls;
 await assert.rejects(source.getPopularManga(1),/rate limited/);
 assert.equal(calls,n);
 now+=60001;
 assert.equal((await source.getPopularManga(1)).mangas.length,1);
}
async function comix(){
 const base="https://comix.li",path="/title/example";
 const row={title:"Example",url:path,hid:"example",contentRating:"safe",hasChapters:true};
 const latest=path+"/123-chapter-4",first=path+"/100-chapter-1";
 let homeCalls=0;
 const source=adapter("comix",base,async url=>{
  if(url===base+"/"){
   homeCalls++;
   return reply(url,{queries:{
    '["manga","top",{"type":"trending"}]':[row],
    '["manga",broken':[row],
    '["manga","list",{"order":{"chapter_updated_at":"desc"}}]':[{...row,altTitles:["Alternative"],poster:{medium:"/images/covers/example.jpg"}}]
   }},200,true);
  }
  if(url===base+latest)return reply(url,{page:"read",read:{chapterId:123,mangaHid:"example"},queries:{'["manga","detail","example"]':row}},200,true);
  if(url===base+first)return reply(url,{page:"read",read:{chapterId:999,mangaHid:"example"},queries:{'["manga","detail","example"]':row}},200,true);
  return reply(url,{queries:{'["manga","detail","example"]':{...row,status:"ongoing",latestChapter:4,firstChapterUrl:first,latestChapterUrl:latest,authors:[{name:"Example author"}],genres:[{name:"Fantasy"}],synopsis:"Synopsis"}}},200,true);
 });
 const p=await source.getPopularManga(1);
 assert.equal(p.mangas[0].cover,base+"/images/covers/example.jpg");
 assert.equal((await source.getLatestUpdates(1)).mangas.length,1);
 assert.equal((await source.getSearchManga(1,"Alternative")).mangas.length,1);
 assert.equal(homeCalls,1);
 now+=60001;await source.getPopularManga(1);assert.equal(homeCalls,2);
 const detail=await source.fetchMangaUpdate(p.mangas[0]);
 assert.match(detail.summary,/Example author/);assert.match(detail.summary,/Fantasy/);
 assert.equal(detail.more,true);
 assert.deepEqual(detail.chapters.map(x=>x.url),[latest,first]);
 await assert.rejects(source.getPageList(detail.chapters[0]),/requires signed API/);
 await assert.rejects(source.getPageList(detail.chapters[1]),/Invalid public Comix reader metadata/);
 await assert.rejects(source.getPageList({url:"https://other.example/title/example/123-chapter-4"}),/Invalid Comix chapter path/);
}
async function mangadex(){
 const base="https://api.mangadex.org";
 const id="00000000-0000-0000-0000-000000000001";
 let calls=0;
 const source=adapter("mangadex",base,async url=>{
  calls++;
  const u=new URL(url);
  assert.match(u.pathname,/\/feed$/);
  const offset=Number(u.searchParams.get("offset"));
  const data=Array.from({length:100},(_,i)=>({id:"00000000-0000-0000-0000-"+String(offset+i).padStart(12,"0"),attributes:{pages:1,chapter:String(offset+i)},relationships:[]}));
  if(offset===100)data[0].id="00000000-0000-0000-0000-000000000099";
  return reply(url,{result:"ok",data,total:1100});
 });
 const detail=await source.fetchMangaUpdate({url:id});
 assert.equal(calls,10);
 assert.equal(detail.chapters.length,999);
 assert.equal(detail.more,true);
}
(async()=>{await atsu();await comix();await mangadex();console.log("Atsumaru, Comix, MangaDex public metadata resilience PASS");})().catch(e=>{console.error(e);process.exitCode=1;});
