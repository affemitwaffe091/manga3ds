(async()=>{
 const prefs=new Map();
 let requests=0;
 const host={load:mangaLoad,userAgent:"Manga3DS fixture",prefs:{get:k=>prefs.get(k),set:(k,v)=>prefs.set(k,v)},async fetch(url,init){
  requests++;
  const u=new URL(url);
  if(u.origin!=="https://www.darklegacycomics.com")throw Error("fixture unexpected origin");
  let body, type="text/html";
  if(u.pathname==="/archive")body='<div class="archive_link"><span class="index">1</span><span class="date">Sep 20, 2015</span><span class="name">Synthetic chapter</span><span class="characters">Test</span></div>';
  else if(u.pathname==="/1")body='<div class="comic"><img src="/fixture.png"></div>';
  else if(u.pathname==="/fixture.png"){body=new Uint8Array([137,80,78,71,13,10,26,10]);type="image/png";}
  else throw Error("unexpected fixture path "+u.pathname);
  return {status:200,url,headers:{"content-type":type},setCookies:[],body:typeof body==="string"?new TextEncoder().encode(body):body};
 }};
 const source=__tsuyoushi.create(host,fixtureMeta);
 const catalog=await source.getPopularManga(1);
 if(catalog.mangas.length!==2)throw Error("catalog");
 const search=await source.getSearchManga(1,"Dark Legacy",source.getFilterList());
 if(search.mangas.length!==2)throw Error("search");
 const update=await source.fetchMangaUpdate(catalog.mangas[0],[],true,true);
 if(update.chapters.length!==1||update.chapters[0].name!=="#1: Synthetic chapter")throw Error("chapters "+JSON.stringify(update));
 const pages=await source.getPageList(update.chapters[0]);
 if(pages.length!==1||pages[0].imageUrl!=="https://www.darklegacycomics.com/fixture.png")throw Error("pages "+JSON.stringify(pages));
 const image=await source.getImage(pages[0]);
 if(image.bytes()[0]!==137||requests!==3)throw Error("image");
 return "PASS: catalog, search, details, chapters, page URL, image bytes (3 fixture requests)";
})()
