#ifndef APK_V2_H
#define APK_V2_H
#include <stddef.h>
#include <stdint.h>
typedef struct {
 uint8_t certificate[32];
 uint8_t public_key[32]; /* SHA-256 of SubjectPublicKeyInfo from that certificate */
} ApkSignerPin;
/* Single signer, RSA PKCS#1 SHA-256, standard single-disk ZIP, no comment.
 * On success, local ZIP headers and compressed files must end at or before
 * signed_end. The APK signing block itself is outside the content digest. */
int apk_v2_verify(const uint8_t *apk,size_t size,const ApkSignerPin *pin,size_t *signed_end);
#endif
