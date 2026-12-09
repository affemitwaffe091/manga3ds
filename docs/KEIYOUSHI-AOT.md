# Keiyoushi APK AOT backend (experimental)

Goal: convert downloaded, unmodified Keiyoushi APKs on the console into
JavaScript for QuickJS-ng. Keep the existing native Manga3DS CIA, native
HTTPS, image decoders and reader UI. No Kotlin compiler, Android VM,
external conversion server or manual per-extension port is required for
the intended architecture.

## Implemented in milestone 1

* Native bounded gzip/protobuf decoder for the current upstream
  `index.pb`. The legacy JSON index is now a migration placeholder.
  The current snapshot (2026-12-08) contains 1,726 APK entries, 627 marked
  SAFE. The experimental browser deliberately excludes mixed, NSFW,
  unspecified and malformed entries. URLs are restricted to official
  Keiyoushi GitHub release APK paths.
* APK ZIP/CRC extraction and binary Android manifest handling (adapted
  from our AnimeTail3DS network-development parser; GPL-3.0 notice
  retained in `src/kei_apk.*` and `docs/GPL-3.0.txt`). Rejects
  multidex, unsupported compression, malformed metadata, mismatched
  package/version. Publisher verification was added after the initial hardware test (see below).
* Native C method-level DEX-to-JavaScript AOT compiler. Generates actual
  control-flow code from original DEX instructions; it does not embed an
  interpreter or a hand-written provider. Supported subset: move,
  integer constants/arithmetic/comparison/branches, return,
  const-string and MUTF-8 escaping. Limits: 4 MiB DEX, 4,096 code units,
  256 registers, 256 KiB output per method, 100,000 generated steps.
  Only selected concrete methods are compiled. Unsupported opcodes,
  exception handlers, unsupported signatures and invalid branch targets
  fail closed. No general DEX verifier or full Java type semantics.
* UI integration: select Keiyoushi APKs, search/filter, select an APK;
  download the original release, compile the manifest entry class's four
  simple getters (name, language, base URL, supportsLatest), execute
  them in a dedicated 2 MiB QuickJS context with no native capabilities.
  Check result identity against registry metadata. Save an atomic
  metadata-only probe record under `sdmc:/3ds/manga3ds/kei-aot/` with
  ABI, APK SHA-256, version, source and generated code. The hash identifies
  the APK, not its authenticity. The record is NOT an installed reader
  extension and is not reused as a trusted runtime bundle.
* Existing Tsuyoushi support remains as a legacy fallback; its installed
  sources and reader are not changed.

## Verification

Run `D8_JAR=/path/to/r8.jar scripts/test-keiyoushi.sh` on a Linux host
with cc, JDK, Node, zlib, libcurl and Jansson development files. The
script downloads the official index if absent and a SHA-256-pinned
Pepper&Carrot APK (v1.6.1, 106001). It checks real APK metadata getters
against expected output, synthetic D8-compiled integer branches,
overflow, string escaping, rejected constructors and truncated DEX.
The current real APK has 71,424 DEX bytes and a generated entry class
`Lkeiyoushi/source/Generated;`. Keiyoushi's current ABI includes
`KeiSource` and suspend methods: this is not the old Tachiyomi API.

## Initial requirements before real APK reader support (historical checklist)

1. Add class hierarchy and member resolution, field/object construction,
   invoke dispatch, arrays, wide/float values, exception handling and
   dataflow verification. Compile reachable dependencies ahead of time,
   with source IDs and explicit method descriptors (obfuscated names
   are normal).
2. Implement restricted Java/Kotlin, coroutine, Keiyoushi/Mihon model,
   HTTP, Jsoup and preference adapters. Bridge to existing native HTTP
   and HTML engine; no arbitrary Android APIs or filesystem access.
3. Compare catalogue/search, chapters, page URLs and decoded image
   output for an original, authorized comic extension against upstream.
4. Extend signature profile coverage, cache integrity, update/rollback, isolated sources,
   cancellation, unsupported-extension reporting and resource tests.
5. Test actual Old 3DS RAM/CPU budget separately. No release or general
   extension compatibility claim until end-to-end testing succeeds.

Distribution note: the new branch incorporates GPL-3.0-only code from
the user's earlier project; preserve its notices and resolve overall
project licensing before public binary distribution.

## Physical N3DS test (2026-12-08)

