# Native web sources

Manga3DS loads each site through its own JavaScript adapter in the native
QuickJS runtime. The CIA starts on the eight-source list from the DroidDeck
targets. The legacy registry, built-in Dark Legacy Comics demo, and APK
converter remain in the development repository and its history.

| Source | Available in this build | Remaining limitation |
| --- | --- | --- |
| MangaDex | Catalogue, search, chapters, and pages. Reading verified on New Nintendo 3DS | Safe English chapters hosted by MangaDex |
| Atsumaru | Catalogue, search, chapters, and pages, including AVIF; reading verified on New Nintendo 3DS | Safe comics and public image URLs |
| MangaDot | Catalogue, search, and complete English user-upload lists | Signed reader delivery |
| Comix | Homepage catalogue, local search, title details, and first/latest chapter metadata preview | Site-wide search, full chapter lists, and images use signed interfaces; reading unavailable |
| Mgeko | Diagnostic entry | Cloudflare challenge blocks ordinary requests from DroidDeck |
| Toonily | Popular and latest catalogues, local search, and public chapter and page metadata. CDN requests carry the chapter origin where its referrer policy permits it | Intermittent Cloudflare challenges. Live artwork decoding remains unverified |
| MangaFire | Diagnostic entry | Client-rendered site and token-protected data API |
| NHentai | Documented v2 adapter for popular, latest, search, galleries, and page URLs | Live search verified. Gallery and image operations verified with synthetic data |

The web source menu shows `[--]` for unavailable sources, `[~]` for partial
adapters, and `[List]` for Comix. Toonily and NHentai remain visible with
the `[18+ lock]` marker until the persistent 18+ setting is enabled.
Press Y to open the content prompt. `[18+~]` denotes an unlocked partial
18+ adapter.
Only open works you are authorized to read.

## Install or replace sources

The CIA packages the manifest and six adapters in ROMFS. Create
`/3ds/manga3ds/web-sources/` on the SD card to install replacements. An SD
`sources.json` overrides configuration by bundled source ID. The eight
bundled names, order, and required adult flags are retained. A disabled
source remains visible with `[Off]`. An SD `<id>.js` takes precedence over
the built-in script with the same ID. Press X to reload the configuration.
Each opened source gets an isolated QuickJS context. Use trusted adapter files.

ABI 1 manifest entries require `id`, `name`, `baseUrl` (HTTPS), `abi: 1`,
and `enabled: true`. The ID uses lowercase letters, digits, underscores,
or hyphens. `lang`, `status`, `detail`, and `adult` are optional.
Use `adult: true` for a source that may expose mature entries. A blocked
entry needs a working script and a status change before opening it.

