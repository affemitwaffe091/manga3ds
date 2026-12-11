/* Comix public server-rendered catalogue and title details. */
globalThis.__tsuyoushi = { create(host, meta) {
  const base = new URL(meta.baseUrl).origin;
  if (base !== "https://comix.li") throw Error("Invalid Comix origin");

  const titlePath = /^\/title\/[a-zA-Z0-9_-]+$/;
  let homeCache,homeTime=0,blockedUntil=0,lastRequest=0;
  const chapterPath=/^\/title\/([a-zA-Z0-9_-]+)\/([0-9]{1,12})-chapter-([0-9]+(?:[.-][0-9]+)*)$/;
  const cacheMs=60000;

  async function initialData(path) {
    if(Date.now()<blockedUntil)throw Error("Comix rate limited; try later");
    const wait=350-(Date.now()-lastRequest);
    if(wait>0)await new Promise(resolve=>setTimeout(resolve,wait));
    lastRequest=Date.now();
    const r = await host.fetch(base + path, { method: "GET", headers: { Accept: "text/html" } });
    if(r.status===429){blockedUntil=Date.now()+60000;throw Error("Comix HTTP 429; wait a minute");}
    if (r.headers["cf-mitigated"] === "challenge") throw Error("Comix browser challenge");
    if (r.status !== 200) throw Error("Comix HTTP " + r.status);
    if (new URL(r.url).origin !== base) throw Error("Unexpected Comix origin");
    const html = new TextDecoder().decode(r.body);
    const match = /<script\b[^>]*\bid="initial-data"[^>]*>([\s\S]*?)<\/script>/.exec(html);
    if (!match) throw Error("Comix public data unavailable");
    return JSON.parse(match[1]);
  }

  function safeTitle(row) {
    return row?.contentRating === "safe" && row.hasChapters &&
      typeof row.title === "string" && row.title.trim() && typeof row.url === "string" && titlePath.test(row.url);
  }

  async function home() {
    if (homeCache && Date.now()-homeTime<cacheMs) return homeCache;
    const { queries } = await initialData("/");
    if (!queries || typeof queries !== "object") throw Error("Invalid Comix catalogue");
    const rows = [];
    for (const [key, data] of Object.entries(queries)) {
      if (!key.startsWith('["manga",')) continue;
      let parsed;
      try{parsed=JSON.parse(key);}catch{continue;}
      if(!Array.isArray(parsed))continue;
      const [, kind, params] = parsed;
      const titles = Array.isArray(data) ? data : data?.items;
      if (!Array.isArray(titles)) continue;
      for (const row of titles) {
        if (!safeTitle(row)) continue;
        rows.push({
          title: row.title, url: row.url, cover:typeof row.poster?.medium==="string"&&/^\/images\/covers\/[a-zA-Z0-9_./@-]+\.(?:jpg|jpeg|png|webp|avif)$/i.test(row.poster.medium)?base+row.poster.medium:"",
          alternate: Array.isArray(row.altTitles) ? row.altTitles.filter(x => typeof x === "string") : [],
          popular: kind === "top" && params?.type === "trending",
          latest: kind === "list" && params?.order?.chapter_updated_at === "desc",
        });
      }
    }
    homeCache = rows;homeTime=Date.now();
    return rows;
  }

  async function catalogue(page, mode, query) {
    if (page > 1) return { mangas: [], hasNextPage: false };
    const merged = new Map();
    const mangas = [];
    const lower = query.trim().toLowerCase();
    for (const row of await home()) {
      const previous=merged.get(row.url);
      if(previous){
        previous.alternate=[...new Set([...previous.alternate,row.title,...row.alternate])];
        previous.popular ||= row.popular;previous.latest ||= row.latest;
        previous.cover ||= row.cover;
      }else merged.set(row.url,{...row,alternate:[...row.alternate]});
    }
    for(const row of merged.values()){
      if (mode === "search") {
        if (![row.title, ...row.alternate].some(t => t.toLowerCase().includes(lower))) continue;
      } else if (!row[mode]) continue;
      mangas.push({ title: row.title, url: row.url, cover: row.cover });
    }
    return { mangas, hasNextPage: false };
  }

  async function title(manga) {
    if (!titlePath.test(manga.url)) throw Error("Invalid Comix title path");
    const { queries } = await initialData(manga.url);
    const row = Object.entries(queries || {}).find(([k, v]) =>
      k.startsWith('["manga","detail",') && v?.url === manga.url)?.[1];
    if (!safeTitle(row)) throw Error("Safe-rated Comix title data unavailable");
    const status = typeof row.status === "string" ? row.status.replace(/_/g, " ") : "";
    const latest = /^\d+(?:\.\d+)?$/.test(String(row.latestChapter)) ? "Latest listed: " + row.latestChapter : "";
    const synopsis = typeof row.synopsis === "string" ? row.synopsis : "";
    const names=values=>Array.isArray(values)?values.map(x=>typeof x==="string"?x:x?.name).filter(x=>typeof x==="string"&&x.trim()).slice(0,6).join(", "):"";
    const authors=names(row.authors),genres=names(row.genres);
    // The title bootstrap explicitly publishes first/latest chapter links.
    // These are a partial preview, not an enumeration of chapter access.
    const chapters=[],seen=new Set();
    for(const [url,label] of [[row.latestChapterUrl,"Latest listed"],[row.firstChapterUrl,"First listed"]]){
      const m=typeof url==="string"&&chapterPath.exec(url);
      if(!m||"/title/"+m[1]!==manga.url||seen.has(m[2]))continue;
      seen.add(m[2]);chapters.push({name:"Ch. "+m[3].replace(/-/g,"."),url,credit:label+" (metadata only)"});
    }
    return {
      chapters,more:chapters.length>0,
      summary: [
        [status, latest].filter(Boolean).join(" | "),
        authors?"Authors: "+authors:"",
        genres?"Genres: "+genres:"",
        synopsis.replace(/\s+/g, " ").trim(),
      ].filter(Boolean).join(". ") || manga.title,
      notice: "Public chapter preview; reader requires signed API.",
    };
  }

  return {
    getPopularManga: page => catalogue(page, "popular", ""),
    getLatestUpdates: page => catalogue(page, "latest", ""),
    getSearchManga: (page, query) => catalogue(page, "search", query),
    getFilterList: () => [],
    fetchMangaUpdate: title,
    async getPageList(ch){
      const m=typeof ch?.url==="string"&&chapterPath.exec(ch.url);
      if(!m)throw Error("Invalid Comix chapter path");
      const data=await initialData(ch.url);
      const row=Object.values(data.queries||{}).find(v=>v?.url==="/title/"+m[1]);
      if(!safeTitle(row)||data.page!=="read"||String(data.read?.chapterId)!==m[2]||
         (typeof row.hid==="string"&&data.read?.mangaHid!==row.hid))
        throw Error("Invalid public Comix reader metadata");
      // The public reader bootstrap contains IDs but not image URLs.
      throw Error("Comix reader requires signed API; images unavailable");
    },
    getImage: () => { throw Error("Comix reader unavailable"); },
  };
}};
