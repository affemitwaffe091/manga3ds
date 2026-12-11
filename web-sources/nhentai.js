/* Documented anonymous read interface: https://nhentai.net/api/v2/docs */
globalThis.__tsuyoushi = { create(host, meta) {
  const base = new URL(meta.baseUrl).origin;
  if (base !== "https://nhentai.net") throw Error("Invalid NHentai origin");

  const userAgent = host.userAgent + " (https://github.com/affemitwaffe091/manga3ds)";
  const decoder = new TextDecoder();
  let retryAt = 0;
  let gallery;
  let cdn,cdnTime=0;
  const imagePath=/^[1-9][0-9]*\.(?:jpe?g|png|webp|avif)$/i;
  const validId = id => /^[1-9][0-9]{0,15}$/.test(String(id));
  const imageOrigin = /^https:\/\/i[1-9][0-9]*\.nhentai\.net$/;

  async function fetch(url, accept) {
    if (Date.now() < retryAt) throw Error("NHentai rate limit; try again later");
    const r = await host.fetch(url, { method: "GET", headers: {
      "Accept": accept, "User-Agent": userAgent,
    }});
    if (r.headers["cf-mitigated"] === "challenge") throw Error("NHentai browser challenge");
    if (r.status === 401 || r.status === 403 || r.status === 451) {
      throw Error("NHentai access restricted (HTTP " + r.status + ")");
    }
    if (r.status === 429) {
      const header = r.headers["retry-after"];
      const seconds = Number(header);
      const delay = seconds > 0 ? seconds * 1000 : Date.parse(header) - Date.now();
      retryAt = Date.now() + (delay > 0 ? delay : 60000);
      throw Error("NHentai rate limit; try again later");
    }
    return r;
  }

  async function api(path, params = {}) {
    const url = new URL("/api/v2/" + path, base);
    for (const [k, v] of Object.entries(params)) url.searchParams.set(k, String(v));
    const r = await fetch(url.href, "application/json");
    if (r.status !== 200) throw Error("NHentai API HTTP " + r.status);
    if (new URL(r.url).origin !== base ||
        !/^application\/json\b/i.test(r.headers["content-type"] || "")) {
      throw Error("Unexpected NHentai API response");
    }
    const data=JSON.parse(decoder.decode(r.body));
    if (!data || typeof data !== "object") throw Error("Invalid NHentai API response");
    return data;
  }

  async function catalogue(path, params) {
    const result = await api(path, params);
    const rows = path === "galleries/popular" ? result : result.result;
    if (path !== "galleries/popular" && (!Number.isInteger(result.num_pages) || result.num_pages < 0)) throw Error("Invalid NHentai pagination");
    if (!Array.isArray(rows) || rows.length > 200) throw Error("Invalid NHentai catalogue");
    const seen=new Set();
    return {
      mangas: rows.filter(x => {
        if(!x||x.blacklisted||!validId(x.id)||seen.has(String(x.id)))return false;
        seen.add(String(x.id));return true;
      }).map(x => ({
        title: [x.english_title,x.japanese_title].find(t=>typeof t==="string"&&t.trim())?.slice(0,512) || String(x.id), url: String(x.id),
      })),
      hasNextPage: path !== "galleries/popular" && params.page < result.num_pages,
    };
  }

  async function chapter(manga) {
    if (!validId(manga.url)) throw Error("Invalid NHentai gallery ID");
    const data = await api("galleries/" + manga.url);
    if (String(data.id) !== manga.url || !validId(data.media_id) ||
        !Number.isInteger(data.num_pages) || data.num_pages < 1 || data.num_pages > 1000 ||
        !Array.isArray(data.pages) || data.pages.length !== data.num_pages) {
      throw Error("Invalid or incomplete NHentai gallery");
    }
    if (data.blacklisted) throw Error("Gallery unavailable");
    const numbers=new Set();
    for(const p of data.pages){
      if(!p||!Number.isInteger(p.number)||p.number<1||p.number>data.num_pages||
         numbers.has(p.number)||typeof p.path!=="string")throw Error("Invalid gallery page metadata");
      numbers.add(p.number);
    }
    gallery = data;
    return { chapters: [{ name: "Gallery (" + data.num_pages + " pages)",
                          url: manga.url, credit: data.scanlator || "" }] };
  }

  async function pages(chapter) {
    if (!gallery || String(gallery.id) !== chapter.url) throw Error("Open an NHentai gallery first");
    if (!cdn||Date.now()-cdnTime>=300000) {
      const config = await api("cdn");
      if (!Array.isArray(config.image_servers)) throw Error("Invalid NHentai CDN configuration");
      const server=config.image_servers.find(x => typeof x === "string" && imageOrigin.test(x));
      if (!server) throw Error("No recognized NHentai image server");
      cdn=server;cdnTime=Date.now();
    }
    const ordered = [...gallery.pages].sort((a, b) => a.number - b.number);
    return ordered.map((page, i) => {
      if (page.number !== i + 1 || typeof page.path !== "string") {
        throw Error("Invalid NHentai image order");
      }
      const url = new URL(page.path, cdn + "/");
      const dir = "/galleries/" + gallery.media_id + "/";
      if (!imageOrigin.test(url.origin) || url.username || url.password ||
          !url.pathname.startsWith(dir) || url.search || url.hash ||
          !imagePath.test(url.pathname.slice(dir.length))) {
        throw Error("Unsupported NHentai image path");
      }
      return { imageUrl: url.href };
    });
  }

  return {
    getPopularManga: page => page === 1 ? catalogue("galleries/popular") :
      { mangas: [], hasNextPage: false },
    getLatestUpdates: page => catalogue("galleries", { page }),
    getSearchManga: (page, query) => query.trim() ? catalogue("search", { page, query }) :
      { mangas: [], hasNextPage: false },
    getFilterList: () => [],
    fetchMangaUpdate: chapter,
    getPageList: pages,
    async getImage(page) {
      const u=new URL(page.imageUrl);
      if(!imageOrigin.test(u.origin)||u.username||u.password||u.search||u.hash||
         !/^\/galleries\/[1-9][0-9]*\//.test(u.pathname)||
         !imagePath.test(u.pathname.split("/").pop()))throw Error("Invalid NHentai image path");
      const r = await fetch(u.href, "image/*");
      if (!imageOrigin.test(new URL(r.url).origin)) throw Error("Unexpected NHentai image server");
      const type=r.headers["content-type"]||"";
      if(r.status===200&&type&&!/^(?:image\/|application\/octet-stream)/i.test(type))throw Error("NHentai returned non-image content");
      return { isSuccessful: r.status === 200, code: r.status, bytes: () => r.body };
    },
  };
}};
