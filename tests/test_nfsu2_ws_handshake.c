#include "../src/nfsu2_ws_handshake.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
int main(void){
 static const uint8_t nonce[16]={0x74,0x68,0x65,0x20,0x73,0x61,0x6d,0x70,0x6c,0x65,0x20,0x6e,0x6f,0x6e,0x63,0x65};
 static const char good[]="HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: keep-alive, Upgrade\r\nSec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n\r\n";
 char req[512];int n=nfsu2_ws_handshake_build(req,sizeof req,"nfsu2.xyz","/lan",nonce);
 assert(n>0&&strstr(req,"GET /lan HTTP/1.1\r\n")&&strstr(req,"Host: nfsu2.xyz\r\n")&&strstr(req,"Sec-WebSocket-Version: 13\r\n"));
 assert(nfsu2_ws_handshake_build(req,sizeof req,"bad\r\nhost","/lan",nonce)==-1);
 assert(nfsu2_ws_handshake_build(req,8,"nfsu2.xyz","/lan",nonce)==-1);
 assert(nfsu2_ws_handshake_validate(good,sizeof good-1,nonce)==0);
 assert(nfsu2_ws_handshake_validate(good,sizeof good-2,nonce)==-1);
 assert(nfsu2_ws_handshake_validate("HTTP/1.1 200 OK\r\n\r\n",19,nonce)==-1);
 puts("nfsu2_ws_handshake: OK");return 0;
}
