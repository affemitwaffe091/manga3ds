/* Local synthetic public catalogue responses, no network requests. */
const assert=require("node:assert/strict");
require("../web-sources/mangadot.js");
const base="https://mangadot.net";
const safe=(id,title)=>({id,title,content_rating:"safe",photo:"/uploads/test.png"});
let requests=0;
const source=globalThis.__tsuyoushi.create({async fetch(url,init){
 const u=new URL(url);requests++;
 assert.equal(u.origin,base);assert.equal(u.pathname,"/api/search");
 assert.equal(u.searchParams.get("content_rating"),"safe");
 assert.equal(u.searchParams.get("lang"),"en");
 assert.equal(init.method,"GET");
 const cursor=u.searchParams.get("cursor");
 const blocked=u.searchParams.get("search")==="blocked";
 const result=cursor?{manga_list:[safe(2,"Second")],pagination:{next_cursor:cursor}}:
 {manga_list:[safe(1,"First"),null,safe("bad","Bad ID"),safe(3,""),{...safe(4,"Excluded"),content_rating:"adult"}],pagination:{next_cursor:"next-1"}};
 if(cursor)assert.equal(cursor,"next-1");
 return {status:blocked?403:200,url,headers:{"content-type":"application/json"},body:new TextEncoder().encode(JSON.stringify(result))};
}},{baseUrl:base});
(async()=>{
 const first=await source.getPopularManga(1);
 assert.deepEqual(first.mangas.map(x=>x.url),["1"]);assert.equal(first.hasNextPage,true);
 await assert.rejects(source.getSearchManga(1,"blocked"),/HTTP 403/);
 const second=await source.getPopularManga(2);
 assert.deepEqual(second.mangas.map(x=>x.url),["2"]);assert.equal(second.hasNextPage,false);
 assert.equal((await source.getPopularManga(3)).mangas.length,0);
 assert.equal(requests,3);
 console.log("MangaDot malformed rows, failed search, preserved cursor and repeated cursor PASS");
})().catch(e=>{console.error(e);process.exitCode=1;});
