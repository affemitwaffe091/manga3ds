# Native web sources

Development targets are the eight domains supplied in DroidDeckDownloads/manga.txt.
The original file remains unchanged. This branch preserves the APK converter
and the existing reader.

| Target | Status |
| --- | --- |
| comix.li | Homepage reachable, adapter pending |
| mgeko.cc | HTTP 403, not bypassed |
| toonily.com | HTTP 403, not bypassed |
| mangadex.org | Native API adapter, live host test passed |
| nhentai.net | Not implemented |
| mangadot.net | HTML homepage and title page reachable, adapter pending |
| mangafire.to | HTTP 200 homepage, adapter pending |
| atsu.moe | HTTP 200 homepage, adapter pending |

A successful homepage request is not evidence that reading is supported.
Only MangaDex is enabled. Tests use the official test manga; use sources
only for content you are authorized to access.

## Install or replace sources

The CIA includes the default manifest and MangaDex adapter in ROMFS.
Create /3ds/manga3ds/web-sources/ on the SD card and copy sources.json
and any replacement <id>.js files there. The SD manifest replaces the
default manifest; an SD adapter with the matching ID overrides the
built-in script. X in the Web sources menu reloads the manifest.
Opening a source creates a fresh isolated QuickJS context.
Only install trusted local adapters; no remote code updates are performed.

Manifest entries contain abi (1), id (lowercase letters/digits/underscore/
hyphen), name, baseUrl (HTTPS), optional lang, and enabled (boolean).
Give different sites unique IDs. To remove an adapter, disable or remove
its manifest entry. Switching domains may require changes to the site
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

## Validation

Live host test: 30 catalogue entries, search found official test manga,
326 English chapters at test time, one page in the selected test chapter,
960x1378 image successfully decoded (324010 bytes).
The loader test validates manifest replacement, multiple source IDs,
local JS overrides, ROMFS fallback, invalid IDs and disabled entries.
Physical console installation is not verified: the bridge returned
connection refused during this session.
