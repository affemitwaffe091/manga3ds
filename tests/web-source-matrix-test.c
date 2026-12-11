#include "../src/web_sources.h"
#include "../src/runtime.h"
#include "../src/image.h"
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>

static json_t *catalog(Runtime *r, const char *mode, unsigned page, const char *query, char err[256]) {
    char *out = NULL;
    if (runtime_catalog(r, mode, page, query, &out, err)) return NULL;
    json_t *result = json_loads(out, 0, NULL);
    free(out);
    return result;
}

static void *cancel_paced_request(void *arg) {
    struct timespec delay = { .tv_nsec = 50000000 };
    nanosleep(&delay, NULL);
    atomic_store((atomic_bool *)arg, true);
    return NULL;
}

static json_t *list(Runtime *r, bool pages, unsigned index, char err[256]) {
    char *out = NULL;
    if (runtime_list(r, pages, index, &out, err)) return NULL;
    json_t *result = json_loads(out, 0, NULL);
    free(out);
    return result;
}

static size_t count(json_t *j) {
    return json_array_size(json_object_get(j, "items"));
}

static const char *str(json_t *j, const char *key) {
    const char *value = json_string_value(json_object_get(j, key));
    return value ? value : "";
}

static int find(json_t *j, const char *url) {
    json_t *v;
    size_t i;
    json_array_foreach(json_object_get(j, "items"), i, v)
        if (!strcmp(str(v, "url"), url)) return (int)i;
    return -1;
}

static int image(Runtime *r, const char *id, unsigned page, char err[256]) {
    unsigned char *bytes = NULL;
    size_t len = 0;
    MangaImage decoded = {0};
    char detail[128] = {0};
    uint64_t start = net_now();
    if (runtime_image(r, page, &bytes, &len, err)) return 1;
    uint64_t fetched = net_now();
    int rc = manga_image_decode(bytes, len, manga_image_limit(true), &decoded, detail);
    free(bytes);
    if (rc) {
        snprintf(err, 256, "%s", detail);
    } else {
        printf("%s image: %ux%u (%zu bytes, %llums fetch, %llums decode)\n", id,
               decoded.w, decoded.h, len, (unsigned long long)(fetched - start),
               (unsigned long long)(net_now() - fetched));
    }
    manga_image_free(&decoded);
    return rc;
}

/* Probe only public routes. Never visit a challenge page's links. */
static const char blocked_probe[] =
    "globalThis.__tsuyoushi={create(host,meta){return {async getPopularManga(){"
    "const target=new URL(meta.baseUrl).origin+(meta.id==='mangafire'?'/api/titles':'/');"
    "const r=await host.fetch(target,{method:'GET',headers:{Accept:'*/*'}});"
    "const type=r.headers['content-type']||'';"
    "const observed=r.headers['cf-mitigated']==='challenge'?'challenge':"
    "type.startsWith('application/json')?"
    "(JSON.parse(new TextDecoder().decode(r.body)).message==='Missing token.'?'site token required':'JSON response'):"
    "'HTML response';"
    "return {mangas:[{title:r.status+' '+observed,url:r.url}],hasNextPage:false};"
    "}}}};";