CIA build and direct remote AM installation succeeded. Launched from HOME
Menu using button input. Retrieved 627 entries from the live official
protobuf registry on the console. Selected Pepper&Carrot 1.6.1 and
downloaded, extracted, compiled and executed its original four metadata
getters entirely on the N3DS. UI displayed the expected name, URL,
language and latest-support flag. The SD cache record is 2,200 bytes,
with the expected APK SHA-256
`6c56a1d8d0ce201f5faa261de59ce35dacba5503be31a9bbdf8decc8a46ce21c`.
This proves the bounded preparation path on actual hardware, not
catalogue/chapter/image compatibility for converted APKs.

## GitHub development after the hardware metadata probe

The native emitter now handles signed Java longs in paired DEX registers,
including constants, overlapping moves, comparison, arithmetic and shifts.
Long arguments and return values use JavaScript BigInt at the method boundary.
The unmodified Pepper&Carrot APK's `getId()J` returns
`279282683217001983n`, above the exact integer range of JavaScript Number.
The reader's metadata cache schema and four-getter preparation path are unchanged.

Packed and sparse switch instructions compile to JavaScript switch statements.
The emitter checks table alignment, sizes, sparse key order and executable
destinations. It also recognizes the exact Java String methods `length()I`,
`isEmpty()Z` and `charAt(I)C` in normal and range virtual invokes. String
indices count UTF-16 code units. Invalid receivers and indices abort execution.
Virtual dispatch for APK-defined classes and catchable Java exceptions remain open.

The host regression includes the pinned APK and a D8 fixture covering long overflow,
unsigned shifts, narrowing, signed comparison, dense and sparse branches,
and indexing a surrogate pair. Run the existing host script, then run its
`build/keiyoushi/test.js` with the Makefile's pinned QuickJS revision to
compare against Node. These changes have only been exercised on the host.

### Proposed order for the next implementation

1. Index class definitions, declared fields and methods using full DEX descriptors.
   Start at one exported entry method and record reachable constructors and
   direct/static callees. Deduplicate by method ID and cap the number of methods
   and total emitted bytes per bundle. Report the first unresolved descriptor
   and referring method before evaluating any part of the bundle.
2. Add zero-initialized instance field slots keyed by declaring class and field,
   superclass constructor chaining, class initialization and bounded virtual
   target resolution. Test shadowed fields, overloads and overridden methods in
   D8 fixtures. Keep these pieces free of Keiyoushi types for AnimeTail3DS.
3. For one suspend entry, trace its generated continuation class, label field,
   saved locals and resume method. Verify immediate completion and suspension
   followed by resumption before connecting network operations. Switch lowering
   alone does not implement suspension.
4. Bind exact OkHttp, Jsoup and source API descriptors in a separate adapter
   layer. Exercise cancellation, response limits and parser errors using local
   responses first. Then compare a real catalogue, chapter list and page images
   with the same unmodified extension upstream.
5. Before reusing executable cache entries, establish a trusted publisher pin,
   verify APK signatures, and bind the cache record to the authenticated APK,
   compiler ABI and adapter ABI. On hardware, measure peak memory during
   extraction, conversion and execution separately, and test interrupted updates.

## APK object linking and chapter model verification (intermediate milestone)

The native emitter builds a per-entry worklist with up to 96 method IDs,
one shared 100,000-step execution budget and 256 KiB of generated source.
It resolves APK constructors, direct and static calls, superclass calls and
virtual overrides. Instance fields use their declaring DEX field ID. Primitive,
wide and reference fields default to zero. The converter rejects active class
initializers and unsupported external constructors. APK interface dispatch,
interface default methods, catch handlers and persistent static state are open.

The core accepts trusted property bindings. Manga3DS supplies six descriptors
for SChapter in `src/kei_bindings.h`. The pinned unmodified Pepper&Carrot
APK now compiles and executes its own chapter model conversion and
`getChapterUrl(SChapter)` in host QuickJS. This exercises an interface call,
an eight-register range constructor, instance fields, the APK's override of
getBaseUrl and Java StringBuilder. The URL test supplies a typed source
receiver and a sample SChapter. It does not initialize the complete Android
source, fetch a chapter list or enable APK reading in the UI.

The host suite also checks overridden and superclass methods, shadowed fields,
recursive dependencies, unsupported class initialization and incomplete chapter
models. Hardware verification of this milestone is pending.

## APK verification

