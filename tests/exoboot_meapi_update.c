#include <assert.h>
#include <string.h>
#include "../exoboot/remote/meapi_update.h"
struct fs { int a,c,b; unsigned step,fail1,fail2,check,old; };
static int *file(struct fs *f,const char *p){return *p=='a'?&f->a:*p=='c'?&f->c:&f->b;}
static unsigned move(void *ctx,const char *a,const char *b){
    struct fs *f=ctx; ++f->step;
    if(f->step==f->fail1||f->step==f->fail2)return 7;
    int *src=file(f,a),*dst=file(f,b);
    if(!*src||*dst)return 9;
    *dst=*src;*src=0;return 0;
}
static struct ma_act_report check_new(void *ctx,const char *p){
    struct fs *f=ctx;return ma_result(f->check||*file(f,p)!=2?ACT_HASH_MISMATCH:0,0);
}
static struct ma_act_report check_old(void *ctx,const char *p){
    struct fs *f=ctx;return ma_result(f->old||*file(f,p)!=1?ACT_HASH_MISMATCH:0,0);
}
static void test(unsigned fail1,unsigned fail2,unsigned check,unsigned old,unsigned expect,int a,int c,int b){
    struct fs f={.a=1,.c=2,.fail1=fail1,.fail2=fail2,.check=check,.old=old};
    struct ma_act_report v=ma_promote(&f,move,check_new,check_old,"a","c","b");
    assert(v.code==expect&&f.a==a&&f.c==c&&f.b==b);
    assert(f.a==1||f.b==1); /* old image always retained by modeled operations */
}
struct scan {unsigned free,fail,calls;};
static enum ma_backup_state scan_slot(void *ctx,unsigned slot){
    struct scan *s=ctx;
    assert(s->calls++==slot);
    if(slot==s->fail)return MA_BACKUP_UNREADABLE;
    return slot==s->free?MA_BACKUP_ABSENT:MA_BACKUP_OCCUPIED;
}
int main(void){
    for(unsigned free=0;free<=100;free++)
    for(unsigned fail=0;fail<=100;fail++){
        struct scan s={free,fail,0};
        unsigned slot=999;
        int expected=free<100&&free<fail;
        assert(ma_find_backup(&s,scan_slot,&slot)==expected);
        assert(slot==(expected?free:999));
        unsigned stop=free<fail?free:fail;
        assert(s.calls==(stop<100?stop+1:100));
    }
    test(0,0,0,0,ACT_OK,2,0,1);
    test(1,0,0,0,ACT_BACKUP_FAILED,1,2,0);
    test(2,0,0,0,ACT_PROMOTE_FAILED,1,2,0);
    test(2,3,0,0,ACT_ROLLBACK_FAILED,0,2,1);
    test(0,0,1,0,ACT_VERIFY_FAILED,1,2,0);
    test(3,0,1,0,ACT_ROLLBACK_FAILED,2,0,1);
    test(4,0,1,0,ACT_ROLLBACK_FAILED,0,2,1);
    test(0,0,1,1,ACT_VERIFY_OLD_FAILED,1,2,0);
    test(2,0,0,1,ACT_VERIFY_OLD_FAILED,1,2,0);
    return 0;
}
