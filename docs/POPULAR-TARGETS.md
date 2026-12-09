# Popular manga platform compatibility matrix

2026-12-09. The development priority is now 20 substantial licensed or
creator-publishing manga/manhwa platforms with original Keiyoushi APKs
present in the current repository. This is a practical test cohort, not
a verified global traffic ranking. Selection prioritizes well-known active
platforms and varied architectures rather than historical single-comic
sites. WEBTOON and MANGA Plus in particular are prominent by downloads
and search demand. Availability is regional; an HTTP 2xx homepage does
not prove a working manga API.

Tests use original signed APKs, public/free samples only, and do not
attempt to circumvent login, payment, region, or access restrictions.
The existing webcomic tests remain regressions, not the primary target.

| Target | Homepage HTTP | Metadata variants | Reading |
| --- | ---: | ---: | --- |
| WEBTOON | 200 | 7 | Live catalogue (English) |
| MANGA Plus | 200 | 9 | Not yet verified |
| VIZ | 200 | 2 | Not yet verified |
| K MANGA | 403 | 1 | Not yet verified |
| Manga UP! | 200 | 1 | Not yet verified |
| Comikey | 200 | 5 | Not yet verified |
| MangaToon | 200 | 8 | Not yet verified |
| WebComics | 200 | 5 | Not yet verified |
| Manta | 200 | 2 | Not yet verified |
| Tappytoon | 200 | 3 | Not yet verified |
| Lezhin | 200 | 4 | Not yet verified |
| Piccoma | 200 | 1 | Not yet verified |
| Alpha Manga | 202 | 1 | Not yet verified |
| Mangamo | 200 | 1 | Not yet verified |
| MANGA Plus Creators | 202 | 2 | Live reader pass (English, New 3DS) |
| NamiComi | 200 | 28 | Not yet verified |
| Manga Draft | 403 | 1 | Not yet verified |
| Manga Club | 200 | 8 | Not yet verified |
| Voyce.Me | 200 | 1 | Not yet verified |
| Toonsutra | 200 | 12 | Not yet verified |

All 20 original APKs downloaded, authenticated and passed production
metadata validation in QuickJS on DroidDeck (102 source variants).
Eighteen homepages returned 2xx; K MANGA and Manga Draft returned 403.
HTTP status is recorded, not treated as proof of a defunct service.
Subsequent live catalogue and reader results are recorded below.

## Development changes

The native factory analyzer now recognizes bounded straight-line R8
source factories using byte-selector constructors, high register moves,
object aliases, no-argument subclass constructors, filled reference
arrays or explicit array stores. It derives the selector field from the
original constructor and compiles the original getters with only this
validated integer seed. It rejects unsupported factory shapes and
uninitialized state rather than executing arbitrary Android code.
Source name, language and base URL must match the registry source
identities; the extension package display name need not match a
concrete source name (e.g. VIZ). Registry content filters are unchanged.
The source factory metadata screen does not imply a usable reader.

## Reproduction

Run from the repository root:

```sh
python3 scripts/fetch-popular-targets.py
scripts/test-popular-targets.sh
scripts/test-popular-native.sh
```

The first command downloads the current upstream index and original
APKs into the ignored build directory, checks public homepage
reachability, and records the matrix. The second authenticates the
APKs and runs generated getter JavaScript in Node. The third uses the
actual production preparation path and QuickJS runtime. Host
dependencies are the same as the existing reader test scripts.

Next priorities: source factory selection for live reading, native
constructor/lazy state, Kotlin serialization and protobuf schemas,
shared HTTP URL builders and preference APIs. Count a target as a
successful reader only after live catalogue, chapter list, page list
and at least one publicly accessible image decode succeed; validate
on physical N3DS hardware separately.

## Live factory reading milestone

The 20 original APK metadata regressions remain green. The first
English variant of WEBTOON v1.6.5 returns 30 live catalogue titles
(hasNextPage=true). MANGA Plus Creators v1.6.2 returns 30 live catalogue
titles; a public creator-published chapter returns 57 pages, and its
original image request downloads a 492224-byte image decoded at
1280x1813. These were verified using the production preparation,
QuickJS, native HTTPS and image decoder on DroidDeck. Run
`scripts/test-popular-native.sh --live` to reproduce.

The language list now accepts A on supported APK versions to open the
selected concrete source. The APK is downloaded and authenticated again;
the selected variant is resolved from the original DEX, source identities
are revalidated, and ABI bindings remain pinned by package/version and
both APK/DEX digests. The reader session is retained on the worker only.
WEBTOON remains catalogue-only, and both catalogues expose only their
first page for now. MANGA Plus Creators supports the reader path; only
the English variant and a single free chapter's first image were tested.
One-based original page indices are preserved in requests and validated
against the array position for that reviewed profile.

The new JSON decoder runs original Kotlin generated deserializers:
descriptor initialization, named field indices, int/string/boolean
fields, nested generated serializers, array-list serializers, and
lazy callbacks. It binds the reviewed APK's injected Json service to
a bounded decoder, ignores unrecognized keys, and rejects missing
required fields and incompatible primitive types. Encoding, general
serialization formats, polymorphism, and full Android dependency
injection are not implemented. Reversed mutable list support is a
read-only view; mutation fails rather than silently changing a copy.
All prior Java/Kotlin, signature and Dark Legacy reader tests passed.

Physical New 3DS verification: installed CIA (1,946,560 bytes), opened
MANGA Plus Creators, selected English, loaded 30 catalogue titles, one
chapter (#001), 57 pages, and rendered page 1 using the existing GPU
reader. All corresponding worker operations returned success. The
full chapter and Spanish variant have not yet been exhaustively tested.
