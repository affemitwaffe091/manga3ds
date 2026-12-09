/* SPDX-License-Identifier: GPL-3.0-only
 * Adapted from the user-owned AnimeTail3DS network development APK parser. */
#include "kei_apk.h"
#include "apk_v2.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

enum { MANIFEST_LIMIT = 128 * 1024, ZIP_MAX_ENTRIES = 2048 };

static unsigned read16(const uint8_t *p)
{
    return (unsigned)p[0] | (unsigned)p[1] << 8;
}

static uint32_t read32(const uint8_t *p)
{
    return read16(p) | (uint32_t)read16(p + 2) << 16;
}

static int range(size_t end, size_t off, size_t count)
{
    return off <= end && count <= end - off;
}

typedef struct {
    const uint8_t *data;
    uint32_t compressed, size, crc;
    unsigned method;
} zip_member;

static int name_is(const uint8_t *name, size_t size, const char *target)
{
    return size == strlen(target) && !memcmp(name, target, size);
}

static int zip_find(const uint8_t *file, size_t size, size_t signed_end, zip_member *xml, zip_member *dex)
{
    if (size < 22 || size > APK_MAX_BYTES) return 0;
    size_t end = size - 22;
    size_t min = end > 65535 ? end - 65535 : 0;
    while (read32(file + end) != 0x06054b50 || read16(file + end + 20) != size - end - 22) {
        if (end == min) return 0;
        end--;
    }
    const uint8_t *footer = file + end;
    unsigned entries = read16(footer + 10);
    size_t directory = read32(footer + 16);
    if (read32(footer + 4) || read16(footer + 8) != entries || entries > ZIP_MAX_ENTRIES ||
        !range(end, directory, read32(footer + 12)) || end - directory != read32(footer + 12))
        return 0;

    size_t pos = directory;
    for (unsigned i = 0; i < entries; i++) {
        if (!range(end, pos, 46) || read32(file + pos) != 0x02014b50) return 0;
        const uint8_t *p = file + pos;
        unsigned length = read16(p + 28);
        size_t extras = (size_t)length + read16(p + 30) + read16(p + 32);
        if (!range(end, pos + 46, extras)) return 0;
        const uint8_t *name = p + 46;
        pos += 46 + extras;

        zip_member *member = NULL;
        if (name_is(name, length, "classes.dex")) member = dex;
        else if (name_is(name, length, "AndroidManifest.xml")) member = xml;
        else if (length > 11 && !memcmp(name, "classes", 7) && !memcmp(name + length - 4, ".dex", 4))
            return 0; /* Multidex requires a shared loader and is rejected as a unit. */
        if (!member) continue;

        unsigned flags = read16(p + 8);
        size_t local = read32(p + 42);
        if (member->data || read16(p + 34) || (flags & ~0x080eu) ||
            !range(signed_end, local, 30) || read32(file + local) != 0x04034b50) return 0;
        const uint8_t *header = file + local;
        unsigned method = read16(p + 10);
        if ((method != 0 && method != 8) || read16(header + 6) != flags ||
            read16(header + 8) != method || read16(header + 26) != length) return 0;
        size_t offset = local + 30;
        if (!range(signed_end, offset, (size_t)length + read16(header + 28)) ||
            memcmp(file + offset, name, length)) return 0;
        offset += length + read16(header + 28);
        uint32_t compressed = read32(p + 20), plain = read32(p + 24);
        if (!plain || plain > (member == dex ? APK_MAX_DEX : MANIFEST_LIMIT) ||
            !range(signed_end, offset, compressed) || (!method && plain != compressed))
            return 0;
        *member = (zip_member){file + offset, compressed, plain, read32(p + 16), method};
    }
    return pos == end && xml->data && dex->data;
}

static uint8_t *extract(const zip_member *member)
{
    uint8_t *buffer = malloc(member->size);
    if (!buffer) return NULL;
    int valid = 1;
    if (!member->method) memcpy(buffer, member->data, member->size);
    else {
        z_stream z = {0};
        z.next_in = (Bytef *)member->data;
        z.avail_in = member->compressed;
        z.next_out = buffer;
        z.avail_out = member->size;
        valid = inflateInit2(&z, -MAX_WBITS) == Z_OK;
        if (valid) {
            valid = inflate(&z, Z_FINISH) == Z_STREAM_END &&
                    z.total_in == member->compressed && z.total_out == member->size;
            inflateEnd(&z);
        }
    }
    if (valid && crc32(0, buffer, member->size) == member->crc) return buffer;
    free(buffer);
    return NULL;
}

typedef struct {
    const uint8_t *data;
    size_t size;
    unsigned header;
    uint32_t count, strings, end;
    int utf8;
} string_pool;

