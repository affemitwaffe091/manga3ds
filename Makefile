DEVKITPRO ?= /opt/devkitpro
QJS := deps/quickjs
QJS_REV := dce8c0bb3b5ddbfbae05c4cd5c1345b05719c0df
QJS_SRC := $(addprefix $(QJS)/,quickjs.c libregexp.c libunicode.c dtoa.c)
COMMON := -O2 -DNDEBUG -D_GNU_SOURCE -I$(QJS) -Ibuild
ARM := $(DEVKITPRO)/devkitARM/bin/arm-none-eabi-gcc
.PHONY: all test check-engine
all: reader
test: build/probe-host
	build/probe-host
check-engine:
	test "$$(git -C $(QJS) rev-parse HEAD)" = "$(QJS_REV)"
build/deps.js: src/deps.js src/ascii-domain.js package-lock.json
	mkdir -p build
	node_modules/.bin/esbuild src/deps.js --bundle --platform=browser --target=es2022 --alias:tr46=./src/ascii-domain.js --minify --outfile=$@
RUNTIME_ASSETS := scripts/embed.py src/native-url.js src/host.js src/polyfills.js build/deps.js
build/web-embedded.h: $(RUNTIME_ASSETS)
	python3 scripts/embed.py --web
build/embedded.h: $(RUNTIME_ASSETS) fixtures/extension.js fixtures/meta.json fixtures/flow.js
	python3 scripts/embed.py
build/probe-host: src/probe.c $(QJS_SRC) build/embedded.h | check-engine
	$(CC) $(COMMON) -o $@ $(filter %.c,$^) -lm -pthread
build/net-test: tests/net-test.c src/net.c src/net.h
	mkdir -p build
	$(CC) -std=gnu11 -O2 -Wall -Wextra -o $@ $(filter %.c,$^) -lcurl
.PHONY: net-test live-test
net-test: build/net-test
	build/net-test
build/live-test: tests/live-test.c src/runtime.c src/urlhost.c src/net.c $(QJS_SRC) build/embedded.h src/runtime.h src/net.h | check-engine
	$(CC) $(COMMON) -o $@ $(filter %.c,$^) -lcurl -lm -pthread
live-test: build/live-test
	build/live-test

.PHONY: image-test
image-test:
	mkdir -p build
	python3 tests/make-image-fixtures.py
	$(CC) -std=c11 -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -o build/image-test tests/image-test.c src/image.c src/viewport.c -ljpeg -lpng -lwebp
	build/image-test

# Native host AVIF regression (libavif and its decoder must be installed,
# or supply the flags for a local build).
HOST_AVIF_CFLAGS ?= $(shell pkg-config --cflags libavif)
HOST_AVIF_LIBS ?= $(shell pkg-config --libs libavif)
HOST_IMAGE_CFLAGS ?=
HOST_IMAGE_LIBS ?= -ljpeg -lpng -lwebp
.PHONY: image-avif-test
image-avif-test:
	mkdir -p build
	python3 tests/make-image-fixtures.py
	ffmpeg -loglevel error -y -i fixtures/small.png -frames:v 1 -c:v libaom-av1 -still-picture 1 fixtures/small.avif
	$(CC) -std=c11 -g -O1 -fsanitize=undefined -DMANGA_AVIF $(HOST_AVIF_CFLAGS) $(HOST_IMAGE_CFLAGS) -o build/image-avif-test tests/image-test.c src/image.c src/viewport.c $(HOST_AVIF_LIBS) $(HOST_IMAGE_LIBS) -lz -lm -pthread
	build/image-avif-test

WEBP ?= deps/webp
CABUNDLE ?= /etc/ssl/certs/ca-certificates.crt
TLS_DIR := deps/3ds/tls
TLS_STAMP := $(TLS_DIR)/.complete
AVIF_DIR := deps/3ds/avif
AVIF_STAMP := $(AVIF_DIR)/.complete
$(AVIF_STAMP): scripts/bootstrap-avif.sh
	DEVKITPRO="$(DEVKITPRO)" sh scripts/bootstrap-avif.sh

