# Native image reader overhaul

The Manga3DS web-source CIA uses the native image reader described here.
The hardware verification below also records earlier tests through the
legacy source and Keiyoushi APK entry points.

Technical inspiration: [3dslibris](https://github.com/RigleGit/3dslibris)
by Rigle and the original dslibris contributors, particularly its
fixed-layout tiled GPU renderer, touch overview and page preparation.
The Manga3DS implementation is independently written in C, using
libctru/Citro2D/Citro3D. No 3dslibris or MuPDF source was imported.

## Reader controls

* Select a chapter to open it directly at the saved page (or page one).
  The intermediate page-selection screen has been removed.
* X on the chapter list, or its mode touch button, switches between
  Page and Strip. Page is the launch default; the selection is retained
  for the app session.
* In the reader, tap the mode button on the bottom screen or press L+R
  together to switch modes without reopening the chapter.
* Page mode: fit-to-width (ZL toggles full-page fit), X/Y zoom,
  A rotates by 90 degrees, and D-pad/Circle Pad pan.
* Strip mode: hold Up/Down or use the Circle Pad to scroll vertically
  across consecutive pages at a fixed fit-to-width scale.
* L/R turn pages in both modes. ZR toggles right-to-left page navigation
  in Page mode. X held + Y toggles fit and A held + Y toggles direction
  on consoles without ZL/ZR.
* Touch the current page preview on the lower screen to move its viewport.
  B returns directly to chapters, SELECT returns to sources, START exits.
* 800-sample display is automatic on supported models.
* Successful page opens record per-chapter progress on SD, including
  strip transitions. Progress is page-granular, not a pixel offset.

## Architecture and bounds

* The same viewport geometry drives the GPU and CPU fallback paths.
* GPU RGB565 textures use a bounded tile grid with a one-pixel sampling
  halo, PICA200 Morton layout and linear filtering. A page is uploaded
  once; panning/zooming only changes draw geometry. The top-screen target
  is recreated when switching between 400 and 800 samples.
* GPU textures have a 12 MiB cap per cached page (two GPU texture
  sets in Strip mode) and reserve at least 1 MiB free linear memory. Allocation failures fall back to the CPU viewer;
  textures are freed when replacing or leaving a page. An unlinked GPU
  target is copied into the existing top framebuffer, avoiding interference
  with the bottom console's RGB565 framebuffer.
* One next page can be downloaded and decoded ahead on the existing
  worker, using the same source session and its existing request/image
  limits. It is enabled on New 3DS in either mode, and in Strip mode
  on other hardware. Pan remains usable while the next page is being
  prepared. On New 3DS, Strip also retains the immediately preceding
  page in RAM for reverse scrolling. Cache is RAM-only.
* Reading progress keys are hashes of source, title URL and chapter URL.
  Two alternating checked records retain the last valid save if a write
  is interrupted. Records with a changed page count are not resumed.
  No image or extension code is executed from the progress directory.

## Tests

- make viewport-test: geometry, portrait rotation, wide logical aspect,
  touch mapping, guarded framebuffer bounds.
- make reader-progress-test: stable keys, save/load, incompatible chapter
  lengths and interrupted writes.
- Host image decoder/viewport regression tests also passed with UBSan;
  ASan could not initialize in the DroidDeck address-space environment.
- CIA cross-build and hardware tests on physical New 3DS.

The reader does not yet include a full cover/favourites library, offline
chapter storage or CBZ import/export.
Old 3DS hardware tests remain outstanding.

Hardware verification, 2026-12-09:
* The authenticated APK reader displayed the nine-page Fan Comic with
  the new fit-width view, touch preview and next-page RAM preparation.
  Touch moved the visible viewport and a prefetched page was displayed
  without another network fetch at the time of the page turn.
* The shared GPU renderer was then tested through the built-in source:
  GPU tile upload/rendering, normal 400-sample mode, full 800-sample
  wide mode (screenshot 800x480 with doubled vertical samples),
  fit-to-width/full-page switching and right-to-left navigation.
  Corrected the ARM depth sentinel, wide projection double scaling
  and LCD mode presentation; enabled top double-buffering.
* The saved page 2 was selected automatically after an app restart and
  opening the same chapter again. Host live signed-APK regression
  continued to pass: 1,000 chapters, original image request and
  decoded 1008x2863 image.

## Sideways reading

At 90 and 270 degrees, fit-to-width uses the physical 240-pixel screen
axis instead of the 400-logical-pixel horizontal axis. Both ordinary and
800-sample modes retain the page's aspect ratio. New pages, rotation and
fit changes start at the original page top, with the perpendicular axis
centred when zoomed. Zoom steps are 25 percent and preserve the viewport
centre where bounds permit. Wide-mode switches preserve the logical pan
position, and pan speeds are normalized to logical screen pixels.

The viewport tests cover both sideways orientations, original top/bottom
pixel mapping, wide geometry, full-page fit, zoom and touch scrolling.
Host normal and UBSan tests pass; the CIA cross-build succeeds.

## Nintendo software keyboard capture fix

On the tested New 3DS, libctru 2.7.1's library applet capture crashed
with an ARM11 data abort at 0x1f4c7800 when opening SWKBD. Both dumps
11 and 12 resolve to aptConvertScreenForCapture. The application's
linear framebuffers were readable before the applet transition, but
the capture operation subsequently used an inaccessible VRAM address.
Refreshing LCD descriptors before launch alone did not resolve it.

The reader links a narrowly scoped wrapper for
GSPGPU_ImportDisplayCaptureInfo. During the synchronous SWKBD call only,
it returns validated application-owned linear framebuffer descriptors,
prepared in normal 400-sample mode. Other calls retain the original GSP
implementation. The renderer releases its GPU resources beforehand;
normal top double-buffering resumes after the applet returns.
The original Nintendo keyboard, including its locale and touch input,
is retained; no custom keyboard is included.

Hardware verification: opening X in the extension registry displayed
the original German Nintendo keyboard; entering "en" and confirming
returned to the registry with 228 matching entries. No new crash dump
was generated during this test. Manga search shares the same keyboard
function, but was not separately exercised in this test.

## Page download performance

Keiyoushi reader image requests can use three concurrent bounded HTTP
range transfers for the remaining bytes after a 64 KiB probe. All parts
must agree with the original strong ETag and exact Content-Range; the
ordinary GET remains the fallback for unsupported servers or invalid
parts. TLS validation, public IPv4 restrictions, cancellation and size
limits remain enabled. The per-reader connection pool is reused.
The page list prefetches the selected page after a short selection delay,
and returning from the reader preserves the displayed page in memory.
JPEG decoding writes directly into its final RGB buffer when no scaling
is needed. No resolution limit was reduced.

Physical New 3DS sample, MANGA Plus Creators, 2026-12-09:

| Page | Bytes | Single GET total | Range download total |
| --- | ---: | ---: | ---: |
| 7 | 565076 | 22468 ms | 13666 ms |
| 8 | 435349 | 17166 ms | 7812 ms |

These are individual live timings, not controlled throughput guarantees.
The measured JPEG decode time was about 170-192 ms. SOC reported an
8192-byte TCP receive buffer and rejected an attempt to enlarge it;
that unsupported setting is not applied in the final downloader.
The range-assembled page was byte-identical to an ordinary GET in the
host test (tests/net-image-test.c). Prefetch and rendering were tested
on the New 3DS.

### SpeedyFTP-inspired socket tuning

Reference: https://github.com/Octoblimp/SpeedyFTP at
c799e98482cb00b5ee95ce28cba62d0c1372dd6c (GPL-3.0). Its hardware
measurements suggest staying below 64 KiB socket buffers and avoiding
UI scheduling starvation. Independently adapted these ideas to our
HTTPS client: request a 32 KiB receive buffer, try 16 KiB if refused,
otherwise retain the default; allocate a 4 MiB SOC pool on New 3DS
with a 1 MiB fallback; temporarily prioritize socket servicing above
the UI, restoring the worker's priority for conversion and decoding.
No FTP implementation or disk worker is imported. TLS and the
validated image-range fallback are unchanged. The actual accepted
buffer size is logged in net-perf.log.

Physical New 3DS validation: SOC accepted 32768 bytes on the tested
HTTPS sockets. Same-page timings with the tuned buffers and existing
range downloader: page 7 (565076 bytes) 4813 ms; page 8 (435349 bytes)
2801 ms. The previous range-only build took 13666 and 7812 ms,
respectively. These are live observations, not controlled throughput
guarantees. Page 7 rendered correctly and page 8 prefetched successfully.
Host range equality and cancellation tests passed. No isolated benchmark
of each tuning parameter or old-model hardware test was performed.

### Two-stage anti-aliasing (Ani3DS-inspired)

Ani3DS uses an intermediate decoder output size for large video frames,
then linear GPU filtering for the final display size (vp/vp.c,
video_setup). For still manga images we independently adapt that
two-stage approach using an area-weighted RGB box prefilter rather than
the MVD video scaler, which can discard lines.

The reader selects independent power-of-two reduction factors for each
source axis from the actual physical framebuffer sampling density.
Original dimensions still determine viewport geometry. The GPU uses
the filtered texture for the final linear scale; the original decoded
page stays in memory. Panning reuses textures, and changing zoom or
rotation rebuilds them only when the reduction factors change.
Wide mode preserves additional horizontal detail. Odd dimensions use
exact area overlap weights, and existing tile halos prevent seams.
Allocation failure falls back to original-resolution textures.

Host checkerboard, odd-edge, rotation, zoom, wide-mode and viewport
tests pass, including UBSan for the prefilter.

### 800px scrolling cadence (New 3DS, 2026-12-10)

Top-screen panning now redraws independently of the bottom-screen minimap,
which updates at most every 67 ms during motion and once when motion stops.
The app's VBlank wait is retained; the redundant C3D_FRAME_SYNCDRAW wait
is removed while GPU queue synchronization remains enabled. Preview
sampling precomputes coordinates and writes contiguous framebuffer columns.

On the same physical New 3DS MangaDex page, the instrumented reader
reported 25.7 FPS, then 47.8 FPS without the extra VBlank, then 60.6–60.7
FPS after preview optimization. Each final directional sample covered
42 frames, with eight intervals over 20 ms. These are software
presentation-cadence measurements, not external display measurements;
frame pacing is not perfectly uniform. Horizontal/rotated performance
has not been separately established. Viewport, scaling and UI regressions
passed; normal START exit was confirmed.

## Native AVIF (2026-12-10)

The console build uses libavif 1.3.0 and dav1d 1.5.1, pinned to exact commits
in scripts/bootstrap-avif.sh, compiled for ARMv6K without NEON or other
unsupported assembly. The libavif 32-bit item-ID pointer type is corrected
for devkitARM newlib. No external conversion service is involved. AVIF uses
one decode thread, a single-image limit, bounded input and source dimensions,
a 6-million-pixel source cap (3 million on the smaller reader profile), and
the existing RGB output limits. Scaling happens before final RGB conversion.
The host build without MANGA_AVIF continues testing JPEG/PNG/WebP.

Dependency licenses are retained in docs/licenses. On physical New 3DS,
Atsumaru decoded AVIF pages and uploaded them to the GPU tiled renderer;
scrolling logged 60.1 FPS over 120 frames. Old 3DS, animation, unusual AVIF
transforms, and all high-bit-depth/color-profile variants are not verified.


## Direct chapter opening and continuous strip mode (2026-12-10)

Page mode retains the existing controls. Strip mode keeps a logical vertical
offset and independently draws the current and next images in a single frame
without concatenating their full-resolution pixel buffers. The GPU caches
two texture sets and prepares the upcoming page when its decode completes.
A CPU compositor is available if GPU allocation fails. Very short images
occupy a minimum one-screen slot, with aspect-preserving padding. If the next
page has not arrived, scrolling stops at the current page's end until it
is ready; a new directional press can retry failed prefetching.

Physical New 3DS verification using Atsumaru: opened the chapter directly,
resumed page 2, switched to Strip before opening, held Down to cross from
page 2 to 3, held Up to return to page 2, switched to Page using the reader
touch button, returned directly to the chapter list with B, reopened at
saved page 2, advanced to page 3 using R, and exited via START. Bottom
screen captures confirmed the page numbers and GPU mode. Strip scroll
samples reported 56.1–60.3 FPS; individual slow intervals remain.
Host viewport regression verifies the two-page seam at both widths and
padding for short images. UI and prefilter regressions passed.
Old 3DS hardware, extreme page sizes and all sources were not separately
tested in this iteration.

## Rolling strip look-ahead (2026-12-10)

New 3DS Strip mode retains up to two decoded future pages and one
previous page, under a 27 MiB decoded-image budget (including the current
page). The backward cache is evicted first when reserving room for the
next decode. Old 3DS and Page mode keep a single future page. GPU storage
is limited to three texture sets, 22 MiB total, 12 MiB per set, with at
least 4 MiB of linear memory reserved. The third texture is prepared
off-screen when possible, without replacing the current or next
drawable page. A speculative texture allocation failure is nonfatal.
The reader still pauses at the end of the buffered strip if the
connection cannot replenish it fast enough.

Strip page crossings defer progress writes until 500 ms without motion
or until leaving the reader / closing the application. This removes
synchronous progress writes from consecutive scrolling transitions.
