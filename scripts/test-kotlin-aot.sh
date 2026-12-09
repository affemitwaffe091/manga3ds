#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
: "${D8_JAR:?Set D8_JAR to an Android D8/R8 jar}"
dir=build/keiyoushi/kfixture
mkdir -p "$dir"
"${KOTLINC:-kotlinc}" tests/SuspendFixture.kt -d "$dir/classes.jar"
java -cp "$D8_JAR" com.android.tools.r8.D8 --min-api 26 --output "$dir" "$dir/classes.jar"
"${CC:-cc}" -std=c11 -O2 tests/dex-suspend-test.c src/dex_aot.c -o "$dir/test"
"$dir/test" "$dir/classes.dex" > "$dir/check.js"
node "$dir/check.js"
if [ -n "${QJS:-}" ]; then "$QJS" "$dir/check.js"; fi
