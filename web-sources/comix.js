/* Comix public server-rendered catalogue and title details. */
globalThis.__tsuyoushi = { create(host, meta) {
  const base = new URL(meta.baseUrl).origin;
  if (base !== "https://comix.li") throw Error("Invalid Comix origin");

  const titlePath = /^\/title\/[a-zA-Z0-9_-]+$/;
  let homeCache,homeTime=0;
  const cacheMs=60000;

  async function initialData(path) {
    const r = await host.fetch(base + path, { method: "GET", headers: { Accept: "text/html" } });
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
      typeof row.title === "string" && typeof row.url === "string" && titlePath.test(row.url);
  }

  async function home() {
    if (homeCache && Date.now()-homeTime<cacheMs) return homeCache;
    const { queries } = await initialData("/");
    if (!queries || typeof queries !== "object") throw Error("Invalid Comix catalogue");
    const rows = [];
    for (const [key, data] of Object.entries(queries)) {
      if (!key.startsWith('["manga",')) continue;
      const [, kind, params] = JSON.parse(key);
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
    return {
      chapters: [],
      summary: [
        [status, latest].filter(Boolean).join(" | "),
        authors?"Authors: "+authors:"",
        genres?"Genres: "+genres:"",
        synopsis.replace(/\s+/g, " ").trim(),
      ].filter(Boolean).join(". ") || manga.title,
      notice: "Chapter access uses Comix's signed API.",
    };
  }

  return {
    getPopularManga: page => catalogue(page, "popular", ""),
    getLatestUpdates: page => catalogue(page, "latest", ""),
    getSearchManga: (page, query) => catalogue(page, "search", query),
    getFilterList: () => [],
    fetchMangaUpdate: title,
    getPageList: () => { throw Error("Comix reader unavailable"); },
    getImage: () => { throw Error("Comix reader unavailable"); },
  };
}};
