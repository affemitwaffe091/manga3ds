# Manga3DS: 15-stage autonomous engineering plan

Baseline: 94768ae, v0.0.1. Host fixture passes and ARMv6K 3DSX builds.
Real hardware and live networking have not yet been verified.

## Objective and execution rules

Deliver a standalone native manga reader for Old and New Nintendo 3DS.
Use unmodified Tsuyoushi bundles wherever compatible; do not make a proxy,
JVM, desktop, or phone a requirement for normal use. Build/test on DroidDeck.
Keep Ani3DS and Luna3DS unchanged; reuse proven components only with their
license obligations. Use public creator-authorized sources and synthetic fixtures
for live and regression tests; respect access restrictions and rate limits.

For each stage: inspect baseline, implement the smallest coherent improvement,
run automated tests and relevant hardware checks, investigate failures, add a
regression test, fix and retest, record evidence, then commit. Never mark a
stage passed solely because it builds. Keep commits reversible and use a
separate development branch for substantial changes. No force pushes.
Do not reset, reboot or interrupt another active console session. Use the
existing authenticated bridge only if the device is available; use button
navigation instead of its known unreliable title-launch command. Store
credentials, raw private logs and console configuration outside the repo.
Do not automatically run unknown third-party bundles; install only by explicit
opt-in, and isolate their execution. Do not disable TLS verification.

## 15 stages and acceptance gates

1. **Reproducible baseline and test runner.** Pin QuickJS and npm dependencies,
   verify upstream fixture hashes, create host/ARM build targets and a structured
   test report with revision and test type. Confirm clean rebuild and baseline
   host test under 12 MiB limit. Add CI for host tests and cross-build.
2. **Hardware harness and safe packaging.** Add separate Manga3DS title ID
   after collision check, CIA/3DSX targets, diagnostics logging and smoke test.
   Use authenticated bridge, screenshots, button input and log retrieval.
   Gate: native runtime probe passes on real N3DS; exit returns to launcher.
   Record O3DS separately as pending until an actual device is available.
3. **Native HTTPS transport.** Adapt tested libcurl/mbedTLS networking; handle
   binary request/response, methods, headers, final URL, redirects, cookies,
   compression, TLS validation, cancellation and strict size/time limits.
   Gate: controlled fixtures pass valid TLS, malformed data, redirect,
   non-2xx, timeout, cancel and invalid certificate cases.
4. **Extension host completeness.** Provide real async fetch, timers, UTF-8
   and other needed encodings, Headers, URL, locale/date support and source
   preferences. Add bounded jobs and isolated runtime state. Gate: unchanged
   fixture bundles pass without Node or a network proxy, including cookie and
   timer flows; unsupported APIs are explicitly reported.
5. **Registry and extension management.** Parse mangareader-kei/1 metadata,
   filter anime entries and expose language/content filters, search, opt-in
   installation, update and remove; validate paths, sizes and bundle hashes
   where available. Atomic installation with rollback; no auto-execution.
   Gate: offline registry tests and live registry retrieval; bad updates
   preserve existing installations.
6. **Compatibility matrix and live source workflow.** Build a stage-by-stage
   runner for popular/latest/search/details/chapters/pages/image response.
   Test representative creator-authorized sources and synthetic bundles,
   including unsupported operations and HTTP/JSON/HTML variations. Compare
   outputs with upstream Node host on identical fixtures. Gate: three distinct
   permitted live source workflows pass end-to-end where supported; record
   every skipped/failed stage, do not claim all registry entries work.
7. **Image decode and safety.** Decode JPEG, PNG, WebP with checked dimensions,
   allocation arithmetic, size caps and downsampling where supported.
   Gate: image fixtures, truncated/corrupt inputs, excessive dimensions and
   long webtoon pages pass or reject cleanly; ASan/UBSan host tests pass.
8. **Native reader renderer.** Use tiled Citro2D/Citro3D textures with bounded
   RAM and VRAM use; page fit, zoom, pan, portrait rotation and optional
   high-resolution mode on compatible screens. Gate: pixel/reference checks
   and real N3DS screenshots, no texture seam or incorrect orientation.
9. **Streaming reader and SD cache.** Implement asynchronous page fetching,
   decode queues, page prefetch, cancellation, LRU cache and offline reads.
   Sequential/bounded O3DS profile, higher N3DS limits only if measured.
   Gate: multi-page reading, webtoon scrolling, offline replay, recovery from
   dropped connections, repeated navigation; no unbounded memory/disk growth.
10. **Complete dual-screen browsing UI.** Build source browser, popular/latest,
    search, details, chapter picker, pagination, language/content filters,
    keyboard, loading/error states and touch/buttons. Gate: screenshot-driven
    UI tests navigate install -> browse -> title -> chapter -> reader -> back.
11. **Library and reading UX.** Favorites, history, atomic progress persistence,
    resume, RTL/LTR, webtoon mode, downloads, cache quota and bottom screen
    options. Gate: restart restores progress; interrupted writes and full SD
    card fail safely; multi-chapter and offline scenarios pass.
12. **Old 3DS optimization.** Measure JS heap, app heap, linear/VRAM usage,
    decode latency and frame pacing. Set budgets from real available memory;
    reduce prefetch, resolution or concurrency gracefully. Gate: repeat
    equivalent tests under O3DS-sized host constraints, then on physical O3DS.
    Emulator/host constraints are preliminary, never substitute for hardware.
13. **Stability and lifecycle regression.** Stress repeated source switches,
    cancel during fetch/decode, malformed bundles/images, suspend/resume,
    shutdown and network changes. Gate: at least 50 open/read/close cycles,
    one-hour N3DS soak, no crashes/hangs, and memory returns to an established
    stable baseline within documented tolerance; O3DS soak when available.
14. **Independent end-to-end validation.** Clean install from packaged build,
    run all earlier gates, verify controller input, both screens, saved
    progress, offline and live allowed sources. Record per-model evidence
    (logs, screenshots, test counts, commit and build hash). Gate: zero
    unresolved release-blocking defects; unavailable hardware stays pending.
15. **Release candidate and maintenance.** Review third-party licenses and
    attribution, create build documentation, publish compatibility report,
    changelog and known issues. Rebuild artifacts from clean checkout and
    verify checksums. Gate: all claimed platforms pass actual hardware tests;
    publish stable support only for verified models. Tag/release only when
    authorized; otherwise keep a locally built release candidate.

## Autonomous iteration and stop conditions

Run offline work first whenever a device is busy/unreachable. Retry a transient
network or bridge error at most three times with increasing delay; then log
the blocker and move to independent tasks. For deterministic failures, collect
logs, reproduce, add a failing test, fix root cause and repeat. If three materially
different fixes fail, reassess the architecture or isolate the feature behind
an explicit unsupported state. Never fake pass results or silently skip a gate.
If a hardware action risks another project, device data or system state, stop
that action and continue safe work. Do not modify the remote-control firmware.

Maintain docs/STATUS.md with stage, PASS/FAIL/BLOCKED/NOT RUN, command, revision,
device/model and artifact paths; distinguish fixtures, live sources, host,
emulator and real hardware. Update at each checkpoint. Full autonomy is bounded
by the active session, available tool access, hardware availability, and source
access. No work is promised outside active execution.

Definition of done: a fresh install can independently install a compatible
extension, browse/search a permitted source, open a chapter, render and navigate
pages, resume after restart and exit cleanly, with bounded memory and clear
errors. All release-blocking regressions fixed. Claim Old and New 3DS support
only after passing on both models.
