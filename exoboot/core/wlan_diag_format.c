/* SPDX-License-Identifier: GPL-2.0-only */
#include "wlan_diag_format.h"
#include <stdarg.h>
#include <limits.h>
struct wdf {char *out;size_t size,n;};
static int emit(struct wdf *w,char c)
{
    if(w->n==INT_MAX)return 0;
    if(w->size&&w->n<w->size-1)w->out[w->n]=c;
    w->n++;return 1;
}
int wdf_snprintf(char *out,size_t size,const char *fmt,...)
{
    if((size&&!out)||!fmt)return -1;
    struct wdf w={out,size,0};
    va_list ap;va_start(ap,fmt);
    int ok=1;
    while(*fmt&&ok){
        char c=*fmt++;
        if(c!='%'){ok=emit(&w,c);continue;}
        switch(*fmt){
        case '%':ok=emit(&w,'%');break;
        case 's':{
            const char *s=va_arg(ap,const char *);
            if(!s){ok=0;break;}
            while(*s&&ok)ok=emit(&w,*s++);
            break;
        }
        case 'u':{
            unsigned v=va_arg(ap,unsigned);char buf[sizeof v*3];unsigned n=0;
            do{buf[n++]=(char)('0'+v%10);v/=10;}while(v);
            while(n&&ok)ok=emit(&w,buf[--n]);
            break;
        }
        default:ok=0;break;
        }
        if(ok)fmt++;
    }
    va_end(ap);
    if(size)out[ok?(w.n<size?w.n:size-1):0]=0;
    return ok?(int)w.n:-1;
}
