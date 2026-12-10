# Native web sources

Development targets are the eight domains supplied in DroidDeckDownloads/manga.txt.
The original file remains unchanged. This branch preserves the APK converter
and the existing reader.

| Target | Status |
| --- | --- |
| comix.li | Public homepage catalogue, latest and local search; reader not implemented |
| mgeko.cc | HTTP 403 browser challenge; unavailable |
| toonily.com | HTTP 403 browser challenge; unavailable |
| mangadex.org | Native API adapter; live catalogue-to-image host test passed |
| nhentai.net | 18+ source, HTTP 403; not implemented |
| mangadot.net | Native public loader-data adapter; catalogue/search and chapter preview passed; signed delivery unsupported |
| mangafire.to | HTTP 200 browser shell without reader data; unavailable |
| atsu.moe | Native public JSON adapter; live catalogue-to-image host test passed |

All eight entries are present in the default source list. [--] means
unavailable, [~] means partial, [List] means catalogue-only. Unavailable
entries return a diagnostic rather than running a nonexistent adapter.
A successful homepage request is not evidence that reading is supported.
Only access content you are authorized to read. No browser challenges,
locked chapters or signed-delivery protections are bypassed.

## Install or replace sources

The CIA includes the default manifest and four implemented adapters in ROMFS.
Create /3ds/manga3ds/web-sources/ on the SD card and copy sources.json
and any replacement <id>.js files there. The SD manifest replaces the
default manifest; an SD adapter with the matching ID overrides the
built-in script. X in the Web sources menu reloads the manifest.
Opening a source creates a fresh isolated QuickJS context.
Only install trusted local adapters; no remote code updates are performed.

Manifest entries contain abi (1), id (lowercase letters/digits/underscore/
hyphen), name, baseUrl (HTTPS), optional lang, and enabled (boolean).
Give different sites unique IDs. To remove an adapter, disable or remove
its manifest entry. A blocked entry requires a working local adapter and a\nstatus change before opening it. Switching domains may require changes to the site
adapter, not merely the URL.

ABI 1 reuses the established native host.js interface. Each module exposes
globalThis.__tsuyoushi.create(host, meta), returning getPopularManga,
getLatestUpdates, getSearchManga, getFilterList, fetchMangaUpdate,
getPageList and getImage. Existing public HTTPS, request limits, image
decoder, prefetch, reader progress and GPU renderer are retained.
The MangaDex adapter uses only safe-rated titles, English chapter feeds,
group attribution, standard HTTPS requests, bounded pagination and a
429 backoff. It does not retrieve external-link chapters. API documentation:
https://api.mangadex.org/docs/

## Additional adapters

Atsumaru uses the public search index and JSON catalogue/chapter endpoints,
filters safe-rated non-adult titles, preserves group credits, omits known
locked chapters, and uses ordinary HTTPS image GETs. Novel and unsupported
image formats are not implemented.

MangaDot reads ordinary serialized JSON references embedded in its public
HTML responses, without evaluating site JavaScript. The decoder bounds the
input, references, depth and expansion. Search uses the public safe-rating
filter, catalogue cursor information is retained for forward pagination,
and the chapter preview includes English user-source chapters with group
credits. Incomplete chapter lists are explicitly marked. Signed delivery
is rejected instead of requesting unsigned versions of protected images.
A complete signed reader and complete chapter pagination are not implemented.

Comix extracts public initial-data catalogue metadata, filters safe-rated
entries and provides local search across the fetched homepage sections.
Search is not site-wide and the result does not represent the whole site.
Chapter and reader operations return an explicit unsupported error.

## Validation

Run scripts/test-web-sources.sh for the loader regression or
scripts/test-web-sources.sh --live for production-runtime integration tests.
Host library flags can be overridden with HOST_JANSSON_CFLAGS,
HOST_JANSSON_LIBS, HOST_IMAGE_CFLAGS and HOST_IMAGE_LIBS.

Live host results (2026-12-10):
* MangaDex: 30 catalogue entries, search found official test manga,
  326 English chapters at test time, one page in the selected test chapter,
  960x1378 image successfully decoded (324010 bytes).
* Atsumaru: 20 popular, 20 latest, one search result, 12 chapters,
  37 page URLs, first image decoded at 1123x1600 (388988 bytes).
* MangaDot: 28 popular, 28 latest, 24 search results, 30 chapters;
  signed delivery correctly rejected.
* Comix: 47 popular, 24 latest, 62 local search matches; unsupported
  reader operation correctly rejected.

Counts vary as sites change. The loader test validates manifest replacement,
multiple source IDs, local JS overrides, ROMFS fallback, invalid IDs,
disabled entries, and rejection of blocked sources. Physical console
installation is not verified: the bridge returned connection refused.
