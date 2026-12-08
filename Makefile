DEVKITPRO ?= /opt/devkitpro
QJS := deps/quickjs
QJS_REV := dce8c0bb3b5ddbfbae05c4cd5c1345b05719c0df
QJS_SRC := $(addprefix $(QJS)/,quickjs.c libregexp.c libunicode.c dtoa.c)
COMMON := -O2 -DNDEBUG -D_GNU_SOURCE -I$(QJS) -Ibuild
ARM := $(DEVKITPRO)/devkitARM/bin/arm-none-eabi-gcc
.PHONY: all test check-engine
all: build/manga3ds.3dsx
test: build/probe-host
	build/probe-host
check-engine:
	test "$$(git -C $(QJS) rev-parse HEAD)" = "$(QJS_REV)"
build/deps.js: src/deps.js package-lock.json
	mkdir -p build
	node_modules/.bin/esbuild src/deps.js --bundle --platform=browser --target=es2022 --minify --outfile=$@
build/embedded.h: scripts/embed.py src/polyfills.js build/deps.js fixtures/extension.js fixtures/meta.json fixtures/flow.js
	python3 scripts/embed.py
build/probe-host: src/probe.c $(QJS_SRC) build/embedded.h | check-engine
	$(CC) $(COMMON) -o $@ $(filter %.c,$^) -lm -pthread
build/manga3ds.elf: src/probe.c $(QJS_SRC) build/embedded.h | check-engine
	$(ARM) $(COMMON) -D__3DS__ -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -ffunction-sections -fdata-sections -I$(DEVKITPRO)/libctru/include -specs=3dsx.specs -Wl,--gc-sections -o $@ $(filter %.c,$^) -L$(DEVKITPRO)/libctru/lib -lctru -lm
build/manga3ds.3dsx: build/manga3ds.elf
	$(DEVKITPRO)/tools/bin/3dsxtool $< $@
