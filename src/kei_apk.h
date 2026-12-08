/* SPDX-License-Identifier: GPL-3.0-only
 * Adapted from the user-owned AnimeTail3DS network development APK parser. */
#ifndef MANGA_KEI_APK_H
#define MANGA_KEI_APK_H

#include <stddef.h>
#include <stdint.h>

#define APK_MAX_BYTES (8u * 1024u * 1024u)
#define APK_MAX_DEX (4u * 1024u * 1024u)

typedef struct {
    char package[160];
    char entry_class[240]; /* DEX descriptor, for example Lorg/example/Extension; */
    uint32_t version_code;
    uint8_t *dex;
    size_t dex_size;
} apk_extension;

/* Reads the archive in memory. Never writes to the filesystem or loads native code. */
int apk_extension_open(apk_extension *apk, const void *data, size_t size,
                       char *error, size_t error_size);
void apk_extension_close(apk_extension *apk);

#endif
