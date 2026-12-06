/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_IMAGE_PATH_H
#define EXO_IMAGE_PATH_H
#include <stddef.h>
#include <string.h>
/* SD-relative paths for the new isolated image namespace only. Legacy
 * Hekate paths are deliberately not interpreted by this API. ASCII names
 * avoid FAT aliasing/normalization ambiguity; a filesystem adapter must
 * still verify regular file type and exclusive ownership. */
enum exo_image_kind { EXO_IMAGE_RAW=1, EXO_IMAGE_ISO, EXO_IMAGE_QCOW2, EXO_IMAGE_VHDX };
static inline int exo_image_char(char c)
{return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-';}
static inline enum exo_image_kind exo_image_path(const char *p)
{
    if(!p)return 0;
    const char *name;
    int optical=0;
    if(!strncmp(p,"exoboot/iso/",12)){name=p+12;optical=1;}
    else if(!strncmp(p,"exoboot/disks/",14))name=p+14;
    else return 0;
    size_t n=0;
    while(n<65 && name[n] && exo_image_char(name[n]))n++;
    if(!n || n>64 || name[n]!='.')return 0;
    const char *ext=name+n;
    if(optical)return !strcmp(ext,".iso")?EXO_IMAGE_ISO:0;
    if(!strcmp(ext,".img")||!strcmp(ext,".raw"))return EXO_IMAGE_RAW;
    if(!strcmp(ext,".qcow2"))return EXO_IMAGE_QCOW2;
    if(!strcmp(ext,".vhdx"))return EXO_IMAGE_VHDX;
    return 0;
}
#endif