int main(int argc, char **argv) {
    if (argc < 2 || argc > 3 || net_init(NULL)) return 2;
    const char *id = argv[1];
    bool fixture = argc == 3 && !strcmp(argv[2], "--fixture") && (!strcmp(id, "nhentai") || !strcmp(id, "toonily"));
    bool toonily = !strcmp(id, "toonily");
    bool atsu = !strcmp(id, "atsu");
    if (argc == 3 && !fixture) { net_exit(); return 2; }
    const char *sd = fixture ? "build/web-source-fixture" : "build/no-web-sources";
    char err[256] = {0}, *code = NULL, *meta = NULL;
    size_t len = 0, i;
    int rc = 1;
    Runtime *r = NULL;
    json_t *j = NULL, *v, *m = NULL;
    json_t *sources = web_sources_list(sd, "web-sources", err);
    json_array_foreach(sources, i, v)
        if (!strcmp(str(v, "id"), id)) m = v;
    if (!m) goto done;

    const bool blocked = !strcmp(str(m, "status"), "blocked");
    meta = json_dumps(m, JSON_COMPACT);
    if (!meta || (!blocked && web_source_load(m, sd, "web-sources", true, &code, &len, err))) goto done;
    r = runtime_open(true, blocked ? blocked_probe : code,
                     blocked ? strlen(blocked_probe) : len, meta, err);
    if (!r) goto done;

    uint64_t start = net_now();
    if (blocked) {
        j = catalog(r, "popular", 1, "", err);
        const char *observed = str(json_array_get(json_object_get(j, "items"), 0), "name");
        const char *expected = !strcmp(id, "mangafire") ? "403 site token required" : "403 challenge";
        printf("%s: %s (%llums)\n", id, observed, (unsigned long long)(net_now() - start));
        if (strcmp(observed, expected)) {
            if (j) snprintf(err, sizeof err, "Expected %s. Recheck source status.", expected);
            goto done;
        }
        rc = 0;
        goto done;
    }
    if (!strcmp(id, "nhentai") && !fixture) {
        /* Exercise the official search API without requesting an adult gallery. */
        j = catalog(r, "search", 1, "manga3ds-synthetic-verification-azwq927151", err);
        if (!j || count(j) || json_is_true(json_object_get(j, "more"))) goto done;
        printf("nhentai official v2 search: 0 results (%llums)\n",
               (unsigned long long)(net_now() - start));
        rc = 0;
        goto done;
    }

    const char *modes[] = {"popular", "latest", "search"};
    const char *query = !strcmp(id, "comix") ? "The" : !strcmp(id, "atsu") ? "Test Platoon" :
                        !strcmp(id, "toonily") ? "A Dream Escape" : fixture ? "Manga3DS fixture" : "test";
    for (i = 0; i < 3; i++) {
        if (i == 1 && toonily && fixture) {
            atomic_bool cancelled = false;
            pthread_t thread;
            runtime_set_cancel_flag(r, &cancelled);
            if (pthread_create(&thread, NULL, cancel_paced_request, &cancelled)) goto done;
            j = catalog(r, "latest", 1, "", err);
            pthread_join(thread, NULL);
            runtime_set_cancel_flag(r, NULL);
            if (j || !strstr(err, "cancelled")) goto done;
            err[0] = 0;
        }
        start = net_now();
        j = catalog(r, modes[i], 1, i == 2 ? query : "", err);
        if (!j || !count(j)) goto done;
        printf("%s %s: %zu (%llums)\n", id, modes[i], count(j), (unsigned long long)(net_now() - start));
        if (i < 2) { json_decref(j); j = NULL; }
    }
    if (!strcmp(id, "comix")) {
        json_decref(j);
        start = net_now();
        j = list(r, false, 0, err);
        if (!j || count(j)>2 || !*str(j, "summary") || !strstr(str(j, "notice"), "signed API")) goto done;
        printf("comix public title details loaded; %zu preview chapters (%llums)\n", count(j), (unsigned long long)(net_now() - start));
        if(count(j)){
            json_decref(j);j=list(r,true,0,err);
            if(j||!strstr(err,"requires signed API"))goto done;
            puts("comix public reader identity verified; signed image delivery remains unavailable");
        }
        rc = 0;
        goto done;
    }
    if(toonily&&fixture){
        json_t *archive=catalog(r,"search",1,"Archive-only",err);
        if(!archive||count(archive)!=1||find(archive,"/serie/example-second/")<0){json_decref(archive);goto done;}
        json_decref(archive);
        json_decref(j);j=catalog(r,"search",1,query,err);
        if(!j)goto done;
        puts("Toonily bounded archive search and duplicate removal PASS");
    }
    int ix = find(j, toonily ? "/serie/a-dream-escape-82a3f797/" :
                      atsu ? "myvaR" : fixture ? "21" : "27091");
    json_decref(j);
    j = NULL;
    if (ix < 0) { snprintf(err, sizeof err, "Test title missing"); goto done; }
    start = net_now();
    j = list(r, false, ix, err);
    if (!j || !count(j)) goto done;
    printf("%s chapters: %zu (%llums)\n", id, count(j), (unsigned long long)(net_now() - start));
    if (!toonily && !atsu && !fixture && (count(j) <= 30 || json_is_true(json_object_get(j, "more")))) {
        snprintf(err, sizeof err, "Full chapter list unavailable");
        goto done;
    }
    int chapter_index = toonily ? find(j, "/serie/a-dream-escape-82a3f797/chapter-1/") : 0;
    json_decref(j);
    j = NULL;
    if (chapter_index < 0) goto done;
    start = net_now();
    j = list(r, true, chapter_index, err);
    if (!fixture && !toonily && !atsu) {
        if (j || !strstr(err, "Signed reader delivery unsupported")) goto done;
        printf("mangadot signed delivery rejected (%llums)\n", (unsigned long long)(net_now() - start));
        rc = 0;
        goto done;
    }
    if (!j || !count(j) || (fixture && count(j) != 2)) goto done;
    printf("%s %s: %zu page URLs (%llums)\n", id, fixture ? "synthetic" : "public metadata",
           count(j), (unsigned long long)(net_now() - start));
    if (fixture && image(r, id, 0, err)) goto done;
    if(fixture&&!strcmp(id,"nhentai")&&image(r,id,1,err))goto done;
    if (toonily || atsu) {
        if (fixture) {
            if (image(r, id, 1, err)) goto done;
            puts("toonily chapter origin, no-referrer override, and cancellation retry verified");
        }
        rc = 0;
        goto done;
    }
    json_decref(j);
    j = catalog(r, "search", 1, "rate-limit", err);
    if (j || !strstr(err, "rate limit")) goto done;
    err[0] = 0;
    j = catalog(r, "search", 1, query, err);
    if (j || !strstr(err, "rate limit")) goto done;
    puts("nhentai rate limit and local cooldown verified");
    rc = 0;
done:
    if (rc) fprintf(stderr, "%s FAIL: %s\n", id, *err ? err : "Unexpected result");
    json_decref(j);
    json_decref(sources);
    free(code);
    free(meta);
    runtime_close(r);
    net_exit();
    return rc;
}
