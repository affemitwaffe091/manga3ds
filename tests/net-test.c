#include "../src/net.h"
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
int main(void){
 assert(net_init(NULL)==0);
 assert(net_valid_url("https://example.com/a"));assert(!net_valid_url("http://example.com"));assert(!net_valid_url("https://127.0.0.1"));assert(!net_valid_url("https://user:pass@example.com"));assert(!net_valid_url("https://example.com:444/"));assert(!net_valid_url("file:///etc/passwd"));assert(!net_valid_url("https://192.168.1.1"));assert(!net_valid_url("https://localhost/"));
 assert(net_header_valid("Referer","https://example.com"));assert(!net_header_valid("Host","evil"));assert(!net_header_valid("X-Test","x\r\nY: z"));
 assert(!net_public_ipv4(0x7f000001));assert(!net_public_ipv4(0xc0a80101));assert(net_public_ipv4(0x08080808));
 Response r;char err[160];atomic_bool cancel=true;NetBudget b={&cancel,net_now()+2000,0,0};
 assert(net_request(&b,"https://example.com","GET",NULL,0,NULL,0,&r,err)==-1);assert(b.requests==0);
 atomic_store(&cancel,false);assert(net_request(&b,"http://example.com","GET",NULL,0,NULL,0,&r,err)==-1);
 net_exit();puts("PASS: URL, IP, header, cancellation and request validation");
}
