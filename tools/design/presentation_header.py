#!/usr/bin/env python3
"""Generate shared localized inspection copy without another route authority."""
import argparse
import json
from pathlib import Path
import re
import sys

ROOT=Path(__file__).resolve().parents[2]

def generate(check=False):
    folder=ROOT/'design/exoboot-ui-r02'
    source=(ROOT/'nyx/nyx_gui/frontend/registry/root_routes.h').read_text()
    translations=json.loads((folder/'route-copy.json').read_text())
    details=json.loads((folder/'presentation.json').read_text())
    enum=re.search(r'enum\s*\{([^}]+)\}',source,re.S)
    if not enum:raise ValueError('missing canonical route enum')
    keys=re.findall(r'EXO_(?:PAGE|ROOT)_\w+',enum[1])
    keys.remove('EXO_PAGE_COUNT')
    if len(keys)!=17:raise ValueError('unexpected canonical route count')
    descriptions={}
    for key,name,description in re.findall(r'X\((EXO_ROOT_\w+),\s*"([^"]*)",\s*"([^"]*)"\)',source):descriptions[key]=description
    for parent,key,name,description in re.findall(r'X\((EXO_ROOT_\w+),\s*(EXO_PAGE_\w+),\s*"([^"]*)",\s*"([^"]*)"\)',source):descriptions[key]=description
    rows=[]
    for index,key in enumerate(keys):
        copy=details['legacyDetails'][key]
        short_ru=translations[key].get('ruDescription',copy.get('ruShort',''))
        if not short_ru:raise ValueError('missing Russian short description: '+key)
        rows.append(('',index,descriptions[key],short_ru,copy.get('surfaces',{}).get('companion',copy)['en'],copy.get('surfaces',{}).get('companion',copy)['ru']))
    for id,copy in details['routes'].items():rows.append((id,-1,copy['shortEn'],copy['shortRu'],copy.get('surfaces',{}).get('companion',copy)['en'],copy.get('surfaces',{}).get('companion',copy)['ru']))
    quote=lambda text:json.dumps(text,ensure_ascii=False)
    text=['/* Companion projection of root_routes.h, route-copy.json and presentation.json. */',
          '/* SPDX-License-Identifier: GPL-2.0-only */','#ifndef EXO_UI_PRESENTATION_H','#define EXO_UI_PRESENTATION_H','#include <stddef.h>','#include <string.h>',
          'typedef struct { const char *id; int legacy; const char *short_en,*short_ru,*details_en,*details_ru; } exp_route_copy;',
          'static const exp_route_copy exp_route_copies[] = {']
    for id,legacy,en,ru,de,dr in rows:text.append('    {'+quote(id)+', '+str(legacy)+', '+', '.join(quote(v) for v in (en,ru,de,dr))+'},')
    text += ['};','static inline const exp_route_copy *ExvPresentation(const char *id,int legacy) {',
             '    size_t i; if(id) for(i=0;i<sizeof(exp_route_copies)/sizeof(exp_route_copies[0]);++i)',
             '        if(exp_route_copies[i].id[0] && !strcmp(id,exp_route_copies[i].id)) return &exp_route_copies[i];',
             '    if(legacy>=0) for(i=0;i<sizeof(exp_route_copies)/sizeof(exp_route_copies[0]);++i)',
             '        if(exp_route_copies[i].legacy==legacy) return &exp_route_copies[i];',
             '    return NULL;','}','#endif','']
    destination=folder/'generated/presentation.h';data='\n'.join(text).encode()
    if check:
        if not destination.is_file() or destination.read_bytes()!=data:raise ValueError('presentation header differs')
    else:destination.parent.mkdir(parents=True,exist_ok=True);destination.write_bytes(data)
    print(json.dumps({'mode':'check' if check else 'generate','entries':len(rows)}))

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--check',action='store_true')
    try:generate(parser.parse_args().check)
    except (OSError,ValueError,KeyError) as error:print(str(error),file=sys.stderr);sys.exit(1)
