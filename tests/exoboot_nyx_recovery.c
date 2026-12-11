#include <assert.h>
#include <string.h>
#include "../exoboot/core/nyx_recovery.h"
struct fs { int active; int backups[100]; int calls[101]; unsigned n; uint8_t img[160]; };
static void *load(void *ctx,int slot){
    struct fs *f=ctx;assert(f->n<101);f->calls[f->n++]=slot;
    int state=slot==EXO_NYX_ACTIVE?f->active:f->backups[slot];
    if(!state)return NULL;
    f->img[0x98]=state==2?'X':'G';
    return exo_nyx_valid(f->img,state==3?159:160)?f->img:NULL;
}
static void init(struct fs *f){
    memset(f,0,sizeof *f);
    memcpy(f->img+0x98,"GCTC195",7);f->img[0x9f]=EXO_NYX_TAG;
}
int main(void){
    struct fs f;int slot;
    init(&f);f.active=1;f.backups[99]=1;
    assert(exo_nyx_select(&f,load,&slot)&&slot==-1&&f.n==1);
    init(&f);f.backups[5]=1;
    assert(exo_nyx_select(&f,load,&slot)&&slot==5&&f.calls[1]==99&&f.n==96);
    init(&f);f.active=2;f.backups[99]=2;f.backups[98]=3;f.backups[97]=1;
    assert(exo_nyx_select(&f,load,&slot)&&slot==97&&f.n==4);
    init(&f);f.active=3;f.backups[0]=1;
    assert(exo_nyx_select(&f,load,&slot)&&slot==0&&f.n==101);
    init(&f);assert(!exo_nyx_select(&f,load,&slot)&&slot==EXO_NYX_NONE&&f.n==101);
    assert(!exo_nyx_valid(NULL,160));assert(!exo_nyx_valid(f.img,0));
    assert(!exo_nyx_valid(f.img,EXO_NYX_MAX_SIZE+1u));
    assert(exo_nyx_valid(f.img,160));f.img[0x9d]='x';assert(!exo_nyx_valid(f.img,160));
    return 0;
}
