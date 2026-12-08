# Development status

Baseline: 94768ae. Runtime probe host test PASS (synthetic HTTP responses,
12 MiB JS cap, 3,702,848 bytes live allocation at completion). ARMv6K build
and 3DSX packaging PASS. No live source or physical hardware test yet.

| Stage | Status |
| --- | --- |
| 1. Baseline and runner | IN PROGRESS |
| 2. Hardware and packaging | NOT RUN |
| 3. HTTPS | NOT RUN |
| 4. Host completeness | NOT RUN |
| 5. Registry | NOT RUN |
| 6. Source matrix | NOT RUN |
| 7. Image decode | NOT RUN |
| 8. Rendering | NOT RUN |
| 9. Streaming/cache | NOT RUN |
| 10. UI | NOT RUN |
| 11. Library | NOT RUN |
| 12. O3DS optimization | NOT RUN |
| 13. Stability | NOT RUN |
| 14. End-to-end | NOT RUN |
| 15. Release | NOT RUN |

O3DS physical device availability unconfirmed. N3DS hardware test pending.

## 0.0.2 development branch checkpoint
- Native HTTPS host, unmodified Dark Legacy Comics extension: host live PASS
  (catalogue, chapters, page list, image download of 650038 bytes).
- Network policy unit tests PASS: URL, IP, header, cancellation.
- Image decode and viewport host sanitizer tests PASS (local Linux container).
  JPEG/PNG/WebP, 800x12000 synthetic PNG, corrupt and oversized inputs.
- Native ARMv6K live diagnostic ELF, 3DSX and CIA build PASS.
- CIA title 000400000ff4a400 installed on N3DS; physical execution pending.
- Registry parser and installation/store implementation added, ARM compilation
  passes; integration and malicious metadata/update rollback tests pending.
- No stable release yet. Full UI, caching, Old 3DS verification and soak
  tests remain outstanding.

## CIA-only interactive reader checkpoint
- User requested CIA-only delivery. Default make target is build/manga3ds.cia.
- Reader CIA title 000400000ff4a400 compiled, installed and launched on N3DS via FBI's title menu.
- Physical N3DS: startup, built-in source opening, catalogue, chapter list, and START clean exit PASS.
- Page list retrieval FAIL: QuickJS InternalError: out of memory before the native HTTP handoff. Measured JS allocation at completion ~2.63 MB of 24 MiB limit; cause not yet established.
- ARMv6K Linux/QEMU JS tests PASS for normalization, Headers, URL, relative URL and HTML selectors. This does not substitute for 3DS newlib tests.
- Interactive UI, extension registry and reader controls implemented; physical registry and image navigation tests pending.
- Diagnostic stack trace and individual JS probes added; new CIA built, verification pending.

## First native source-to-screen result
- CIA HOME Menu launch PASS (direct button input; FBI no longer required).
- Fixed console-specific URL-processing blocker by using libcurl URL resolution
  via a native host binding. Unmodified upstream extension still passes host
  live and URL regression tests. ASCII hostname policy; full WHATWG/IDNA
  equivalence is not claimed.
- Physical N3DS live registry retrieval PASS: 254 entries after SAFE and
  compatibility filters. Installation/update tests remain pending.
- Physical N3DS live chapter page list PASS: nine pages.
- Larger images originally timed out at 15 seconds. Bounded transfer deadline
  and geometric receive-buffer growth fixed the observed failure.
- Page 1 (650038 bytes, decoded 1008x2387) and page 2 (675401 bytes,
  decoded 1008x2694) fetched and rendered directly on the console. Page
  switching and zoom verified by screenshots and logs.
- Wide mode toggles, but the remote screenshot captures only part of the
  800-column framebuffer; visual correctness is not yet verified.
- CIA-only development; no stable release or Old 3DS hardware claim.
