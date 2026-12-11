/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../nyx/nyx_gui/frontend/widgets/wlan_draft_save.h"
#include "../bdk/storage/fs_session.h"
struct file {unsigned present,n;uint8_t b[WP_LIMIT+1];};
static struct file files[3];
static unsigned calls,fail,short_write,corrupt,rollback,mutations;
static const struct fs_session *checked_session;
static int slot(const char *path)
{
    if(!strcmp(path,WP_PATH))return 0;
    if(!strcmp(path,WP_STAGE))return 1;
    assert(!strcmp(path,WP_BACKUP));return 2;
}
static int fault(void){
    if(checked_session)assert(checked_session->phase==FS_MOUNTED&&fs_held(checked_session));
    return ++calls==fail;
}
FRESULT f_stat(const TCHAR *p,FILINFO *i)
{(void)i;return fault()?FR_DISK_ERR:files[slot(p)].present?FR_OK:FR_NO_FILE;}
FRESULT f_unlink(const TCHAR *p)
{
    if(fault())return FR_DISK_ERR;
    int i=slot(p);if(!files[i].present)return FR_NO_FILE;
    files[i].present=0;mutations++;return FR_OK;
}
FRESULT f_rename(const TCHAR *p,const TCHAR *q)
{
    int a=slot(p),b=slot(q);
    if(fault()||(rollback&&a==2&&b==0))return FR_DISK_ERR;
    if(!files[a].present)return FR_NO_FILE;
    if(files[b].present)return FR_EXIST;
    files[b]=files[a];files[a].present=0;mutations++;return FR_OK;
}
FRESULT f_open(FIL *f,const TCHAR *p,unsigned mode)
{
    if(fault())return FR_DISK_ERR;
    int i=slot(p);
    if(mode==FA_READ&&!files[i].present)return FR_NO_FILE;
    if(mode&FA_CREATE_ALWAYS){files[i].present=1;files[i].n=0;mutations++;}
    *f=(FIL){i,mode};return FR_OK;
}
FRESULT f_read(FIL *f,void *b,UINT n,UINT *out)
{
    if(fault())return FR_DISK_ERR;
    *out=files[f->slot].n<n?files[f->slot].n:n;
    memcpy(b,files[f->slot].b,*out);return FR_OK;
}
FRESULT f_write(FIL *f,const void *b,UINT n,UINT *out)
{
    if(fault())return FR_DISK_ERR;
    assert(f->slot==1&&n<=WP_LIMIT);
    if(short_write)n--;
    memcpy(files[1].b,b,n);files[1].n=n;*out=n;mutations++;
    if(corrupt)files[1].b[0]^=1;
    return FR_OK;
}
FRESULT f_sync(FIL *f){(void)f;return fault()?FR_DISK_ERR:FR_OK;}
FRESULT f_close(FIL *f){(void)f;return fault()?FR_DISK_ERR:FR_OK;}
static struct wp_list sample(unsigned priority)
{
    struct wp_list d={.count=1};
    d.item[0]=(struct wp_profile){.id={1},.ref={2},.ssid={'x'},.len=1,
        .security=WP_WPA2,.priority=(uint8_t)priority};
    return d;
}
static void seed(int i,const struct wp_list *d)
{
    files[i].n=(unsigned)wp_encode(d,files[i].b,sizeof files[i].b);
    assert(files[i].n);files[i].present=1;
}
static void reset(void)
{memset(files,0,sizeof files);calls=fail=short_write=corrupt=rollback=mutations=0;}
static void expect(const struct wp_list *d,enum wp_source src)
{
    struct wp_list out={0};enum wp_source s=WP_ABSENT;
    assert(wp_committed(&out,&s)==WP_OK&&s==src&&wp_equal(d,&out));
}
struct lock { unsigned busy,held,claims,releases; };
static int claim(void *ctx)
{
    struct lock *l=ctx;l->claims++;
    if(l->busy||l->held)return 0;
    l->held=1;return 1;
}
static int release(void *ctx)
{
    struct lock *l=ctx;assert(l->held);l->held=0;l->releases++;return 1;
}
static unsigned draft_tests(void)
{
    unsigned cases=0;
    struct wp_list a=sample(20),b=sample(80);
    for(unsigned mode=0;mode<8;mode++){
        reset();seed(0,&a);
        struct wd_draft d={0};assert(wd_begin(&d,&a));
        d.list=b;enum wp_source source=WP_PRIMARY;
        struct lock l={0};struct wd_storage storage={&l,claim,release};
        if(mode==0)l.busy=1;
        if(mode==1)d.armed=1;
        if(mode==2)seed(0,&b);
        if(mode==3)fail=1;
        if(mode==4)d.list.item[0].priority=255;
        if(mode==5)source=(enum wp_source)-1;
        if(mode==6){files[2]=files[0];files[0].present=0;source=WP_RECOVERED;}
        struct wd_draft prior=d;
        enum wd_save_result r=wd_save(&d,&source,&storage);
        static const enum wd_save_result expected[]={WD_BUSY,WD_BAD_DRAFT,WD_CONFLICT,
            WD_IO,WD_BAD_DRAFT,WD_BAD_DRAFT,WD_SAVED,WD_SAVED};
        assert(r==expected[mode]&&!l.held);
        if(mode==0||mode==1||mode==4||mode==5)
            assert(!calls&&!mutations&&!l.releases);
        if(mode==2||mode==3||mode>=6)assert(l.claims==1&&l.releases==1);
        if(mode<6)assert(!memcmp(&d,&prior,sizeof d));
        else{assert(wp_equal(&d.original,&b)&&source==WP_PRIMARY);expect(&b,WP_PRIMARY);}
        cases++;
    }
    reset();seed(2,&a);
    struct wd_draft d={0};assert(wd_begin(&d,&a));
    enum wp_source source=WP_RECOVERED;
    struct lock l={0};struct wd_storage storage={&l,claim,release};
    assert(wd_save(&d,&source,&storage)==WD_SAVED&&source==WP_RECOVERED&&!mutations);
    assert(l.claims==1&&l.releases==1);cases++;
    assert(wd_step(&d,WD_PLUS));
    assert(wd_save(&d,&source,&storage)==WD_SAVED&&source==WP_PRIMARY);
    assert(wd_step(&d,WD_PLUS));
    assert(wd_save(&d,&source,&storage)==WD_SAVED&&d.original.item[0].priority==22);
    assert(l.claims==3&&l.releases==3);cases++;
    return cases;
}
struct fs_lab {struct so_medium m;unsigned mounted,fail,steps;};
static unsigned evidence(void *ctx)
{
    struct fs_lab *l=ctx;
    return l->mounted||(l->fail==4&&l->steps)?0:SO_READY;
}
static int mount_fs(void *ctx)
{
    struct fs_lab *l=ctx;assert(l->m.owner==SO_FAT&&l->m.state==SO_HELD);
    l->steps++;if(l->fail==1)return 0;l->mounted=1;return 1;
}
static int flush_fs(void *ctx)
{
    struct fs_lab *l=ctx;assert(l->mounted&&l->m.state==SO_HELD);
    l->steps++;return l->fail!=2;
}
static int unmount_fs(void *ctx)
{
    struct fs_lab *l=ctx;assert(l->mounted&&l->m.state==SO_HELD);
    l->steps++;if(l->fail==3)return 0;l->mounted=0;return 1;
}
static const struct fs_ops fs_backend={evidence,mount_fs,flush_fs,unmount_fs};
static unsigned session_tests(void)
{
    unsigned cases=0;
    struct wp_list a=sample(20);
    for(unsigned mode=0;mode<6;mode++){
        reset();seed(0,&a);
        struct fs_lab l={.fail=mode};
        struct fs_session session={.medium=&l.m,.ops=&fs_backend,.ctx=&l};
        struct wd_storage storage={&session,fs_open,fs_close};
        struct wd_draft d={0};assert(wd_begin(&d,&a)&&wd_step(&d,WD_PLUS));
        enum wp_source source=WP_PRIMARY;
        struct so_ticket other={0};
        if(mode==5)assert(so_claim(&l.m,SO_USB,SO_READ,SO_READY,&other));
        checked_session=&session;
        enum wd_save_result r=wd_save(&d,&source,&storage);
        checked_session=NULL;
        assert(r==(mode==0?WD_SAVED:mode==5?WD_BUSY:WD_UNCERTAIN));
        assert(d.original.item[0].priority==(mode==0?21:20));
        if(mode==0){
            assert(l.m.state==SO_IDLE&&!l.mounted&&session.phase==FS_CLOSED);
            assert(so_claim(&l.m,SO_USB,SO_READ,SO_READY,&other));
        }else if(mode==5)assert(l.m.owner==SO_USB&&!calls&&!l.steps);
        else{
            assert(l.m.state==SO_FAULT&&session.phase==FS_FAULT);
            assert(!so_claim(&l.m,SO_USB,SO_READ,SO_READY,&other));
            assert(fs_open(&session)==-1);
        }
        if(mode==1)assert(!calls&&!mutations);
        if(mode>=2&&mode<=4)assert(mutations); /* commit may already be visible */
        cases++;
    }
    return cases;
}
int main(void)
{
    struct wp_list a=sample(20),b=sample(80),c=sample(50),empty={0};
    unsigned cases=0;
    reset();seed(0,&a);seed(2,&c);
    assert(wp_save(&b,&a,WP_PRIMARY)==WP_OK);
    unsigned operations=calls;
    expect(&b,WP_PRIMARY);
    struct wp_list old={0};assert(wp_read_path(WP_BACKUP,&old)==WP_OK&&wp_equal(&old,&a));
    cases++;
    for(unsigned i=1;i<=operations;i++){
        reset();seed(0,&a);seed(2,&c);fail=i;
        assert(wp_save(&b,&a,WP_PRIMARY)!=WP_OK);
        fail=0;expect(&a,WP_PRIMARY);cases++;
    }
    reset();seed(0,&a);fail=operations;rollback=1;
    /* With a missing old backup, unlink returns NO_FILE as expected. */
    assert(wp_save(&b,&a,WP_PRIMARY)==WP_ERROR);
    fail=rollback=0;expect(&a,WP_RECOVERED);cases++;
    for(unsigned i=0;i<2;i++){
        reset();seed(0,&a);short_write=i==0;corrupt=i==1;
        assert(wp_save(&b,&a,WP_PRIMARY)==WP_ERROR);expect(&a,WP_PRIMARY);cases++;
    }
    for(unsigned source=0;source<3;source++){
        reset();seed(0,&c);
        assert(wp_save(&b,&a,(enum wp_source)source)!=WP_OK&&!mutations);
        expect(&c,WP_PRIMARY);cases++;
    }
    reset();seed(2,&a);seed(1,&c);
    assert(wp_save(&b,&a,WP_RECOVERED)==WP_OK);expect(&b,WP_PRIMARY);cases++;
    reset();seed(2,&a);
    assert(wp_save(&b,&a,WP_PRIMARY)==WP_CONFLICT&&!mutations);cases++;
    reset();seed(0,&a);
    assert(wp_save(&a,&a,WP_PRIMARY)==WP_OK&&!mutations);cases++;
    reset();seed(1,&a);
    assert(wp_save(&b,&empty,WP_ABSENT)==WP_OK);expect(&b,WP_PRIMARY);cases++;
    reset();seed(0,&a);seed(2,&c);files[0].b[0]^=1;
    assert(wp_save(&b,&a,WP_PRIMARY)==WP_INVALID&&!mutations);cases++;
    reset();seed(2,&a);files[2].b[0]^=1;
    assert(wp_save(&b,&empty,WP_ABSENT)==WP_INVALID&&!mutations);cases++;
    reset();seed(0,&a);
    assert(wp_save(&empty,&a,WP_PRIMARY)==WP_OK);expect(&empty,WP_PRIMARY);cases++;
    reset();assert(wp_save(&b,&empty,WP_ABSENT)==WP_OK);
    unsigned first_ops=calls;
    for(unsigned i=1;i<=first_ops;i++){
        reset();fail=i;
        assert(wp_save(&b,&empty,WP_ABSENT)!=WP_OK);
        fail=0;enum wp_source source=WP_PRIMARY;
        assert(wp_committed(&old,&source)==WP_MISSING&&source==WP_ABSENT);
        cases++;
    }
    reset();seed(2,&a);
    assert(wp_save(&b,&a,WP_RECOVERED)==WP_OK);
    unsigned recovery_ops=calls;
    for(unsigned i=1;i<=recovery_ops;i++){
        reset();seed(2,&a);fail=i;
        assert(wp_save(&b,&a,WP_RECOVERED)!=WP_OK);
        fail=0;enum wp_source source=WP_ABSENT;
        assert(wp_committed(&old,&source)==WP_OK&&wp_equal(&old,&a));
        cases++;
    }
    reset();seed(0,&a);
    assert(wp_save(&b,&a,(enum wp_source)-1)==WP_INVALID&&!calls);cases++;
    cases+=draft_tests()+session_tests();
    printf("WLAN metadata commit: %u cases PASS (%u save operations)\n",cases,operations);
}