static int pool_open(string_pool *pool, const uint8_t *data, size_t size, unsigned header)
{
    if (header < 28) return 0;
    uint32_t count = read32(data + 8), styles = read32(data + 12);
    uint32_t strings = read32(data + 20), style_start = read32(data + 24);
    size_t end = style_start ? style_start : size;
    if (strings < header || strings > end || end > size ||
        (uint64_t)count + styles > (strings - header) / 4) return 0;
    *pool = (string_pool){data, size, header, count, strings, end, (read32(data + 16) & 256) != 0};
    return 1;
}

static int read_length(const uint8_t **cursor, const uint8_t *end, int utf8, size_t *value)
{
    const uint8_t *p = *cursor;
    unsigned width = utf8 ? 1 : 2;
    if ((size_t)(end - p) < width) return 0;
    unsigned first = utf8 ? *p : read16(p);
    p += width;
    unsigned flag = utf8 ? 0x80 : 0x8000;
    *value = first;
    if (first & flag) {
        if ((size_t)(end - p) < width) return 0;
        *value = (size_t)(first & (flag - 1)) * (2 * flag) + (utf8 ? *p : read16(p));
        p += width;
    }
    *cursor = p;
    return 1;
}

/* Package and class names, and the metadata keys interpreted here, are ASCII. */
static int pool_ascii(const string_pool *pool, uint32_t index, char *out, size_t cap)
{
    if (!pool->data || index >= pool->count) return 0;
    size_t offset = read32(pool->data + pool->header + (size_t)index * 4);
    if (offset >= pool->end - pool->strings) return 0;
    const uint8_t *p = pool->data + pool->strings + offset, *end = pool->data + pool->end;
    size_t length, units;
    if (!read_length(&p, end, pool->utf8, &units)) return 0;
    length = units;
    if (pool->utf8 && (!read_length(&p, end, 1, &length) || length != units)) return 0;
    const unsigned step = pool->utf8 ? 1 : 2;
    if (length >= cap || (length + 1) > (size_t)(end - p) / step) return 0;
    for (size_t i = 0; i < length; i++, p += step) {
        unsigned c = pool->utf8 ? *p : read16(p);
        if (c < 32 || c > 126) return 0;
        out[i] = (char)c;
    }
    out[length] = 0;
    return !(pool->utf8 ? *p : read16(p));
}

static int android_attr(const string_pool *pool, const uint8_t *attr)
{
    char ns[64];
    return pool_ascii(pool, read32(attr), ns, sizeof ns) &&
           !strcmp(ns, "http://schemas.android.com/apk/res/android");
}

static int text_value(const string_pool *pool, const uint8_t *attr, char *out, size_t cap)
{
    if (attr[15] != 3 || read16(attr + 12) != 8) return 0;
    return pool_ascii(pool, read32(attr + 16), out, cap);
}