ARMFLAGS := $(COMMON) -D__3DS__ -DMANGA_AVIF -I$(AVIF_DIR)/include -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -ffunction-sections -fdata-sections -I$(TLS_DIR)/include -I$(DEVKITPRO)/libctru/include -I$(DEVKITPRO)/portlibs/3ds/include -I$(WEBP)/include -specs=3dsx.specs -Wl,--gc-sections
HW_SRC := src/hardware_probe.c src/runtime.c src/urlhost.c src/net.c src/image.c src/viewport.c $(QJS_SRC)
HW_LIBS := -L$(AVIF_DIR)/lib -lavif -ldav1d -L$(TLS_DIR)/lib -L$(WEBP)/lib -lwebpdecoder -L$(DEVKITPRO)/portlibs/3ds/lib -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -ljpeg -lpng -lz -L$(DEVKITPRO)/libctru/lib -lctru -lm
$(TLS_STAMP): scripts/bootstrap-tls.sh $(wildcard scripts/tls/*.patch)
	DEVKITPRO="$(DEVKITPRO)" sh scripts/bootstrap-tls.sh

.PHONY: hardware-probe
hardware-probe: hardware-cia
build/reader-romfs/ca-bundle: $(CABUNDLE)
	mkdir -p build/reader-romfs
	cp $< $@
build/manga3ds-hw.elf: $(HW_SRC) build/embedded.h $(TLS_STAMP) $(AVIF_STAMP) $(wildcard src/*.h) | check-engine
	$(ARM) $(ARMFLAGS) -o $@ $(HW_SRC) $(HW_LIBS)
MAKEROM ?= /root/3ds-rc/tools/Project_CTR/makerom/bin/makerom
BANNERTOOL ?= /root/3ds-rc/player/fourthtube/resource/tools/bannertool
build/manga3ds-hw.smdh: 3ds/icon.png
	mkdir -p build
	$(DEVKITPRO)/tools/bin/smdhtool --create "Manga3DS" "Native manga reader hardware probe" "Manga3DS" $< $@
build/manga3ds-hw.bnr: 3ds/banner.png 3ds/silence.wav
	mkdir -p build
	$(BANNERTOOL) makebanner -i $< -a 3ds/silence.wav -o $@
build/manga3ds-hw.cia: build/manga3ds-hw.elf build/manga3ds-hw.smdh build/manga3ds-hw.bnr build/reader-romfs/ca-bundle 3ds/manga3ds-hw.rsf
	cd build && $(MAKEROM) -f cia -elf manga3ds-hw.elf -rsf ../3ds/manga3ds-hw.rsf -icon manga3ds-hw.smdh -banner manga3ds-hw.bnr -o manga3ds-hw.cia
.PHONY: hardware-cia
hardware-cia: build/manga3ds-hw.cia

READER_SRC := src/app.c src/ui.c src/web_sources.c src/content_preference.c src/runtime.c src/urlhost.c src/net.c src/image.c src/viewport.c src/reader_scale.c src/reader_gpu.c src/reader_progress.c $(QJS_SRC)
READER_LIBS := -ljansson -L$(DEVKITPRO)/libctru/lib -lcitro2d -lcitro3d
.PHONY: reader
reader: build/manga3ds.cia
build/manga3ds-reader.elf: $(READER_SRC) src/ui_font.inc build/web-embedded.h $(TLS_STAMP) $(AVIF_STAMP) $(wildcard src/*.h) | check-engine
	$(ARM) $(ARMFLAGS) -DMANGA_WEB_ONLY -Wl,--wrap=GSPGPU_ImportDisplayCaptureInfo -o $@ $(READER_SRC) -L$(TLS_DIR)/lib -L$(DEVKITPRO)/portlibs/3ds/lib $(READER_LIBS) $(HW_LIBS)
build/manga3ds.smdh: 3ds/icon.png
	mkdir -p build
	$(DEVKITPRO)/tools/bin/smdhtool --create "Manga3DS" "Native manga and webcomic reader" "Manga3DS" $< $@
build/manga3ds.cia: $(patsubst web-sources/%,build/reader-romfs/web-sources/%,$(wildcard web-sources/*.js web-sources/*.json)) build/manga3ds-reader.elf build/manga3ds.smdh build/manga3ds-hw.bnr build/reader-romfs/ca-bundle 3ds/manga3ds-hw.rsf
	cd build && $(MAKEROM) -f cia -elf manga3ds-reader.elf -rsf ../3ds/manga3ds-hw.rsf -icon manga3ds.smdh -banner manga3ds-hw.bnr -o manga3ds.cia

ARM_LINUX_CC ?= arm-linux-gnueabi-gcc
QEMU_ARM ?= qemu-arm
.PHONY: arm-js-test
arm-js-test: build/js-arm-test
	$(QEMU_ARM) -cpu arm1176 $<
build/js-arm-test: tests/js-arm-test.c $(QJS_SRC) build/embedded.h | check-engine
	$(ARM_LINUX_CC) $(COMMON) -march=armv6k -mtune=arm1176jzf-s -static -o $@ $(filter %.c,$^) -lm -pthread

.PHONY: url-test
url-test: build/url-test
	build/url-test
build/url-test: tests/url-test.c src/runtime.c src/urlhost.c src/net.c $(QJS_SRC) build/embedded.h $(wildcard src/*.h) | check-engine
	$(CC) $(COMMON) -o $@ $(filter %.c,$^) -lcurl -lm -pthread

.PHONY: viewport-test
viewport-test:
	mkdir -p build
	$(CC) -std=c11 -O2 -o build/viewport-test tests/viewport-test.c src/viewport.c
	build/viewport-test

.PHONY: reader-progress-test
reader-progress-test:
	mkdir -p build
	$(CC) -std=gnu11 -O2 $(HOST_MBEDTLS_CFLAGS) -o build/reader-progress-test tests/reader-progress-test.c src/reader_progress.c $(if $(HOST_MBEDTLS_LIBS),$(HOST_MBEDTLS_LIBS),-lmbedcrypto)
	build/reader-progress-test

.PHONY: aot-reuse-test
aot-reuse-test: build/aot-reuse-test
	build/aot-reuse-test
build/aot-reuse-test: tests/aot-reuse-test.c src/runtime.c src/urlhost.c src/net.c $(QJS_SRC) build/embedded.h $(wildcard src/*.h) | check-engine
	$(CC) $(COMMON) -UNDEBUG -o $@ $(filter %.c,$^) -lcurl -lm -pthread

.PHONY: reader-scale-test
reader-scale-test:
	$(CC) -std=c11 -O2 -o build/reader-scale-test tests/reader-scale-test.c src/reader_scale.c
	build/reader-scale-test

build/reader-romfs/web-sources/%: web-sources/%
	mkdir -p build/reader-romfs/web-sources
	cp $< $@

# Host-side graphical layout, touch mapping, and framebuffer bounds checks.
HOST_UI_JANSSON_CFLAGS ?= -Ibuild/host-jansson/usr/include
HOST_UI_JANSSON_LIBS ?= build/host-jansson/usr/lib/aarch64-linux-gnu/libjansson.a
.PHONY: ui-test
ui-test:
	mkdir -p build
	$(CC) -std=c11 -O2 -UNDEBUG $(HOST_UI_JANSSON_CFLAGS) tests/ui-test.c src/ui.c src/viewport.c $(HOST_UI_JANSSON_LIBS) -o build/ui-test
	build/ui-test
