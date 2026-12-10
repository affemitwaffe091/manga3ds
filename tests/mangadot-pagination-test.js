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
 let clock=100000, count=0;
 Date.now=()=>clock;
 global.setTimeout=(fn,ms)=>{clock+=ms;fn();};
 const cycle=globalThis.__tsuyoushi.create({async fetch(url){
  count++;
  const u=new URL(url),cursor=u.searchParams.get("cursor");
  assert.equal(u.pathname,"/api/search");
  const limited=u.searchParams.get("search")==="limit";
  return {status:limited?429:200,url,headers:{"content-type":"application/json"},
    body:new TextEncoder().encode(JSON.stringify({manga_list:[safe(1,"First")],pagination:{next_cursor:cursor==="a"?"b":"a"}}))};
 }},{baseUrl:base});
 assert.equal((await cycle.getPopularManga(1)).hasNextPage,true);
 assert.equal((await cycle.getPopularManga(2)).hasNextPage,true);
 assert.equal((await cycle.getPopularManga(3)).hasNextPage,false);
 await assert.rejects(cycle.getSearchManga(1,"limit"),/429/);
 const n=count;
 await assert.rejects(cycle.getPopularManga(1),/rate limited/);
 assert.equal(count,n);
 clock+=60001;
 assert.equal((await cycle.getPopularManga(1)).hasNextPage,true);
 console.log("MangaDot malformed rows, failed search, cursor cycles and cooldown PASS");
})().catch(e=>{console.error(e);process.exitCode=1;});