static int java_name(const char *s)
{
    const char symbols[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_$";
    if (!*s) return 0;
    for (const char *p = s; ; p++) {
        size_t n = strspn(p, symbols);
        if (!n || (*p >= '0' && *p <= '9')) return 0;
        if (!p[n]) return 1;
        if (p[n] != '.') return 0;
        p += n;
    }
}

/* Returns -1 for torrent metadata, 0 for invalid metadata, 1 for an extension. */
static int manifest(apk_extension *apk, const uint8_t *data, size_t size)
{
    if (size < 8 || read16(data) != 3 || read16(data + 2) != 8 || read32(data + 4) != size)
        return 0;
    string_pool pool = {0};
    char class_name[240] = "";
    unsigned depth = 0, application_depth = 0;
    for (size_t offset = 8; offset < size;) {
        if (!range(size, offset, 8)) return 0;
        const uint8_t *chunk = data + offset;
        unsigned type = read16(chunk), header = read16(chunk + 2);
        size_t length = read32(chunk + 4);
        if (header < 8 || length < header || !range(size, offset, length)) return 0;
        offset += length;
        if (type == 1) {
            if (pool.data || !pool_open(&pool, chunk, length, header)) return 0;
        } else if (type == 0x103) {
            if (!depth || header != 16 || length < 24) return 0;
            if (depth == application_depth) application_depth = 0;
            depth--;
        } else if (type == 0x102) {
            if (header != 16 || length < 36 || ++depth > 64) return 0;
            char element[32];
            if (!pool_ascii(&pool, read32(chunk + 20), element, sizeof element)) return 0;
            unsigned start = 16 + read16(chunk + 24), width = read16(chunk + 26);
            unsigned count = read16(chunk + 28);
            if (start < 36 || width < 20 || start > length ||
                count > (length - start) / width) return 0;
            int is_manifest = depth == 1 && !strcmp(element, "manifest");
            if (depth == 2 && !strcmp(element, "application")) application_depth = depth;
            int metadata = application_depth && depth == application_depth + 1 &&
                           !strcmp(element, "meta-data");
            const uint8_t *value = NULL;
            char key[96] = "";
            for (unsigned i = 0; i < count; i++) {
                const uint8_t *attr = chunk + start + i * (size_t)width;
                char name[64];
                if (!pool_ascii(&pool, read32(attr + 4), name, sizeof name)) continue;
                if (is_manifest && !strcmp(name, "package") && read32(attr) == UINT32_MAX) {
                    if (*apk->package || !text_value(&pool, attr, apk->package, sizeof apk->package))
                        return 0;
                } else if (is_manifest && !strcmp(name, "versionCode") && android_attr(&pool, attr)) {
                    if (attr[15] == 0x10 || attr[15] == 0x11) apk->version_code = read32(attr + 16);
                } else if (metadata && android_attr(&pool, attr)) {
                    if (!strcmp(name, "name")) {
                        if (*key || !text_value(&pool, attr, key, sizeof key)) return 0;
                    } else if (!strcmp(name, "value")) {
                        if (value) return 0;
                        value = attr;
                    }
                }
            }
            if (!strcmp(key, "tachiyomi.extension.class")) {
                if (!value || *class_name || !text_value(&pool, value, class_name, sizeof class_name))
                    return 0;
            } else if (!strcmp(key, "tachiyomi.animeextension.torrent") ||
                       !strcmp(key, "aniyomix.torrent")) {
                if (!value || read16(value + 12) != 8) return 0;
                if (value[15] >= 0x10 && value[15] <= 0x12) {
                    if (read32(value + 16)) return -1;
                } else {
                    char flag[16];
                    if (!text_value(&pool, value, flag, sizeof flag)) return 0;
                    if (strcmp(flag, "false") && strcmp(flag, "0")) return -1;
                }
            }
        }
    }
    if (depth || !java_name(apk->package) || !*class_name) return 0;
    if (!strcmp(apk->package, "eu.kanade.tachiyomi.extension.all.stremio")) return -1;
    char qualified[sizeof apk->entry_class];
    int written = snprintf(qualified, sizeof qualified, "%s%s",
                           class_name[0] == '.' ? apk->package : "", class_name);
    if (written < 0 || (size_t)written > sizeof apk->entry_class - 3 || !java_name(qualified))
        return 0;
    apk->entry_class[0] = 'L';
    for (int i = 0; i < written; i++) apk->entry_class[i + 1] = qualified[i] == '.' ? '/' : qualified[i];
    apk->entry_class[written + 1] = ';';
    apk->entry_class[written + 2] = 0;
    return 1;
}

int apk_extension_open(apk_extension *apk, const void *data, size_t size, char *error, size_t cap)
{
    *apk = (apk_extension){0};
    zip_member xml = {0}, dex = {0};
    const char *why = "Invalid APK archive, limits exceeded, or multidex APK";
    /* Certificate SHA-256 from the official repository's repo.json. The
     * second pin is the DER public key extracted from that certificate. */
    static const ApkSignerPin pin = {
        {0x9a,0xdd,0x65,0x5a,0x78,0xe9,0x6c,0x4e,0xc7,0xa5,0x3e,0xf8,0x9d,0xcc,0xb5,0x57,0xcb,0x5d,0x76,0x74,0x89,0xfa,0xc5,0xe7,0x85,0xd6,0x71,0xa5,0xa7,0x5d,0x4d,0xa2},
        {0xba,0x4f,0xd5,0x66,0x82,0xa0,0x28,0x35,0x0b,0x87,0x41,0xae,0x72,0xe2,0x86,0xe5,0xa1,0x36,0x81,0xdb,0x14,0x93,0xb5,0x0b,0x93,0x4d,0x54,0x53,0x74,0x36,0x9b,0xbc}
    };
    size_t signed_end;
    if (!apk_v2_verify(data,size,&pin,&signed_end)) {
        if (cap) snprintf(error,cap,"APK signer, signed content, or v2 profile rejected");
        return 0;
    }
    if (zip_find(data, size, signed_end, &xml, &dex)) {
        uint8_t *payload = extract(&xml);
        int valid = payload ? manifest(apk, payload, xml.size) : 0;
        free(payload);
        why = valid < 0 ? "Torrent extension excluded" : "Invalid Mihon extension manifest";
        if (valid == 1) {
            apk->dex = extract(&dex);
            if (apk->dex) {
                apk->dex_size = dex.size;
                if (cap) *error = 0;
                return 1;
            }
            why = "Unable to extract APK bytecode";
        }
    }
    *apk = (apk_extension){0};
    if (cap) snprintf(error, cap, "%s", why);
    return 0;
}

void apk_extension_close(apk_extension *apk)
{
    free(apk->dex);
    *apk = (apk_extension){0};
}
