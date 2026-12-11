/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_IPMI_VERIFIER_H
#define EXO_IPMI_VERIFIER_H
#include "credential_entry.h"
#include "ipmi_record.h"

/* Offline verifier record; never a WLAN password store.
 * Trusted providers implement CSPRNG and PBKDF2-HMAC-SHA256.
 * No file, listener, authentication session or firmware binding. */
#define IV_SIZE 96u
#define IV_SALT 16u
#define IV_DIGEST 32u
#define IV_ROUNDS 600000u
typedef int (*iv_random)(void *,unsigned char *,size_t);
typedef int (*iv_kdf)(void *,const unsigned char *,size_t,
    const unsigned char *,size_t,uint32_t,unsigned char *,size_t);
struct iv_provider { iv_random random; iv_kdf derive; void *ctx; };
static inline int iv_nonzero(const unsigned char *p,size_t n)
{
    unsigned v=0;while(n--)v|=*p++;return v!=0;
}
static inline int iv_password(const unsigned char *p,size_t n)
{
    if(!p||n<12||n>64)return 0;
    for(size_t i=0;i<n;i++)if(p[i]<32||p[i]>126)return 0;
    return 1;
}
static inline int iv_user(const char user[33])
{return user&&user[0]&&im_name_valid(user,33,IM_USERNAME);}
static inline int iv_valid(const unsigned char *b,size_t n)
{
    return b&&n==IV_SIZE&&!memcmp(b,"IPV1",4)&&b[4]==1&&b[5]==1&&
        !b[6]&&!b[7]&&im_get32(b+8)==IV_ROUNDS&&
        iv_nonzero(b+12,IV_SALT)&&iv_nonzero(b+28,IV_DIGEST)&&
        iv_user((const char *)(b+60))&&!b[93]&&!b[94]&&!b[95];
}
static inline int iv_create(unsigned char out[IV_SIZE],const char user[33],
    const unsigned char *password,size_t n,const struct iv_provider *p)
{
    if(!out||!iv_user(user)||!iv_password(password,n)||!p||!p->random||!p->derive)return 0;
    unsigned char b[IV_SIZE]={0};
    memcpy(b,"IPV1",4);b[4]=b[5]=1;im_put32(b+8,IV_ROUNDS);
    memcpy(b+60,user,33);
    int ok=p->random(p->ctx,b+12,IV_SALT)==1&&iv_nonzero(b+12,IV_SALT)&&
        p->derive(p->ctx,password,n,b+12,IV_SALT,IV_ROUNDS,b+28,IV_DIGEST)==1&&iv_valid(b,sizeof b);
    if(ok)memcpy(out,b,sizeof b);
    ce_zero(b,sizeof b);return ok;
}
/* Return only match/nonmatch. Caller must enforce access policy, bounded
 * rate and trusted storage; records are not authenticated or encrypted. */
static inline int iv_verify(const unsigned char *b,size_t size,const char user[33],
    const unsigned char *password,size_t n,const struct iv_provider *p)
{
    if(!iv_valid(b,size)||!iv_user(user)||!iv_password(password,n)||!p||!p->derive)return 0;
    unsigned char digest[IV_DIGEST]={0};
    int ok=p->derive(p->ctx,password,n,b+12,IV_SALT,IV_ROUNDS,digest,sizeof digest)==1;
    unsigned diff=0;
    for(unsigned i=0;i<IV_DIGEST;i++)diff|=digest[i]^b[28+i];
    for(unsigned i=0;i<33;i++)diff|=(unsigned char)user[i]^b[60+i];
    ce_zero(digest,sizeof digest);return ok&&diff==0;
}
#endif
