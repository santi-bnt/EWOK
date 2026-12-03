#include "ewok_auth.h"

#include <string.h>

typedef struct { uint32_t h[8]; uint64_t bits; uint8_t block[64]; size_t used; } sha256_t;
static const uint32_t K[64] = {
  0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
  0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
  0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
  0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
  0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
  0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
  0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
  0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
};
static uint32_t rr(uint32_t x,unsigned n){return (x>>n)|(x<<(32u-n));}
static void transform(sha256_t *s,const uint8_t *p){
 uint32_t w[64],a,b,c,d,e,f,g,h,t1,t2; unsigned i;
 for(i=0;i<16;i++) w[i]=((uint32_t)p[4*i]<<24)|((uint32_t)p[4*i+1]<<16)|((uint32_t)p[4*i+2]<<8)|p[4*i+3];
 for(i=16;i<64;i++){uint32_t x=w[i-15],y=w[i-2];w[i]=(rr(x,7)^rr(x,18)^(x>>3))+w[i-16]+(rr(y,17)^rr(y,19)^(y>>10))+w[i-7];}
 a=s->h[0];b=s->h[1];c=s->h[2];d=s->h[3];e=s->h[4];f=s->h[5];g=s->h[6];h=s->h[7];
 for(i=0;i<64;i++){t1=h+(rr(e,6)^rr(e,11)^rr(e,25))+((e&f)^(~e&g))+K[i]+w[i];t2=(rr(a,2)^rr(a,13)^rr(a,22))+((a&b)^(a&c)^(b&c));h=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2;}
 s->h[0]+=a;s->h[1]+=b;s->h[2]+=c;s->h[3]+=d;s->h[4]+=e;s->h[5]+=f;s->h[6]+=g;s->h[7]+=h;
}
static void init(sha256_t *s){static const uint32_t iv[8]={0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u};memcpy(s->h,iv,sizeof(iv));s->bits=0;s->used=0;}
static void update(sha256_t *s,const uint8_t *p,size_t n){size_t take;s->bits+=(uint64_t)n*8u;while(n){take=64u-s->used;if(take>n)take=n;memcpy(s->block+s->used,p,take);s->used+=take;p+=take;n-=take;if(s->used==64u){transform(s,s->block);s->used=0;}}}
static void finish(sha256_t *s,uint8_t out[32]){size_t i;uint64_t bits=s->bits;s->block[s->used++]=0x80u;if(s->used>56u){memset(s->block+s->used,0,64u-s->used);transform(s,s->block);s->used=0;}memset(s->block+s->used,0,56u-s->used);for(i=0;i<8;i++)s->block[63u-i]=(uint8_t)(bits>>(8u*i));transform(s,s->block);for(i=0;i<8;i++){out[4*i]=(uint8_t)(s->h[i]>>24);out[4*i+1]=(uint8_t)(s->h[i]>>16);out[4*i+2]=(uint8_t)(s->h[i]>>8);out[4*i+3]=(uint8_t)s->h[i];}memset(s,0,sizeof(*s));}
static void sha256(const uint8_t *m,size_t n,uint8_t out[32]){sha256_t s;init(&s);if(n)update(&s,m,n);finish(&s,out);}

