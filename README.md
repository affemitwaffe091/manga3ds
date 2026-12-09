# Manga3DS

Experimental native Nintendo 3DS manga reader, targeting both Old and New 3DS.
Historical first milestone: an unmodified Tsuyoushi manga extension in QuickJS-ng with
an actual HTML/CSS selector engine and deterministic, synthetic HTTP responses.
The initial runtime probe has since progressed to a functional reader on New 3DS.

## Build
Requires devkitPro/devkitARM, libctru, Citro2D/Citro3D, a native C compiler, Python 3, Node/npm.
The DroidDeck checkout has an independent QuickJS checkout at deps/quickjs.
For a new checkout:
    git clone https://github.com/quickjs-ng/quickjs.git deps/quickjs
    git -C deps/quickjs checkout dce8c0bb3b5ddbfbae05c4cd5c1345b05719c0df
    npm ci
    make test
    make
Output: build/manga3ds.cia (native CIA reader). The Makefile also requires the
listed makerom, bannertool and native portlibs dependencies.

## Compatibility probe
- Tsuyoushi format mangareader-kei/1; no changes to the downloaded extension.
- Fixture: en.darklegacycomics version 0.1+be3282, from published registry.
- SHA256 be3282ebfb688984c85195ebe62ceb1a10dbb40bce87c7ebe664fb568aba22e2.
- Source code reference: https://github.com/kirielios/tsuyoushi/tree/ffc431a6731c806680ebf7dd9498790c544ccd99
- Cheerio slim (HTML and CSS selectors), WHATWG URL, basic Headers and UTF-8.
- Test: catalog, search, details, chapter extraction, image URL resolution and
  image response bytes using local synthetic data; no live content is fetched.
- 12 MiB QuickJS allocation limit for Old 3DS, 24 MiB for New 3DS.
  These are experimental caps, not measured console budgets.
- No MVD, New 3DS CPU boost, or New 3DS-specific dependency.

## Next milestones
1. Implement bounded HTTPS host with TLS validation, redirects, request deadlines,
   cookie isolation, and cancellable jobs, with no arbitrary filesystem access.
2. Registry parsing, opt-in extension installation, source browsing and search.
3. JPEG/PNG/WebP decoder and tiled texture renderer, with SD cache, size limits,
   portrait/landscape, 800px on compatible screens and ordinary mode elsewhere.
4. Reading history and chapter progress; test Old 3DS independently.
5. CIA packaging with a separate title ID after the runtime is verified.

Do not execute extensions from unknown sources by default. The probe does not
include network access, image descrambling, browser challenge handling, image
decoding, or full web APIs. Only test with authorized content.

Upstream Tsuyoushi license and notice are retained in fixtures/. QuickJS and
npm dependencies retain their own licenses. Review distribution notices before
public release. No changes were made to Luna3DS or Ani3DS.

## Initial verification
DroidDeck native host test: PASS with 12 MiB QuickJS cap, 3,702,848 bytes
live JS allocation at completion (not peak or total application RAM).
ARMv6K cross-compile and 3DSX packaging: PASS.
This initial section describes the historical probe; later New 3DS reader and AOT
hardware verification is documented below. Old 3DS remains unverified.
The Intl shim currently supports English/UTC only; unsupported locales and
time zones are rejected explicitly.

## Keiyoushi APK conversion development branch

The CIA reader now has an experimental native APK-to-JavaScript AOT
preparation path. It reads the official current protobuf extension
index, converts selected simple methods from original APKs on-device,
and runs them in a restricted QuickJS context. The first authenticated
Dark Legacy Comics ABI profile supports end-to-end live reading on New 3DS;
other APKs still require broader compatibility work. The existing Tsuyoushi reader is retained as a
legacy fallback. See [the implementation and remaining milestones](docs/KEIYOUSHI-AOT.md).

## Native reader

GPU tiled rendering, fit-to-width and full-page modes, a touch overview,
New 3DS next-page preparation and persistent chapter progress. See
[reader architecture, controls and tests](docs/READER.md). Technical
reference: [3dslibris](https://github.com/RigleGit/3dslibris).
