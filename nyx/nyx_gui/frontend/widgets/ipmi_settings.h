/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_IPMI_SETTINGS_H
#define EXO_IPMI_SETTINGS_H
#include <stdint.h>
#include <string.h>
/* Non-secret, volatile configuration draft. No account creation,
 * authentication, service activation, storage or network operations. */
enum im_field { IM_NONE, IM_HOSTNAME, IM_USERNAME, IM_PORT };
struct im_settings {
    char hostname[64],username[33];
    uint16_t port;
    unsigned mdns;
};
struct im_edit { enum im_field field; unsigned length; char text[64]; };
static inline int im_alnum(char c)
{return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9');}
static inline int im_char(enum im_field f,char c)
{
    if(f==IM_HOSTNAME)return im_alnum(c)||c=='-';
    if(f==IM_USERNAME)return im_alnum(c)||c=='_'||c=='-'||c=='.';
    return f==IM_PORT&&c>='0'&&c<='9';
}
static inline unsigned im_limit(enum im_field f)
{return f==IM_HOSTNAME?63:f==IM_USERNAME?32:f==IM_PORT?5:0;}
static inline int im_append(struct im_edit *e,char c)
{
    if(!e||e->length>=im_limit(e->field)||!im_char(e->field,c))return 0;
    e->text[e->length++]=c;e->text[e->length]=0;return 1;
}
static inline void im_backspace(struct im_edit *e)
{if(e&&e->length&&e->length<=63)e->text[--e->length]=0;}
static inline int im_commit(struct im_settings *d,const struct im_edit *e)
{
    if(!d||!e||!e->length||e->length>im_limit(e->field)||e->text[e->length])return 0;
    for(unsigned i=0;i<e->length;i++)if(!im_char(e->field,e->text[i]))return 0;
    if(e->field==IM_HOSTNAME){
        if(!im_alnum(e->text[0])||!im_alnum(e->text[e->length-1]))return 0;
        memset(d->hostname,0,sizeof d->hostname);
        for(unsigned i=0;i<e->length;i++){
            char c=e->text[i];d->hostname[i]=(c>='A'&&c<='Z')?c+32:c;
        }
    }else if(e->field==IM_USERNAME){
        if(!im_alnum(e->text[0]))return 0;
        memset(d->username,0,sizeof d->username);
        memcpy(d->username,e->text,e->length);
    }else if(e->field==IM_PORT){
        unsigned n=0;
        for(unsigned i=0;i<e->length;i++)n=n*10+(unsigned)(e->text[i]-'0');
        if(!n||n>65535)return 0;
        d->port=(uint16_t)n;
    }else return 0;
    return 1;
}
#endif