Each script exports `globalThis.__tsuyoushi.create(host, meta)` with
`getPopularManga`, `getLatestUpdates`, `getSearchManga`, `getFilterList`,
`fetchMangaUpdate`, `getPageList`, and `getImage`. Chapter results can
provide a short `summary` and `notice` for a title details view. The host
keeps certificate and hostname validation, per-source connection reuse,
bounded reads, and cancellation. The 3DS build uses the app-local TLS 1.3
transport from [AnimeTail3DS](https://github.com/affemitwaffe091/animetail3ds/commit/2e869548f320c64bdab1853d155c030790181ca0),
with curl 8.18.0 and Mbed TLS 3.6.5 pinned by checksum. Cancelling an
operation also discards its pending timers before the next action. The
native JPEG, PNG, WebP and AVIF decoder handles pages on the console.

## Investigation

- **Mgeko.** Its requested homepage returned HTTP 403 with
  `cf-mitigated: challenge` after certificate verification. Public
  extension references and scraper wrappers did not establish a
  site-supported native API or account authentication interface. See the
  [historical Keiyoushi domain report](https://github.com/keiyoushi/extensions-source/issues/3536)
  and [Cloudflare challenge response documentation](https://developers.cloudflare.com/cloudflare-challenges/challenge-types/challenge-pages/detect-response/).
- **Toonily.** One probe got the same challenge header. Later requests from
  the production client received normal HTML for the catalogue and reader
  routes. The adapter parses those public pages, paces requests, and stops
  on a challenge or access error. Search filters the first three public latest catalogue pages
  locally. The deployed robots policy excludes automated use of the search
  and WordPress REST routes. The REST index showed standard WordPress
  namespaces and no manga-specific routes. Requests for public page images
  carry the chapter origin under its declared referrer policy. The adapter
  sends no session cookies. The optional source-specific maturity preference
  is described below. See [Toonily's terms](https://toonily.com/terms/),
  [robots.txt](https://toonily.com/robots.txt), and
  [HakuNeko's Madara-based Toonily reference](https://github.com/manga-download/hakuneko/blob/master/src/web/mjs/connectors/Toonily.mjs).
- **NHentai.** The homepage returned a Cloudflare 403. The site's public v2
  API root, OpenAPI spec, CDN configuration, and empty search returned JSON.
  The docs permit anonymous read access for the adapter's operations and
  offer account-generated keys for authenticated operations. The adapter
  uses the anonymous path, honors HTTP 429 cooldowns, and validates image
  origins. See the [official v2 API docs](https://nhentai.net/api/v2/docs)
  and [OpenAPI spec](https://nhentai.net/api/v2/openapi.json).
- **MangaDot.** The safe-rated title page includes a bounded chapter preview.
  The public English metadata request to
  `/api/manga/<id>/chapters/list?lang=en` returns the complete upload list.
  The adapter preserves multiple uploads of the same chapter number and
  their group credits. If the route is unavailable, the existing preview
  remains available and is labeled partial. The chapter reader supplies a
  signing field alongside image references. The app stops at this boundary
  until a supported signing workflow can be verified. See the
  [MangaDot FAQ](https://mangadot.net/page/faq) and
  [Keiyoushi MangaDot extension](https://github.com/keiyoushi/extensions-source/blob/63529618ed3ade0065a03adca950abb17e1c51f6/src/all/mangadotnet/src/eu/kanade/tachiyomi/extension/all/mangadotnet/MangaDot.kt).
- **Comix.** The homepage and title pages include public `initial-data`.
  Manga3DS filters the homepage catalogue to safe-rated titles, then uses
  the public title response for synopsis and publication details. The
  browse HTML shell has no server-rendered search results. The reader API
  expects site-specific signing. See the
  [Keiyoushi Comix extension](https://github.com/keiyoushi/extensions-source/blob/63529618ed3ade0065a03adca950abb17e1c51f6/src/en/comix/src/eu/kanade/tachiyomi/extension/en/comix/Comix.kt).
- **MangaFire.** Its homepage returned 200 with a JavaScript application
  shell and no catalogue rows. The catalogue request returned HTTP 403
  with a JSON missing-token response. The public extension reference
  identifies request signing and an interactive challenge step. See the
  [Keiyoushi MangaFire extension](https://github.com/keiyoushi/extensions-source/blob/63529618ed3ade0065a03adca950abb17e1c51f6/src/all/mangafire/src/eu/kanade/tachiyomi/extension/all/mangafire/MangaFire.kt).
- **MangaDex and Atsumaru.** These adapters continue to use their existing
  public data interfaces. MangaDex uses the
  [documented MangaDex API](https://api.mangadex.org/docs/).

## Reproduce the checks

```sh
scripts/test-web-sources.sh
scripts/test-web-sources.sh --fixture
scripts/test-web-sources.sh --live
scripts/test-web-sources.sh --live toonily mangadot
make test net-test url-test viewport-test reader-scale-test aot-reuse-test
make arm-js-test
make reader
```

The fixture run uses the production QuickJS runtime and native image decoder.
It covers two ordered page URLs and a 1×1 synthetic
PNG each for Toonily and NHentai, NHentai's rate-limit cooldown, and cancellation of a paced
Toonily request followed by a retry. The Toonily fixture checks both the CDN
referrer and a page that opts out of sending it. The MangaDex fixture
checks the returned CDN base path, the 4 MiB limit fallback and HTTP 403
handling. The loader test covers default 18+ locking, fixed source slots,
manifest and script overrides, disabled or invalid entries, bundled fallback,
and blocked source handling. Host dependencies can be
supplied with `HOST_JANSSON_CFLAGS`, `HOST_JANSSON_LIBS`,
`HOST_IMAGE_CFLAGS`, and `HOST_IMAGE_LIBS`.

### DroidDeck results, December 10, 2026

Representative host timings include the adapter and network processing and
vary with site responses. They do not measure New Nintendo 3DS performance.

| Source | Observed result |
| --- | --- |
| MangaDex | Official test title, 326 English chapter records, one 960×1378 page decoded (324,010 bytes) |
| Atsumaru | 20 popular, 20 latest, and one search result (169–358 ms) |
| MangaDot | 275 English upload rows for 130 chapter numbers (626 ms), up from the 30-row preview. Signed delivery refused (373 ms) |
| Comix | 47 popular, 24 latest, and 62 local search results. Title details loaded in 79 ms |
| Mgeko | HTTP 403 Cloudflare challenge (203 ms) |
| Toonily | 18 popular, 24 latest, one local search result, 78 chapters (461 ms), and 15 public page URLs (641 ms) |
| MangaFire | HTTP 403 site API token required (197 ms) |
| NHentai | Live v2 search for a synthetic query returned zero matches (180 ms) |

Live image decoding used the official MangaDex test chapter. The Toonily
live run fetched chapter metadata without requesting the listed images.
The NHentai live run used an empty-result query. Reading via either new
adapter still needs an authorized live image test.

### Earlier combined CIA installation

The physical New Nintendo 3DS accepted the 1,987,520-byte CIA and listed
Manga3DS under title ID 000400000FF4A400. The CIA SHA-256 is
`48824ec110a0b45c1b94ca293d80ec248b39d5e7d2c7ba5138fc3d40163bb689`.
The compatibility and playback tests above ran on DroidDeck.

### Web-source-only CIA

The December 10, 2026 web-only build produced a 1,848,256-byte CIA.
The source matrix, fixture checks, and reader regressions passed on DroidDeck.
The linked reader executable contained the QuickJS web runtime and lacked
the registry, APK converter, and legacy fixture entry points. This build
was verified locally for the branch and left uninstalled.

### Console follow-up, December 10, 2026

The installed December 10 combined build logged catalog operations that
timed out at 45 seconds in the JavaScript URL query serializer, before the
first HTTP request. The web build now uses the runtime's built-in UTF-8
percent encoder and applies a batch of query mutations when the URL is read.
The ARM11-emulated test checks 100 repetitions of the MangaDex form query.
The normal runtime test covers the exact URL, multiple keys, duplicate
values, non-ASCII text, and query deletion.

The console also logged 403 responses after successfully loading the
Toonily chapter list and page metadata. On DroidDeck, using HTTP/1.1 and
TLS 1.2, a HEAD request to the listed JPEG returned 403 without the chapter
origin and 200 with it. The public chapter response declared
`strict-origin-when-cross-origin`. The adapter now carries that origin
on the image request where the policy allows it. The live probe transferred
headers. The synthetic runtime test fetched and decoded both images.

The latest DroidDeck suite decoded the official MangaDex test page at
960×1378, fetched 12 Atsumaru chapters and 37 page URLs for the sample
title, and confirmed the 275-row MangaDot list. Atsumaru's catalogue now
filters to safe comics and its chapter screen reports truncated lists.
The source matrix also confirmed that Mgeko still presents a Cloudflare
challenge, MangaFire's catalogue expects a site token, and Comix and
MangaDot still lack verified signed reader access. The web-only CIA was
built locally. The subsequent TLS 1.3 build was installed and tested below.

### TLS 1.3 on New Nintendo 3DS, December 10, 2026

The web-only build installed as title `000400000FF4A400`. The CIA was
1,967,040 bytes. Its SHA-256 was
`a0c06eb070de131ed52987280bf2d9174c1e959aa740491c42a9ab4bba89fb6d`.

MangaDex had rejected this console's previous TLS 1.2 requests with a
`protocol version` alert. The installed TLS 1.3 build loaded the first
30 entries of the live catalogue in 1.30 seconds. On the console, the
official test title returned search results in 1.15 seconds, chapters in
2.70 seconds, and the chapter's page list in 0.99 seconds. The actual
page fetched and decoded in 1.01 seconds and rendered in the GPU reader.
A temporary SD adapter selected the official test title and chapter. It
used the bundled adapter's network and image code unchanged. These
timings are from a single Wi-Fi test run.

A second console test used the bundled adapter and Nintendo keyboard.
The live catalogue took 1.36 seconds, the `official te` query took
0.65 seconds, and the chapter and page lists took 2.65 and 1.04
seconds. The official page fetched and decoded in 1.05 seconds.
SELECT switched the display to 800 pixels, and A rotated the page
in the GPU reader.

To reproduce, open MangaDex, search for `Official "Test" Manga`, and
select English chapter 69, `testing img quality`. The host command
`scripts/test-web-sources.sh --live mangadex` locates this chapter by
ID and confirms the same 960×1378 page from a 324,010-byte download.
MangaDex's adapter preserves the full base URL from the API and tries
the official Data Saver image
if the original exceeds 4 MiB and the API supplies a matching alternate.
The DroidDeck fixture verifies that an HTTP 403 never triggers that
fallback.

| Source | New Nintendo 3DS result | First catalogue | Chapters or details |
| --- | --- | ---: | ---: |
| Atsumaru | Catalogue and chapter list | 1.11 s | 0.61 s |
| MangaDot | Catalogue and chapter list | 1.42 s | 0.70 s |
| Comix | Catalogue and title details | 1.49 s | 0.25 s |
| Toonily | Catalogue and chapter list | 2.59 s | 2.31 s |
| NHentai | Catalogue | 1.06 s | — |

The matrix stops at public metadata for the sources above. Mgeko's
browser challenge and MangaFire's token requirement were confirmed on
DroidDeck. MangaDot and Comix remain partial because their reader
delivery requires signed requests and a supported native signing
workflow could not be verified.

## HOME Menu shutdown regression (2026-12-10)

The reader now checks APT close state before starting additional work,
restoring keyboard framebuffers, rendering, swapping buffers or waiting
for VBlank. GPU shutdown deletes the render target before releasing its
textures; it no longer calls C3D_FrameSync during shutdown, since Citro3D
VBlank callbacks may already be disabled following HOME suspension.
This follows the previously verified Ani3DS shutdown fix (1bc56ce).

Physical New 3DS tests: HOME -> Close from the source menu, START from
an open catalogue, and HOME -> Close while the GPU reader displayed the
MangaDex official test page with the 800-pixel display enabled all
completed successfully. The APT close tests logged `APT requested close`
and `Clean exit`. A temporary local adapter selected the official test
manga/chapter; it was removed afterwards. The bundled adapter and all
reader scaling code remain unchanged. The viewport and prefilter host
regression tests also passed. Closing during an in-flight network request
was not specifically verified in this run.

## Graphical source interface

The CIA boots directly into a native dual-screen graphical source picker.
All eight configured entries keep their existing status and age settings.
MangaDex, Atsumaru, MangaDot, Comix, Toonily and NHentai have separate
source-inspired themes and catalogue layouts. The remaining unavailable
sources are identified in the picker. These are native adaptations for
the 3DS screen sizes, not browser copies or claims of complete website
feature parity.

For safe-rated catalogues where cover metadata is exposed, the bundled
MangaDex, Atsumaru, MangaDot and Comix adapters return public thumbnail
URLs. A cancellable worker retrieves only the currently visible group,
downsizing the covers into a bounded 12-entry in-memory cache. Cover
requests are lower priority than reading and explicit navigation.
The UI shows a neutral placeholder if a cover is missing or fails.
Age-restricted source settings are unchanged; these catalogues use
neutral graphical cards without thumbnail downloads.

Controls:
- D-pad or touch: browse/select a source or item; A or a row tap opens it.
- SELECT (or the Sources touch button): return to the source picker from
  catalogue, chapters or the reader.
- X: catalogue search using the Nintendo keyboard, or reload sources in
  the picker; Y: switch popular/latest, or content settings in the picker.
- L/R: catalogue pages, chapter list jumps, or reader page turns.
- X on chapters: switch Page/Strip; select a chapter to open directly.
- Strip reader: Up/Down or Circle Pad scroll across consecutive pages.
  Tap the reader mode button or press L+R together to switch modes.
- Reader: X/Y zoom, A rotate, ZL fit, ZR direction. 800px is automatic on
  supported hardware; the manual display toggle has been removed.
- Toonily catalogue: ZL or the NSFW touch control toggles its separate
  site preference after the global age-restricted-source opt-in.
- B: back; START: close. The existing HOME Menu shutdown guards remain.

The graphics menus use native framebuffers, keeping the GPU manga
renderer and scaling algorithm unchanged. The bundled bitmap font
is generated from DejaVu Sans; see assets/DejaVu-COPYRIGHT.
Latin-1 characters are supported; other scripts currently use fallback
characters. Regenerate the font with scripts/gen-ui-font.py and Pillow.

Run make ui-test for theme differentiation, touch mapping, and framebuffer
bounds checks.

Physical UI verification (2026-12-10): live catalogue screenshots for
MangaDex, Atsumaru, MangaDot and Comix show their decoded covers and
source-specific layouts. The system keyboard opened and returned
successfully. The final build booted into the picker; a single source tap
opened the test catalogue. The official MangaDex test page displayed in
GPU mode at 400 and 800 pixels, and SELECT returned directly to the
picker with normal screen width restored. The temporary test adapter was
removed. Host UI, source-loader, viewport and prefilter tests passed.
The additional live host test command timed out during its rebuild;
this is not recorded as a passed end-to-end host test.

## Wide-only display and catalogue refinement (2026-12-10)

On hardware with an 800-sample top display, all application screens now
use wide mode, including the picker and source catalogues. Text uses a
separate horizontally oversampled font atlas and cover samples are
rendered across the full width. The keyboard temporarily switches to
the format required by the system applet, then restores wide mode.
2DS and New 2DS XL retain their supported display width. The reader's
GPU scaler and SELECT source-switch behavior are unchanged. A 20-second
bounded worker join protects against indefinite network shutdown stalls.

MangaDot now uses the public /api/search JSON catalogue interface with
the website's sortBy, sortOrder, language, safe-rating and cursor
parameters. The HTML fallback is limited to the first page because
it ignores cursors. The adapter stops on access restrictions instead of
retrying them through another route. Live safe catalogue tests returned
28 unique entries on each of the first two pages, with no overlapping IDs.
Popular, latest and search returned 28, 27 and 24 entries respectively;
the complete English test chapter list returned 275 rows. Title details
now include a bounded plain-text synopsis. Signed image delivery remains
unsupported.

Toonily has a separate persistent NSFW display preference, off by default,
available only after the existing age-restricted source opt-in. Changing
it discards the old catalogue and reopens the adapter. The ordinary site
preference is sent only to its own origin; no session authentication or
challenge bypass is performed. The HakuNeko public connector is the
technical reference. The default omits the preference. The on/off UI and
request scoping passed synthetic tests on host and hardware; whether the
current live website honors the preference has not been verified. Search
remains local to the latest catalogue, and public pagination recognizes
the site's standard next-link classes.

NHentai now validates API response shape, pagination and title fields and
rejects blacklisted gallery metadata. Synthetic non-adult fixtures verify
the existing flow and rate-limit handling. The live empty-result query
passed. Live gallery/image rendering remains unverified.

Physical checks: startup picker and MangaDot catalogue page 1 and 2 at
800px; Nintendo keyboard and return to 800px; synthetic Toonily preference
off/on/off, then removed its temporary SD adapter and test preference.
The official MangaDex test page initialized directly at 800px (four
GPU tiles); SELECT returned to the picker without changing its width.
The temporary test adapter was removed.
Host UI, scaling, viewport and source-loader regression tests passed.


## Source resilience and native AVIF (2026-12-10)

Atsumaru now validates individual catalogue and chapter rows, filters duplicate
and locked chapters, provides synopsis and group metadata, supports up to 10,000
chapter rows, and pauses for one minute after HTTP 429. Comix merges repeated
homepage entries across sections, supports alternate-title matches and richer
title details, and refreshes the homepage cache after one minute. MangaDex
deduplicates chapter IDs and reports incomplete feeds at its existing 1,000-row
fetch ceiling.

Live DroidDeck checks: MangaDex official test image decoded, Atsumaru returned
12 chapters and 37 page URLs for the test title, MangaDot returned 275 English
chapter entries, and Comix returned public title details. Mgeko still returns
HTTP 403 browser challenge; MangaFire still requires a site token. Comix and
MangaDot signed reader delivery remain unsupported.

The physical New 3DS Atsumaru test initially failed with Unsupported public
image format: the selected safe-rated title used AVIF pages. After integrating
libavif/dav1d and accepting the public CDN AVIF paths, the same source opened
its chapter and decoded three consecutive pages successfully. The logged
fetch-plus-decode times were 4.612, 3.207 and 2.866 seconds. The GPU reader
reported 60.1 FPS for a 120-frame scrolling sample (23 intervals over 20 ms).
The previous scrolling pipeline is unchanged. This is not a comprehensive
test of all AVIF variants or Old 3DS.

### Decoder and source follow-up (2026-12-10)

- Atsumaru uses explicit page numbers when they form a unique contiguous
  sequence; otherwise it preserves the service's response order. AVIF
  cover paths are accepted by Atsumaru, MangaDot and Comix.
- MangaDot invalidates stale downstream cursors, detects cursor cycles,
  enforces a one-minute cooldown after HTTP 429 and propagates cancellation.
  Signed delivery remains unsupported.
- The PNG decoder now handles Adam7 interlacing using bounded scratch
  storage. Host UBSan regressions compare interlaced and ordinary PNG
  output byte-for-byte, including scaled output. Synthetic AVIF tests
  check dimensions, color, scaling and malformed input.
- Live metadata regressions passed on DroidDeck for Atsumaru, MangaDot
  and Comix. The rebuilt CIA installed on the New 3DS and read consecutive
  Atsumaru pages successfully (2.511 and 2.827 seconds fetch plus decode).
  A 41-frame scroll sample reported 59.7 FPS, with eight intervals above
  20 ms. Returning to the source picker and closing via START worked.
  Interlaced PNG was verified on the host, not separately on hardware.

## Comix reference investigation (2026-12-11)

The current Keiyoushi Comix extension separates catalogue, chapter selection,
deduplication and page loading. Yomu's public release documentation likewise
describes signed API requests and an interactive browser fallback. Its public
repository does not expose a directly portable Comix implementation in the
inspected source tree.

Live ordinary HTTPS requests to the Comix homepage and title pages returned
public bootstrap JSON. The title response includes firstChapterUrl and
latestChapterUrl; the adapter now validates, deduplicates and labels these
as metadata-only chapter previews. A reader bootstrap contains manga and
chapter IDs but no page images. Unauthenticated catalogue, chapter list and
chapter detail API probes each returned HTTP 403 with code missing_token.
The adapter does not generate or circumvent the required access token.

The public parser skips malformed query keys and enforces a 60-second
cooldown after HTTP 429. Native QuickJS live regression: 45 popular titles,
25 latest titles, 61 local search matches, two preview chapters and verified
reader identity. Full chapter enumeration and image delivery remain
unsupported. Automated fixture and UI tests passed.

References:
- https://github.com/keiyoushi/extensions-source/tree/main/src/en/comix
- https://github.com/Smexhy/yomu-aidoku-sources

## Three-source reliability follow-up (2026-12-12)

- MangaDot: validate public unsigned chapter metadata and image origins;
  accept an absent optional signing field, reject protected chapters,
  malformed chapter counts and cross-origin image URLs. Live catalogue
  and metadata tests returned 28 popular, 28 latest, 24 search entries
  and 275 English chapter entries. The current reader bootstrap requires
  signing and was correctly rejected. The site's public changelog
  explicitly documents anti-scraping image protection, so the protected
  delivery path remains unsupported.
- Toonily: bounded public archive search over up to three pages, deduplicate
  matches, cache up to eight catalogue pages for one minute, tolerate
  malformed links and common lazy-image attributes, recognize AVIF
  references and reject non-image responses. Its ordinary popular and
  first two latest archive routes returned HTTP 200 on HEAD checks.
  The tests use synthetic non-adult pages and do not establish live image
  delivery.
- NHentai: deduplicate list entries, retain valid gallery metadata after
  a failed request, validate page numbers before committing a gallery,
  refresh CDN metadata after five minutes and validate image responses.
  The official API returned an empty result for a synthetic query.
  Gallery and image handling was verified only with synthetic non-adult
  fixtures, not a live gallery.
- All existing source regression tests passed, including two-page
  download/decode fixtures and MangaDex data-saver fallback. The three
  adapters remain marked partial; full live reading is not established.