void ewok_hmac_sha256(const uint8_t *key,size_t kn,const uint8_t *m,size_t n,uint8_t tag[32]){
 uint8_t k[64]={0},inner[32],ipad[64],opad[64];sha256_t s;size_t i;
 if(key==NULL||tag==NULL||(m==NULL&&n!=0u)){if(tag)memset(tag,0,32);return;}
 if(kn>64u)sha256(key,kn,k);else if(kn)memcpy(k,key,kn);
 for(i=0;i<64;i++){ipad[i]=(uint8_t)(k[i]^0x36u);opad[i]=(uint8_t)(k[i]^0x5cu);}
 init(&s);update(&s,ipad,64);if(n)update(&s,m,n);finish(&s,inner);init(&s);update(&s,opad,64);update(&s,inner,32);finish(&s,tag);
 memset(k,0,sizeof(k));memset(inner,0,sizeof(inner));memset(ipad,0,sizeof(ipad));memset(opad,0,sizeof(opad));
}
bool ewok_auth_constant_time_equal(const uint8_t *a,const uint8_t *b,size_t n){uint8_t d=0;size_t i;if(!a||!b)return false;for(i=0;i<n;i++)d|=(uint8_t)(a[i]^b[i]);return d==0u;}
static void put32(uint8_t *p,uint32_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24);}
static void put64(uint8_t *p,uint64_t v){put32(p,(uint32_t)v);put32(p+4,(uint32_t)(v>>32));}
void ewok_auth_make_session_proof(const uint8_t key[32],uint32_t id,uint64_t epoch,const uint8_t challenge[16],uint8_t tag[32]){uint8_t m[41];if(!key||!challenge||!tag)return;memcpy(m,"EWOK-SESSION",12);m[12]=EWOK_AUTH_PROTOCOL_VERSION;put32(m+13,id);put64(m+17,epoch);memcpy(m+25,challenge,16);ewok_hmac_sha256(key,32,m,sizeof(m),tag);memset(m,0,sizeof(m));}
void ewok_auth_derive_challenge(const uint8_t key[32],uint32_t id,uint64_t epoch,uint8_t challenge[16]){uint8_t m[25],tag[32];if(!key||!challenge||epoch==0u)return;memcpy(m,"EWOK-CHAL-v2",12);put32(m+12,id);put64(m+16,epoch);m[24]=EWOK_AUTH_PROTOCOL_VERSION;ewok_hmac_sha256(key,32,m,sizeof(m),tag);memcpy(challenge,tag,16);memset(m,0,sizeof(m));memset(tag,0,sizeof(tag));}
ewok_auth_status_t ewok_auth_accept_session(const uint8_t key[32],uint32_t id,uint64_t epoch,const uint8_t challenge[16],const uint8_t proof[32],ewok_auth_session_t *s){uint8_t expected[32];if(!key||!challenge||!proof||!s||epoch==0u)return EWOK_AUTH_INVALID_ARGUMENT;ewok_auth_make_session_proof(key,id,epoch,challenge,expected);if(!ewok_auth_constant_time_equal(expected,proof,32)){memset(s,0,sizeof(*s));return EWOK_AUTH_BAD_MAC;}memset(s,0,sizeof(*s));s->established=true;s->device_id=id;s->epoch=epoch;memcpy(s->challenge,challenge,16);return EWOK_AUTH_OK;}
static bool serialize(const ewok_authenticated_command_t *c,uint8_t m[108],size_t *n){size_t p=0;if(!c||c->payload_length>EWOK_AUTH_MAX_PAYLOAD)return false;memcpy(m,"EWOK-CMD",8);p=8;m[p++]=EWOK_AUTH_PROTOCOL_VERSION;m[p++]=c->type;put32(m+p,c->device_id);p+=4;put64(m+p,c->epoch);p+=8;memcpy(m+p,c->challenge,16);p+=16;put32(m+p,c->sequence);p+=4;m[p++]=(uint8_t)c->payload_length;m[p++]=(uint8_t)(c->payload_length>>8);if(c->payload_length){memcpy(m+p,c->payload,c->payload_length);p+=c->payload_length;}*n=p;return true;}
void ewok_auth_sign_command(const uint8_t key[32],const ewok_authenticated_command_t *c,uint8_t tag[32]){uint8_t m[108];size_t n;if(!key||!tag||!serialize(c,m,&n)){if(tag)memset(tag,0,32);return;}ewok_hmac_sha256(key,32,m,n,tag);memset(m,0,sizeof(m));}
ewok_auth_status_t ewok_auth_verify_command(const uint8_t key[32],ewok_auth_session_t *s,const ewok_authenticated_command_t *c,const uint8_t tag[32]){uint8_t expected[32];if(!key||!s||!c||!tag||c->payload_length>EWOK_AUTH_MAX_PAYLOAD)return EWOK_AUTH_INVALID_ARGUMENT;if(!s->established)return EWOK_AUTH_NO_SESSION;if(c->device_id!=s->device_id||c->epoch!=s->epoch||!ewok_auth_constant_time_equal(c->challenge,s->challenge,16))return EWOK_AUTH_NO_SESSION;if(c->sequence==0u||c->sequence<=s->last_sequence)return EWOK_AUTH_REPLAY;ewok_auth_sign_command(key,c,expected);if(!ewok_auth_constant_time_equal(expected,tag,32))return EWOK_AUTH_BAD_MAC;s->last_sequence=c->sequence;memset(expected,0,sizeof(expected));return EWOK_AUTH_OK;}
