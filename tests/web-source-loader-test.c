#include "../src/web_sources.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void check_sources(json_t *sources) {
    const char *ids[] = {"mangadex", "atsu", "mangadot", "comix", "mgeko", "toonily", "mangafire", "nhentai"};
    assert(sources && json_array_size(sources) == sizeof(ids) / sizeof(*ids));
    for (size_t i = 0; i < sizeof(ids) / sizeof(*ids); i++) {
        json_t *source = json_array_get(sources, i);
        assert(!strcmp(json_string_value(json_object_get(source, "id")), ids[i]));
    }
}

int main(void) {
    const char *fixture = "build/web-loader-fixture";
    const char *rom = "web-sources";
    const char *sd = "build/no-web-sources";
    char err[256] = {0}, *code = NULL;
    size_t len = 0;

    json_t *sources = web_sources_list(fixture, rom, err);
    check_sources(sources);
    assert(!*err);
    json_t *md = json_array_get(sources, 0);
    assert(!strcmp(json_string_value(json_object_get(md, "name")), "MangaDex"));
    assert(!strcmp(json_string_value(json_object_get(md, "lang")), "de"));
    assert(!web_source_load(md, fixture, rom, false, &code, &len, err));
    assert(!strcmp(code, "// replacement\n"));
    free(code);

    assert(web_source_load(json_array_get(sources, 1), fixture, rom, false, &code, &len, err));
    assert(strstr(err, "Disabled"));
    assert(web_source_load(json_array_get(sources, 5), fixture, rom, false, &code, &len, err));
    assert(strstr(err, "18+"));
    json_decref(sources);

    sources = web_sources_list(sd, rom, err);
    check_sources(sources);
    assert(!web_source_load(json_array_get(sources, 0), sd, rom, false, &code, &len, err));
    assert(len > 1000);
    free(code);
    assert(web_source_load(json_array_get(sources, 4), sd, rom, false, &code, &len, err));
    assert(strstr(err, "Cloudflare"));

    json_t *adult = json_array_get(sources, 7);
    assert(web_source_load(adult, sd, rom, false, &code, &len, err));
    assert(strstr(err, "18+"));
    assert(!web_source_load(adult, sd, rom, true, &code, &len, err));
    free(code);
    json_decref(sources);

    sources = web_sources_list("build/web-loader-invalid", rom, err);
    check_sources(sources);
    assert(strstr(err, "SD source manifest"));
    json_decref(sources);

    puts("Eight fixed source rows, SD overrides, ROM fallback, blocked and disabled entries, and 18+ lock PASS");
    return 0;
}
