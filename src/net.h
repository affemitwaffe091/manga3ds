#ifndef MANGA_NET_H
#define MANGA_NET_H
#include <stddef.h>
#include <stdint.h>
#include <stdatomic.h>
#include <curl/curl.h>
typedef struct { char *key,*value; } Header;
typedef struct { unsigned char *data; size_t len,capacity; long status; int size_limit; char *url; Header headers[64]; size_t count; } Response;
typedef struct { atomic_bool *cancel; uint64_t deadline; size_t bytes; unsigned requests; CURL **reuse; } NetBudget;
uint64_t net_now(void);
int net_init(const char *ca);
void net_exit(void);
void net_set_ui_priority(int ui);
int net_public_ipv4(uint32_t ip);
int net_valid_url(const char *url);
int net_header_valid(const char *k,const char *v);
enum { NET_RESPONSE_TOO_LARGE = -2 };
int net_request(NetBudget *b,const char *url,const char *method,const unsigned char *body,size_t bodylen,const Header *h,size_t count,Response *out,char err[160]);
/* Bounded image transfer. Ordinary GET fallback when byte ranges are
 * unsupported; validated segments share a per-source connection pool. */
int net_image_request(NetBudget *b,CURLM **pool,const char *url,
    const Header *h,size_t count,Response *out,char err[160]);
void net_free(Response *r);
#endif
