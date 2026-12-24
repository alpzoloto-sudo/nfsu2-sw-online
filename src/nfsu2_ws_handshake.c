#include "nfsu2_ws_handshake.h"
#include <stdio.h>
#include <string.h>
#define WS_GUID "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
typedef struct { uint32_t h[5]; uint64_t bits; uint8_t block[64]; size_t used; } sha1_ctx;
static uint32_t rol(uint32_t x,unsigned n){return (x<<n)|(x>>(32u-n));}
static void sha1_block(sha1_ctx*c,const uint8_t*p){
 uint32_t w[80],a,b,cc,d,e,f,k,t;unsigned i;
 for(i=0;i<16;i++)w[i]=((uint32_t)p[i*4]<<24)|((uint32_t)p[i*4+1]<<16)|((uint32_t)p[i*4+2]<<8)|p[i*4+3];
 for(i=16;i<80;i++)w[i]=rol(w[i-3]^w[i-8]^w[i-14]^w[i-16],1);
 a=c->h[0];b=c->h[1];cc=c->h[2];d=c->h[3];e=c->h[4];
 for(i=0;i<80;i++){if(i<20){f=(b&cc)|((~b)&d);k=0x5A827999u;}else if(i<40){f=b^cc^d;k=0x6ED9EBA1u;}else if(i<60){f=(b&cc)|(b&d)|(cc&d);k=0x8F1BBCDCu;}else{f=b^cc^d;k=0xCA62C1D6u;}t=rol(a,5)+f+e+k+w[i];e=d;d=cc;cc=rol(b,30);b=a;a=t;}
 c->h[0]+=a;c->h[1]+=b;c->h[2]+=cc;c->h[3]+=d;c->h[4]+=e;
}
static void sha1_init(sha1_ctx*c){static const uint32_t iv[5]={0x67452301u,0xEFCDAB89u,0x98BADCFEu,0x10325476u,0xC3D2E1F0u};memcpy(c->h,iv,sizeof iv);c->bits=0;c->used=0;}
static void sha1_update(sha1_ctx*c,const uint8_t*p,size_t n){c->bits+=(uint64_t)n*8u;while(n){size_t z=64-c->used;if(z>n)z=n;memcpy(c->block+c->used,p,z);c->used+=z;p+=z;n-=z;if(c->used==64){sha1_block(c,c->block);c->used=0;}}}
static void sha1_final(sha1_ctx*c,uint8_t out[20]){uint64_t bits=c->bits;unsigned i;c->block[c->used++]=0x80;if(c->used>56){memset(c->block+c->used,0,64-c->used);sha1_block(c,c->block);c->used=0;}memset(c->block+c->used,0,56-c->used);for(i=0;i<8;i++)c->block[63-i]=(uint8_t)(bits>>(i*8));sha1_block(c,c->block);for(i=0;i<5;i++){out[i*4]=(uint8_t)(c->h[i]>>24);out[i*4+1]=(uint8_t)(c->h[i]>>16);out[i*4+2]=(uint8_t)(c->h[i]>>8);out[i*4+3]=(uint8_t)c->h[i];}}
static size_t b64(const uint8_t*in,size_t n,char*out){static const char tab[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";size_t i,o=0;for(i=0;i<n;i+=3){uint32_t v=(uint32_t)in[i]<<16;size_t rem=n-i;if(rem>1)v|=(uint32_t)in[i+1]<<8;if(rem>2)v|=in[i+2];out[o++]=tab[(v>>18)&63];out[o++]=tab[(v>>12)&63];out[o++]=rem>1?tab[(v>>6)&63]:'=';out[o++]=rem>2?tab[v&63]:'=';}return o;}
static int ci_equal(const char*a,size_t n,const char*b){size_t i;if(strlen(b)!=n)return 0;for(i=0;i<n;i++){char x=a[i],y=b[i];if(x>='A'&&x<='Z')x=(char)(x+32);if(y>='A'&&y<='Z')y=(char)(y+32);if(x!=y)return 0;}return 1;}
static int has_token(const char*v,size_t n,const char*w){size_t i=0;while(i<n){size_t s,e;while(i<n&&(v[i]==' '||v[i]=='\t'||v[i]==','))i++;s=i;while(i<n&&v[i]!=',')i++;e=i;while(e>s&&(v[e-1]==' '||v[e-1]=='\t'))e--;if(ci_equal(v+s,e-s,w))return 1;}return 0;}
int nfsu2_ws_handshake_build(char*out,size_t cap,const char*host,const char*path,const uint8_t nonce[16]){
 char key[25];int n;
 if(!out||!host||!path||!nonce||!host[0]||path[0]!='/'||strchr(host,'\r')||strchr(host,'\n')||strchr(path,'\r')||strchr(path,'\n'))return -1;
 b64(nonce,16,key);key[24]='\0';
 n=snprintf(out,cap,"GET %s HTTP/1.1\r\nHost: %s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: %s\r\nSec-WebSocket-Version: 13\r\n\r\n",path,host,key);
 if(n<0||(size_t)n>=cap)return -1;
 return n;
}
int nfsu2_ws_handshake_validate(const char*r,size_t len,const uint8_t nonce[16]){
 static const char status[]="HTTP/1.1 101 ";char key[25],accept[29];uint8_t digest[20];sha1_ctx c;size_t pos=0;int upgrade=0,connection=0,got_accept=0;
 if(!r||!nonce||len<sizeof(status)-1||memcmp(r,status,sizeof(status)-1)!=0)return -1;
 while(pos+1<len&&!(r[pos]=='\\r'&&r[pos+1]=='\\n'))pos++;
 if(pos+1>=len)return -1;
 pos+=2;
 b64(nonce,16,key);key[24]='\0';sha1_init(&c);sha1_update(&c,(const uint8_t*)key,24);sha1_update(&c,(const uint8_t*)WS_GUID,sizeof(WS_GUID)-1);sha1_final(&c,digest);b64(digest,20,accept);accept[28]='\0';
 while(pos<len){size_t end=pos,s,e,colon,v0,v1;while(end+1<len&&!(r[end]=='\r'&&r[end+1]=='\n'))end++;if(end+1>=len)return -1;if(end==pos)return upgrade&&connection&&got_accept&&end+2==len?0:-1;s=pos;e=end;pos=end+2;if(r[s]==' '||r[s]=='\t')return -1;colon=s;while(colon<e&&r[colon]!=':')colon++;if(colon==e)return -1;v0=colon+1;while(v0<e&&(r[v0]==' '||r[v0]=='\t'))v0++;v1=e;while(v1>v0&&(r[v1-1]==' '||r[v1-1]=='\t'))v1--;
  if(ci_equal(r+s,colon-s,"upgrade"))upgrade=ci_equal(r+v0,v1-v0,"websocket");
  else if(ci_equal(r+s,colon-s,"connection"))connection=has_token(r+v0,v1-v0,"upgrade");
  else if(ci_equal(r+s,colon-s,"sec-websocket-accept")){if(got_accept||!ci_equal(r+v0,v1-v0,accept))return -1;got_accept=1;}
 }
 return -1;
}
