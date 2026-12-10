/* Toonily's public HTML routes. Search is local to the latest catalogue page. */
globalThis.__tsuyoushi = { create(host, meta) {
  const base = new URL(meta.baseUrl).origin;
  if (base !== "https://toonily.com") throw Error("Invalid Toonily origin");

  const seriesPath = /^\/serie\/[a-z0-9-]+\/$/;
  const chapterPath = /^\/serie\/[a-z0-9-]+\/chapter-[a-z0-9-]+\/$/;
  const imageOrigins = new Set([base, "https://data.tnlycdn.com"]);
  const crossOriginReferrerPolicies = new Set([
    "strict-origin-when-cross-origin", "origin-when-cross-origin", "strict-origin", "origin",
    "no-referrer-when-downgrade", "unsafe-url",
  ]);
  const decoder = new TextDecoder();
  const showMature = meta.showMature === true;
  let nextRequest = 0;
  let latest;

  async function fetch(url, accept, referer) {
    const wait = nextRequest - Date.now();
    if (wait > 15000) throw Error("Toonily rate limit; try again later");
    if (wait > 0) await new Promise(resolve => setTimeout(resolve, wait));
    nextRequest = Date.now() + 450;
    const headers = { Accept: accept };
    // Only the site's own optional content preference; no session credentials.
    // The default request leaves the site's normal filtering enabled.
    if (showMature && new URL(url).origin === base) headers.Cookie = "toonily-mature=1";
    if (referer) headers.Referer = referer;
    const r = await host.fetch(url, { method: "GET", headers });
    if (r.headers["cf-mitigated"] === "challenge") throw Error("Toonily browser challenge");
    if (r.status === 429) {
      const header = r.headers["retry-after"];
      const seconds = Number(header);
      const delay = seconds > 0 ? seconds * 1000 : Date.parse(header) - Date.now();
      nextRequest = Date.now() + (delay > 0 ? delay : 60000);
      throw Error("Toonily rate limit; try again later");
    }
    if (r.status !== 200) {
      const area = accept === "image/*" ? "image server" : "website";
      throw Error("Toonily " + area + " HTTP " + r.status);
    }
    return r;
  }

  async function html(path) {
    const r = await fetch(base + path, "text/html");
    if (new URL(r.url).origin !== base ||
        !/^text\/html\b/i.test(r.headers["content-type"] || "")) {
      throw Error("Unexpected Toonily response");
    }
    const $ = host.load(decoder.decode(r.body));
    const policy = $("meta[name=referrer]").last().attr("content") ||
      r.headers["referrer-policy"] || "strict-origin-when-cross-origin";
    return { $, policy, documentURL: new URL(r.url) };
  }

  function link(value, pattern) {
    if (!value) return null;
    const url = new URL(value, base);
    if (url.origin !== base || url.username || url.password || !pattern.test(url.pathname)) {
      return null;
    }
    return url.pathname;
  }

  async function catalogue(page, popular) {
    const path = (popular ? "/webtoons" : "") +
      (page === 1 ? "/" : "/page/" + page + "/") + (popular ? "?m_orderby=views" : "");
    const { $ } = await html(path);
    const mangas = [];
    const seen = new Set();
    $(".page-item-detail .post-title a").each((_, node) => {
      const anchor = $(node);
      const url = link(anchor.attr("href"), seriesPath);
      const title = anchor.text().trim();
      if (url && title && !seen.has(url)) {
        seen.add(url);
        mangas.push({ title, url });
      }
    });
    if (!mangas.length && !$(".page-item-detail, .wp-pagenavi, .no-results").length) throw Error("Public Toonily catalogue unavailable");
    if (!popular && page === 1) latest = mangas;
    return { mangas, hasNextPage: !!$(".wp-pagenavi a[rel=next], .wp-pagenavi a.nextpostslink").length };
  }

  async function search(page, query) {
    const text = query.trim().toLowerCase();
    if (page > 1 || !text) return { mangas: [], hasNextPage: false };
    if (!latest) await catalogue(1, false);
    return {
      mangas: latest.filter(m => m.title.toLowerCase().includes(text)),
      hasNextPage: false,
    };
  }

  async function chapters(manga) {
    if (!seriesPath.test(manga.url)) throw Error("Invalid Toonily title");
    const { $ } = await html(manga.url);
    const chapters = [];
    const seen = new Set();
    $(".listing-chapters_wrap .wp-manga-chapter a").each((_, node) => {
      const anchor = $(node);
      const url = link(anchor.attr("href"), chapterPath);
      if (url && url.startsWith(manga.url) && !seen.has(url)) {
        seen.add(url);
        chapters.push({ name: anchor.text().trim(), url });
      }
    });
    if (!chapters.length) throw Error("No public Toonily chapters in title");
    return { chapters };
  }

  async function pages(chapter) {
    if (!chapterPath.test(chapter.url)) throw Error("Invalid Toonily chapter");
    const { $, policy, documentURL } = await html(chapter.url);
    const pages = [];
    $(".reading-content .page-break img.wp-manga-chapter-img").each((_, node) => {
      const img = $(node);
      const source = img.attr("data-src") || img.attr("src");
      if (!source) throw Error("Incomplete Toonily page data");
      const url = new URL(source.trim(), documentURL);
      if (!imageOrigins.has(url.origin) || url.username || url.password ||
          !/\.(?:png|jpe?g|webp)$/i.test(url.pathname)) {
        throw Error("Unsupported Toonily image URL");
      }
      // Carry the actual chapter's origin when its referrer policy allows it.
      // Keep the chapter path and any query parameters out of CDN requests.
      const referrerPolicy = (img.attr("referrerpolicy") || policy).split(",").pop().trim().toLowerCase();
      const referer = crossOriginReferrerPolicies.has(referrerPolicy) ||
        (referrerPolicy === "same-origin" && url.origin === documentURL.origin) ?
        documentURL.origin + "/" : undefined;
      pages.push({ imageUrl: url.href, referer });
    });
    if (!pages.length || pages.length > 1000) throw Error("Public Toonily pages unavailable");
    return pages;
  }

  return {
    getPopularManga: page => catalogue(page, true),
    getLatestUpdates: page => catalogue(page, false),
    getSearchManga: search,
    getFilterList: () => [],
    fetchMangaUpdate: chapters,
    getPageList: pages,
    async getImage(page) {
      const r = await fetch(page.imageUrl, "image/*", page.referer);
      if (!imageOrigins.has(new URL(r.url).origin)) throw Error("Unexpected Toonily image server");
      return { isSuccessful: true, code: r.status, bytes: () => r.body };
    },
  };
}};