Before reading the manifest or inflating DEX, Manga3DS verifies an Android
APK Signature Scheme v2 signature and the signed APK regions. The verifier
uses the certificate SHA-256 from the official repository metadata and the
public key SHA-256 extracted from the matching DER certificate. Certificate
rotation requires an explicit pin update. A single RSA PKCS#1 SHA-256 signer,
one certificate and comment-free single-disk ZIPs are supported. Other signer
profiles fail closed. Local file headers and compressed data must fit entirely
before the signing block. The archive digest in the cache still identifies the
exact download. Cache records remain metadata-only and are never executed.

Host tests use Pepper&Carrot 1.6.1 and xkcd 1.6.2, plus modified copies of the
Pepper&Carrot archive. Host builds need mbedTLS crypto headers and library
(`HOST_MBEDTLS_CFLAGS` and `HOST_MBEDTLS_LIBS` can override system defaults).
References: [publisher metadata](https://github.com/keiyoushi/extensions/blob/repo/repo.json)
and [Android v2 specification](https://source.android.com/docs/security/features/apksigning/v2).

## Kotlin suspension (intermediate milestone)

`dex_aot_compile_resumable` compiles an original Kotlin suspend entry and its
generated `ContinuationImpl` subclasses. A host-supplied descriptor selects
one no-argument suspend interface method. The returned function takes the
ordinary arguments and creates the final continuation. A synchronous result
has `done: true` and `value`. A suspended result has `done: false`, the
receiver, and one-shot `resume(value)` and `fail(error)` functions.

The generated code runs the APK's own label switch and spilled-field accesses
on resumption. Parent completion uses the compiled invokeSuspend methods and
shares the entry's instruction budget. This API has no built-in I/O. It
currently supports an explicitly bound suspension point, standard
ContinuationImpl frames and failure propagation for methods without DEX catch
handlers. It does not implement dispatchers, jobs, cancellation handlers,
exception recovery or a complete coroutine library.

`D8_JAR=/path/to/r8.jar KOTLINC=/path/to/kotlinc QJS=/path/to/qjs scripts/test-kotlin-aot.sh`
builds a Kotlin fixture, converts the DEX with the native compiler and runs
the generated JS. Host verification used Kotlin 2.1.20 and D8 8.6.27, with
two suspensions, nested completion, saved local values, repeated resumption
rejection, failure delivery, an immediate result and a tail suspension.

## Milestone 2: original APK catalogue on physical New 3DS (2026-12-09)

The first-party Keiyoushi Dark Legacy Comics APK (v1.6.1, 106001,
SHA-256 dfa1bc0e33951cc623be6957d0056bef270079e4fbaddf4953c4f47a927cb58f)
now produces its own catalogue using the native AOT compiler and pinned
QuickJS. The production preparation path verifies the v2 signature, checks
package/version, resolves public inherited methods from the manifest entry
class, and compiles the original getPopularManga suspend method and its
reachable dependencies. No provider-specific rewrite, DEX ID table, Android
runtime or server-side conversion is used. It returns two titles, /archive
and /specials/1.php, with author, thumbnail URL and status matching upstream.

Generic changes:
* Fix devkitARM uint32_t/unsigned pointer mismatch in the linker.
* One-dimensional int and reference arrays, filled-new-array/range,
  length, read/write, restricted type checks and bounded allocation.
* Per-bundle static fields and class initialization, including superclass
  initialization order, enum allocation/ordinal, and initialization-once
  semantics. Encoded static values, wide static fields, interface default
  initialization, arbitrary external superclasses and cycles are rejected.
  The state is local to one invocation, not persistent Java class storage.
* Exact trusted host descriptor bindings for external calls, allocation,
  static getters and casts. Java/Kotlin collections, enum entries and empty
  JSON maps are separate from Manga3DS SManga/MangasPage adapters.
* A stateless source receiver is derived from the APK's actual class
  hierarchy. This is explicitly NOT source initialization: its fields
  cannot be accessed. A suspend entry with no configured endpoint must
  complete synchronously. A source needing initialized fields, I/O,
  unsupported calls or exception handlers is reported unsupported.
* ABI 3 diagnostic records hold optional validated catalogue output, but
  readerSupported remains false. Cached generated code is not executed.
  The registry and result screens clearly distinguish a read-only converted
  catalogue from the existing functional native/Tsuyoushi reader.

Verification:
* scripts/test-keiyoushi.sh passes on DroidDeck (original signed APKs,
  tampered APK rejection, existing metadata/model tests, new arrays, bounds,
  superclass/static initialization and inherited receiver rejection tests).
* scripts/test-kotlin-aot.sh passes on DroidDeck with Kotlin 2.1.20 and D8;
  generated continuation fixture executed by Node.
* scripts/test-kei-catalog.sh passes on DroidDeck, using the original signed
  Dark Legacy Comics APK and the production QuickJS preparation path. The
  optional Pepper&Carrot APK remains a metadata-only fallback.
* Native CIA cross-build and AM installation succeeded. The real N3DS
  downloaded the live 627-entry registry, selected Dark Legacy Comics,
  verified and converted the original APK, displayed the two-entry catalogue,
  and wrote a 13,237-byte ABI 3 diagnostic record with the correct APK hash.
  The installed test build predates only the subsequent portable digest API
  change and superclass-cycle rejection hardening; the final CIA cross-build
  also succeeds. The existing reader was opened successfully before the new
  catalogue probe was integrated.

Next priority: construct real stateful source receivers and design explicit
bounded HTTP/HTML adapters, including a general suspension request/response
bridge. Test original chapter and page methods with local fixtures before
live networking. Do not equate this static catalogue success with arbitrary
Keiyoushi compatibility, search, chapter fetching, image playback or O3DS
support. OkHttp/Jsoup, exception handlers, full interface dispatch and
persistent source state remain open.

## Milestone 3: first end-to-end converted reader

The signed Dark Legacy Comics 1.6.1 (106001) APK now compiles its original
getMangaUpdate, getPageList and imageRequest methods in addition to the
metadata and catalogue methods. No source-specific scraping rules are
implemented in C or handwritten JavaScript. The generated DEX code supplies
the HTML selectors, request construction, chapter extraction, sorting,
deduplication, page URLs and image request.

This milestone deliberately gates the first live reader behind an exact
authenticated APK and DEX digest compatibility profile in kei_profile_dark.h.
It adapts the generated Keiyoushi framework client/await service and seeds
its concurrency map; it is not general source construction. Its request
bridge supports bounded public HTTPS GET with the existing TLS/network
checks. Cookies, arbitrary interceptors, cache semantics, arbitrary HTTP
methods and general asynchronous coroutine scheduling are not implemented.
The supported coroutineScope/async path is immediate-completion and runs
sequentially on the reader worker. Date conversion uses UTC. Other APKs
remain catalogue or metadata probes, and old 3DS live reading is disabled.

Compiler/runtime additions include bounded DEX exception tables and typed
Java exception dispatch (runtime/validation failures cannot be caught as
Java exceptions), const-class, extra numeric/string/collection operations,
explicit external-type bindings, authenticated receiver field seeds and
registered callbacks. The Java, HTTP and DOM bindings are separated from
the Keiyoushi models. Jsoup adapters implement a subset using the existing
HTML parser and URL resolver, not the complete Java API. Live converted
execution uses isolated QuickJS contexts with a 48 MiB N3DS heap limit.
Generated live methods remain in memory; no executable code is loaded from
the SD diagnostic cache. ABI 4 diagnostics are optional: failure to write
or replace a FAT cache record no longer blocks reading.

Host verification on DroidDeck:
* Existing signed APK, native AOT Java/exception, Kotlin suspension and
  authenticated catalogue regression tests pass.
* scripts/test-kei-reader.sh tests the signed APK with controlled HTML
  fixtures, including exception fallback, sorting, duplicate removal,
  special chapters and relative URL resolution.
* scripts/test-kei-reader.sh --live fetched 1,000 real chapters; first was
  "#1000: Reality Bites: Part Nine". The original page code returned
  https://www.darklegacycomics.com/comics/1000.jpg and the converted image
  request downloaded 772,959 bytes, decoded to 1008x2863 pixels.
* Native ARM11 CIA cross-build succeeded.

The next goal is generalizing the authenticated framework bindings beyond
one pinned APK: discover common framework structures safely, support source
initialization and broader Kotlin/OkHttp/Jsoup behavior, and test additional
unmodified sources. This milestone does not claim general Keiyoushi
compatibility or persistent installation of the converted extensions.

Physical N3DS verification (2026-12-09):
* The CIA downloaded and authenticated the APK from the live Keiyoushi
  index, converted the two-entry catalogue, and opened Dark Legacy Comics
  Specials. The original chapter method returned Fan Comic, Rover and
  Looking For Group. The original page method returned nine pages for Fan
  Comic. The reader displayed page 1 (1008x2387) and, using R, page 2
  (1008x2694), exercising the original imageRequest on each page.
* The original 45-second AOT deadline interrupted HTML parsing of the
  roughly 725 KB main archive on hardware. The subsequent build enables
  N3DS CPU speed-up explicitly and allows up to 180 seconds for isolated
  converted operations; per-request network timeouts still cap at 60
  seconds and cancellation remains available. The host live regression
  also passes with this change.
* After the CPU/deadline change, the main archive successfully completed on
  the physical N3DS: the chapter list displayed 1/1000, starting with
  "#1000: Reality Bites: Part Nine". The runtime trace reported 13,481,710
  bytes of QuickJS allocation and 17,374,520 bytes of total heap used at
  the end of archive evaluation (not peak usage). The archive was ready
  by the screenshot taken roughly 45 seconds after the request. Opening
  chapter 1000 returned one page, and the actual console displayed the
  1008x2863 comic image. The final CIA was installed and left in the reader.
  A repeat diagnostic cache save can still warn on FAT, but has no effect
  on the live session.

## Registry content preference (2026-12-09)

The Keiyoushi browser keeps the validated index in memory and shows safe
extensions by default. Y opens a separate content confirmation screen;
A explicitly enables mixed and NSFW entries until disabled,
B cancels, and Y disables the preference again. Entries have [Mix] or
[18+] labels. The opt-in is persisted on SD; absent or invalid records
select safe-only. A failed preference write is reported to the user.
X remains the independent name/language filter. No change to APK
authentication, trusted URL validation, or reader compatibility.

The default parser API still returns safe entries only. The explicit
all-category parser accepts only recognized warning values and otherwise
identical metadata constraints. The UI applies the selected preference
both when building the visible list and when selecting an APK.
The preference applies to Keiyoushi, not the legacy registry.

Host index regression: the retained upstream fixture has 1,726 valid
entries (627 safe, 609 mixed, 490 NSFW). Both parser modes reject truncated
gzip, unknown/missing warnings and untrusted download URLs. The reader
CIA cross-build passed.

## Shared authenticated reader profiles (2026-12-09)

The reader now selects a reviewed ABI profile by matching the original APK
and DEX digests, package, manifest entry and version. All conversion remains
native; common framework adapters are shared rather than duplicating scraper
implementations. Profiles seed only reviewed constructor/framework state.
The catalogue can use the same validated network adapters as the reader.
Callback compilation follows allocations instead of compiling unrelated
callbacks eagerly. Jsoup positional and absolute-attribute semantics,
collection methods, boxing, string operations and date/URI adapters were
expanded. Swords Comic's text-interceptor pages are rendered locally, with
bounded decoding and a public-domain 8x8 bitmap font; no HTTP request is
made to the synthetic text-interceptor URL.

Live production-path compatibility results on DroidDeck:
- Dark Legacy Comics: 1000 chapters, 1008x2863 decoded image; previously
  verified on physical New 3DS.
- Existential Comics: 684 chapters, 1000x1500 decoded image.
- Swords Comic: 1167 chapters, two pages (comic and local text), both
  decoded; comic image 1440x1800.

Reproduce using scripts/test-kei-compat.sh PACKAGE ORIGINAL_APK, with the
host dependency environment documented above. A batch of 24 safe sources
was screened, not all successfully converted. Only three are verified
end-to-end. Factory sources, initialized settings and source state, more
serialization/coroutine patterns and other DEX instructions remain open.
The target of twenty verified extensions has not been reached. The reviewed
profiles remain pinned to the tested versions; updates require review.
Existing Java/Kotlin, signature, catalogue and live reader regressions pass.

## Additional live reader compatibility

Saturday Morning Breakfast Comics v1.6.2 passed the authenticated APK
production reader path on DroidDeck: 7,996 chapters, three pages in the
latest chapter, all three decoded (including the local text page).
The shared runtime now supports float arithmetic (normal and /2addr),
UTF-16 String hashCode and equals, additional collection/string/date
operations, and a reviewed variant of the framework HTTP await ABI.
The Java, Kotlin, signature and original Dark Legacy reader tests pass.
Real Life Comics and Digital Comic Museum compile the four reader
methods in exploratory tests but are not enabled: the former returned
empty chapter lists for all tested years, and the latter returned HTTP
403. They are not counted as working extensions.
