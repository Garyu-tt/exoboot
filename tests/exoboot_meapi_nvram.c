#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../bdk/net/meapi_nvram.h"
static size_t fixture(uint8_t *p,const char *body,size_t n)
{
    size_t padded=(n+4)&~(size_t)3;
    memset(p,0,padded+4);memcpy(p,body,n);
    unsigned w=(unsigned)(padded/4),inv=w^0xffffu;
    p[padded]=w;p[padded+1]=w>>8;p[padded+2]=inv;p[padded+3]=inv>>8;
    return padded+4;
}
int main(void)
{
    uint8_t b[4096],saved[4096];
    struct fn_info i,old;
    static const char valid[]="fixture_a=1\0fixture_b=abc\0";
    size_t n=fixture(b,valid,sizeof valid-1);
    assert(fn_inspect(b,n,&i)&&i.entries==2&&i.bytes==n);
    old=i;memcpy(saved,b,n);
    for(size_t k=0;k<n;k++){
        assert(!fn_inspect(b,k,&i));
        assert(!memcmp(&i,&old,sizeof i));
    }
    for(unsigned bit=0;bit<32;bit++){
        memcpy(b,saved,n);b[n-4+bit/8]^=(uint8_t)(1u<<(bit%8));
        assert(!fn_inspect(b,n,&i));
        assert(!memcmp(&i,&old,sizeof i));
    }
    static const char dup[]="a=1\0a=2\0";
    assert(!fn_inspect(b,fixture(b,dup,sizeof dup-1),&i));
    static const char bad[]="a\0";
    assert(!fn_inspect(b,fixture(b,bad,sizeof bad-1),&i));
    static const char empty[]="a=\0";
    assert(!fn_inspect(b,fixture(b,empty,sizeof empty-1),&i));
    static const char multi[]="0:board=1\0";
    assert(!fn_inspect(b,fixture(b,multi,sizeof multi-1),&i));
    static const char ctl[]="a=\x01\0";
    assert(!fn_inspect(b,fixture(b,ctl,sizeof ctl-1),&i));
    static const char prefix[]="a=1\0ab=2\0";
    assert(fn_inspect(b,fixture(b,prefix,sizeof prefix-1),&i)&&i.entries==2);
    char test[128];
    for(unsigned k=1;k<=80;k++){
        memset(test,'k',k);test[k]='=';test[k+1]='x';test[k+2]=0;
        assert(fn_inspect(b,fixture(b,test,k+3),&i)==(k<=FN_MAX_KEY));
    }
    puts("NVRAM: truncation, 32 token bit flips, key bounds, duplicate and padding validation PASS");
    return 0;
}
