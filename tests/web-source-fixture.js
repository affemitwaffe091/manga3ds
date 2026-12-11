/* Synthetic, non-adult data. All HTTP calls during this test are intercepted. */
const fixtureImage = new Uint8Array([137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82, 0, 0, 0, 1, 0, 0, 0, 1, 8, 2, 0, 0, 0, 144, 119, 83, 222, 0, 0, 0, 12, 73, 68, 65, 84, 120, 156, 99, 80, 72, 88, 0, 0, 1, 196, 1, 33, 98, 95, 138, 253, 0, 0, 0, 0, 73, 69, 78, 68, 174, 66, 96, 130]);

__nativeFetch = (url, method, headers) => {
  const request = new URL(url);
  if (request.origin === "https://toonily.com" || request.origin === "https://data.tnlycdn.com") {
    if (method !== "GET") throw Error("Unexpected Toonily fixture request method");
    return toonilyFixture(request, headers);
  }
  if (request.origin === "https://api.mangadex.org" || request.origin === "https://cdn.example.com") {
    if (method !== "GET") throw Error("Unexpected MangaDex fixture request method");
    return mangaDexFixture(request);
  }
  if (method !== "GET" || !headers["User-Agent"]?.startsWith("Manga3DS/")) {
    throw Error("Unexpected request method or user agent");
  }
  const gallery = { id: 21, media_id: "31", english_title: "Manga3DS fixture" };
  const path = request.pathname;
  let json;
  let status = 200;
  if (request.origin === "https://i1.nhentai.net" && (path === "/galleries/31/1.png" || path === "/galleries/31/2.png")) {
    return { status, url, headers: {}, body: fixtureImage };
  }
  if (request.origin !== "https://nhentai.net") throw Error("Unexpected origin");
  if (path === "/api/v2/galleries/popular") json = [gallery, gallery, null];
  else if (path === "/api/v2/galleries" || path === "/api/v2/search") {
    json = { result: [gallery], num_pages: 2 };
    if (request.searchParams.get("query") === "rate-limit") {
      status = 429;
      json = { detail: "Rate limit test" };
    }
  } else if (path === "/api/v2/galleries/21") {
    json = {
      ...gallery, num_pages: 2, scanlator: "Fixture creator",
      pages: [{ number: 2, path: "galleries/31/2.png" },
              { number: 1, path: "/galleries/31/1.png" }],
    };
  } else if (path === "/api/v2/cdn") json = { image_servers: ["https://i1.nhentai.net"] };
  else throw Error("Unexpected fixture request");
  return {
    status, url, headers: { "content-type": "application/json", "retry-after": "60" },
    body: new TextEncoder().encode(JSON.stringify(json)),
  };
};

let toonilyHomeRequests = 0;
let toonilyExpectedMature = false;
function toonilyFixture(request, headers) {
  // Synthetic HTML and pixels only; assert preference isolation.
  const expected = toonilyExpectedMature && request.origin === "https://toonily.com";
  if (expected ? headers.Cookie !== "toonily-mature=1" : "Cookie" in headers)
    throw Error("Unexpected Toonily content preference header");
  if (request.pathname === "/" && ++toonilyHomeRequests > 1) {
    throw Error("Cancelled Toonily request resumed");
  }
  const title = "/serie/a-dream-escape-82a3f797/";
  const chapter = title + "chapter-1/";
  if (request.origin === "https://data.tnlycdn.com") {
    if (request.pathname === "/fixture/1.png") {
      if (headers.Referer !== "https://toonily.com/") throw Error("Missing Toonily chapter origin");
    } else if (request.pathname === "/fixture/2.png") {
      if ("Referer" in headers) throw Error("Toonily no-referrer policy ignored");
    } else throw Error("Unexpected Toonily fixture image");
    return { status: 200, url: request.href, headers: {}, body: fixtureImage };
  }

  let body;
  if (request.pathname === "/" || request.pathname === "/webtoons/") {
    body = '<div class="page-item-detail"><div class="post-title">' +
           '<a href="' + title + '">A Dream Escape (synthetic title)</a></div></div>';
    if(request.pathname==="/")body+='<div class="wp-pagenavi"><a rel="next" href="/page/2/">Next</a></div>';
  } else if(request.pathname==="/page/2/"){
    body='<div class="page-item-detail"><div class="post-title"><a href="'+title+'">A Dream Escape (synthetic title)</a></div></div>'+
         '<div class="page-item-detail"><div class="post-title"><a href="/serie/example-second/">Archive-only fixture</a></div></div>';
  } else if (request.pathname === title) {
    body = '<div class="listing-chapters_wrap"><ul><li class="wp-manga-chapter">' +
           '<a href="' + chapter + '">Chapter 1</a></li></ul></div>';
  } else if (request.pathname === chapter) {
    body = '<div class="reading-content">' +
           '<div class="page-break"><img class="wp-manga-chapter-img" src="https://data.tnlycdn.com/fixture/1.png"></div>' +
           '<div class="page-break"><img class="wp-manga-chapter-img" data-lazy-src="https://data.tnlycdn.com/fixture/2.png" src="/placeholder.svg" referrerpolicy="no-referrer"></div></div>';
  } else throw Error("Unexpected Toonily fixture request");
  return { status: 200, url: request.href, headers: { "content-type": "text/html", "referrer-policy": "strict-origin-when-cross-origin" },
           body: new TextEncoder().encode(body) };
}

let originals=0, alternates=0;
function mangaDexFixture(request) {
  const title="f9c33607-9180-4ba6-b85c-e4b5faee7192";
  const chapter="010784dc-cd80-4aa5-95ee-88c7e4b30d1d";
  const hash="0123456789abcdef0123456789abcdef";
  const path=request.pathname;
  const url=request.href;
  if(request.origin==="https://cdn.example.com"){
    if(path==="/reader-session/data/"+hash+"/large.png"){
      if(++originals===1){
        const error=new Error("HTTPS response exceeds the 4 MiB limit");
        error.name="ResponseLimitError";
        throw error;
      }
      return {status:403,url,headers:{},body:new Uint8Array()};
    }
    if(path==="/reader-session/data-saver/"+hash+"/small.png"&&++alternates===1){
      return {status:200,url,headers:{"content-type":"image/png"},body:fixtureImage};
    }
    if(path==="/reader-session/data/"+hash+"/normal.png"||
       path==="/reader-session/data-saver/"+hash+"/normal-small.png"){
      return {status:200,url,headers:{"content-type":"image/png"},body:fixtureImage};
    }
    throw Error("Unexpected MangaDex fixture image");
  }
  let json;
  if(path==="/manga")json={data:[{id:title,attributes:{title:{en:"Official Test Manga"}}}],total:1};
  else if(path==="/manga/"+title+"/feed"){
    json={data:[{id:chapter,attributes:{chapter:"1",pages:1},relationships:[]}],total:1};
  }else if(path==="/at-home/server/"+chapter){
    json={baseUrl:"https://cdn.example.com/reader-session/",chapter:{hash,data:["large.png","normal.png"],dataSaver:["small.png","normal-small.png"]}};
  }else throw Error("Unexpected MangaDex fixture path");
  return {status:200,url,headers:{"content-type":"application/json"},
          body:new TextEncoder().encode(JSON.stringify({result:"ok",...json}))};
}
