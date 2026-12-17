/* SPDX-License-Identifier: GPL-2.0-only */
#include "wire.h"
#include <string.h>

static void w32(uint8_t *p,uint32_t v){for(unsigned i=0;i<4;++i)p[i]=(uint8_t)(v>>(8*i));}
static void w64(uint8_t *p,uint64_t v){for(unsigned i=0;i<8;++i)p[i]=(uint8_t)(v>>(8*i));}
static uint32_t r32(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static uint64_t r64(const uint8_t *p){uint64_t v=0;for(unsigned i=0;i<8;++i)v|=(uint64_t)p[i]<<(8*i);return v;}
static size_t fields_size(uint64_t mask){size_t n=0;for(unsigned i=0;i<EXUI_THEME_FIELD_COUNT;++i)if(mask&(UINT64_C(1)<<i))n+=4;return n;}
static size_t bounded_length(const char *s,size_t maximum){size_t n=0;if(!s)return maximum+1u;while(n<=maximum&&s[n])++n;return n;}
static size_t write_values(uint8_t *p,uint64_t mask,const exui_theme_values *v) {
    size_t n=0;for(unsigned i=0;i<EXUI_THEME_FIELD_COUNT;++i)if(mask&(UINT64_C(1)<<i)){w32(p+n,v->value[i]);n+=4;}return n;
}
static exui_result read_values(const uint8_t *p,size_t length,uint64_t mask,exui_theme_values *v,size_t *used) {
    size_t n=0;if(mask&~EXUI_THEME_ALL)return EXUI_INVALID;
    if(fields_size(mask)>length)return EXUI_INVALID;
    memset(v,0,sizeof(*v));
    for(unsigned i=0;i<EXUI_THEME_FIELD_COUNT;++i)if(mask&(UINT64_C(1)<<i)) {
        uint32_t value=r32(p+n);exui_result valid=exui_theme_validate(i,value);if(valid!=EXUI_OK)return valid;
        v->value[i]=value;n+=4;
    }
    *used=n;return EXUI_OK;
}
exui_result exui_wire_request(uint32_t command,exui_version after,const exui_theme_request *q,uint8_t *out,size_t capacity,size_t *written) {
    size_t need=12;if(written)*written=0;
    if(!out||!written||command<EXUI_WIRE_PROBE||command>EXUI_WIRE_MUTATE)return EXUI_INVALID;
    if(command==EXUI_WIRE_EVENTS){if(!after.epoch||!after.revision)return EXUI_INVALID;need+=16;
        if(q){if(!q->origin||!q->transaction)return EXUI_INVALID;need+=16;}}
    if(command==EXUI_WIRE_MUTATE){
        if(!q||!q->expected.epoch||!q->expected.revision||!q->origin||!q->request_id||!q->transaction||
           q->operation<EXUI_THEME_PREVIEW||q->operation>EXUI_THEME_RESTORE||(q->changed&~EXUI_THEME_ALL)||
           (q->operation!=EXUI_THEME_PREVIEW&&q->changed))return EXUI_INVALID;
        need+=52+fields_size(q->changed);
        for(unsigned i=0;i<EXUI_THEME_FIELD_COUNT;++i)if((q->changed&(UINT64_C(1)<<i))&&exui_theme_validate(i,q->values.value[i])!=EXUI_OK)return EXUI_INVALID;
    }
    if(need>capacity||need>EXUI_WIRE_LIMIT)return EXUI_CAPACITY;
    w32(out,EXUI_MEAPI_INTERFACE);w32(out+4,command);w32(out+8,EXUI_ABI);
    if(command==EXUI_WIRE_EVENTS){w64(out+12,after.epoch);w64(out+20,after.revision);
        if(q){w64(out+28,q->origin);w64(out+36,q->transaction);}}
    if(command==EXUI_WIRE_MUTATE){
        w32(out+12,q->operation);w64(out+16,q->expected.epoch);w64(out+24,q->expected.revision);
        w64(out+32,q->origin);w64(out+40,q->request_id);w64(out+48,q->transaction);w64(out+56,q->changed);
        write_values(out+64,q->changed,&q->values);
    }
    *written=need;return EXUI_OK;
}
exui_result exui_wire_feature_request(const char *id,const exui_change *change,uint8_t *out,size_t capacity,size_t *written) {
    if(written)*written=0;
    size_t n=bounded_length(id,EXUI_MAX_ID),text=change?bounded_length(change->value.text,EXUI_MAX_TEXT):0;
    if(!out||!written||!n||n>EXUI_MAX_ID||text>EXUI_MAX_TEXT)return EXUI_INVALID;
    if(change&&(!change->expected.epoch||!change->expected.revision||!change->origin||!change->request_id||
       (unsigned)change->value.type>EXUI_ACTION||(change->value.type!=EXUI_TEXT&&text)))return EXUI_INVALID;
    size_t need=16+n+(change?48+text:0);if(need>capacity||need>EXUI_WIRE_LIMIT)return EXUI_CAPACITY;
    w32(out,EXUI_MEAPI_INTERFACE);w32(out+4,change?EXUI_WIRE_FEATURE_CHANGE:EXUI_WIRE_FEATURE_READ);w32(out+8,EXUI_ABI);w32(out+12,(uint32_t)n);
    memcpy(out+16,id,n);
    if(change) {
        uint8_t *p=out+16+n;w64(p,change->expected.epoch);w64(p+8,change->expected.revision);w64(p+16,change->origin);w64(p+24,change->request_id);
        w32(p+32,change->value.type);w64(p+36,(uint64_t)change->value.number);w32(p+44,(uint32_t)text);memcpy(p+48,change->value.text,text);
    }
    *written=need;return EXUI_OK;
}
static size_t event_size(const exui_theme_event *e){return 60+fields_size(e->changed);}
static size_t write_event(uint8_t *p,const exui_theme_event *e){
    w64(p,e->version.epoch);w64(p+8,e->version.revision);w64(p+16,e->origin);w64(p+24,e->request_id);
    w64(p+32,e->transaction);w64(p+40,e->changed);w64(p+48,e->saved_revision);w32(p+56,e->operation);
    return 60+write_values(p+60,e->changed,&e->values);
}
static exui_result read_event(const uint8_t *p,size_t n,exui_theme_event *e,size_t *used) {
    size_t values=0;if(n<60)return EXUI_INVALID;memset(e,0,sizeof(*e));
    e->version=(exui_version){r64(p),r64(p+8)};e->origin=r64(p+16);e->request_id=r64(p+24);
    e->transaction=r64(p+32);e->changed=r64(p+40);e->saved_revision=r64(p+48);e->operation=(exui_theme_operation)r32(p+56);
    if(!e->version.epoch||!e->version.revision||!e->origin||!e->request_id||!e->transaction||
       !e->saved_revision||e->saved_revision>e->version.revision||e->operation<EXUI_THEME_PREVIEW||e->operation>EXUI_THEME_RESTORE)return EXUI_INVALID;
    exui_result result=read_values(p+60,n-60,e->changed,&e->values,&values);if(result!=EXUI_OK)return result;
    *used=60+values;return EXUI_OK;
}
exui_result exui_wire_handle(const exui_wire_context *ctx,const uint8_t *in,size_t length,uint8_t *out,size_t capacity,size_t *written) {
    exui_result result=EXUI_OK;uint32_t command;size_t used=16;
    if(written)*written=0;
    if(!ctx||!ctx->theme||ctx->theme->abi!=EXUI_ABI||!in||length<12||length>EXUI_WIRE_LIMIT||
       !out||!written||capacity<16||r32(in)!=EXUI_MEAPI_INTERFACE)return EXUI_INVALID;
    command=r32(in+4);
    if(r32(in+8)!=EXUI_ABI||command<EXUI_WIRE_PROBE||command>EXUI_WIRE_FEATURE_CHANGE)result=EXUI_UNSUPPORTED;
    else if(!ctx->authenticated)result=EXUI_PERMISSION;
    else if((command==EXUI_WIRE_PROBE||command==EXUI_WIRE_SNAPSHOT)&&length!=12)result=EXUI_INVALID;
    else if(command==EXUI_WIRE_EVENTS&&length!=28&&length!=44)result=EXUI_INVALID;
    else if(command==EXUI_WIRE_MUTATE&&length<64)result=EXUI_INVALID;
    else if(command>=EXUI_WIRE_FEATURE_READ&&length<16)result=EXUI_INVALID;
    if(result==EXUI_OK&&command==EXUI_WIRE_PROBE) {
        if(capacity<40)return EXUI_CAPACITY;
        w32(out+16,EXUI_THEME_SCHEMA);w32(out+20,EXUI_THEME_FIELD_COUNT);w32(out+24,EXUI_ABI);w32(out+28,ctx->capabilities);
        w64(out+32,ctx->theme->live.supported_fields);used=40;
    } else if(result==EXUI_OK&&command==EXUI_WIRE_SNAPSHOT) {
        const exui_theme_snapshot *s=&ctx->theme->live;
        if(capacity<64+4*EXUI_THEME_FIELD_COUNT)return EXUI_CAPACITY;
        w64(out+16,s->version.epoch);w64(out+24,s->version.revision);w64(out+32,s->saved_revision);w64(out+40,s->supported_fields);
        w64(out+48,s->editing_origin);w64(out+56,s->transaction);used=64+write_values(out+64,EXUI_THEME_ALL,&s->values);
    } else if(result==EXUI_OK&&command==EXUI_WIRE_EVENTS) {
        exui_theme_event events[2];size_t count=0;
        if(length==44) {
            if(!ctx->can_write)result=EXUI_PERMISSION;
            else if(!r64(in+28)||!r64(in+36))result=EXUI_INVALID;
        }
        if(result==EXUI_OK)result=exui_theme_events(ctx->theme,(exui_version){r64(in+12),r64(in+20)},events,2,&count);
        if(result==EXUI_OK) {
            size_t need=20;for(size_t i=0;i<count;++i)need+=event_size(&events[i]);
            if(need>capacity||need>EXUI_WIRE_LIMIT)return EXUI_CAPACITY;
            /* A rejected cursor or undersized reply must not renew a lease. */
            if(length==44)result=exui_theme_touch(ctx->theme,r64(in+28),r64(in+36));
            if(result==EXUI_OK) {
                w32(out+16,(uint32_t)count);used=20;
                for(size_t i=0;i<count;++i)used+=write_event(out+used,&events[i]);
            }
        }
    } else if(result==EXUI_OK&&command==EXUI_WIRE_MUTATE) {
        exui_theme_request q;exui_theme_event event;size_t values=0;
        memset(&q,0,sizeof(q));
        q.operation=(exui_theme_operation)r32(in+12);q.expected=(exui_version){r64(in+16),r64(in+24)};
        q.origin=r64(in+32);q.request_id=r64(in+40);q.transaction=r64(in+48);q.changed=r64(in+56);
        result=read_values(in+64,length-64,q.changed,&q.values,&values);
        if(result==EXUI_OK&&values+64!=length)result=EXUI_INVALID;
        if(result==EXUI_OK&&!ctx->can_write)result=EXUI_PERMISSION;
        /* Ensure enough response storage before committing any owner change. */
        if(result==EXUI_OK&&capacity<20+60+4*EXUI_THEME_FIELD_COUNT)return EXUI_CAPACITY;
        if(result==EXUI_OK)result=exui_theme_apply(ctx->theme,&q,&event);
        if(result==EXUI_OK){w32(out+16,1);used=20+write_event(out+20,&event);}
    } else if(result==EXUI_OK&&command>=EXUI_WIRE_FEATURE_READ) {
        uint32_t size=r32(in+12);char id[EXUI_MAX_ID+1u];size_t offset=16u+size;
        if(!size||size>EXUI_MAX_ID||offset>length)result=EXUI_INVALID;
        else {
            memcpy(id,in+16,size);id[size]=0;
            if(strlen(id)!=size)result=EXUI_INVALID;
            else if(!ctx->registry)result=EXUI_UNAVAILABLE;
            else if(command==EXUI_WIRE_FEATURE_READ) {
                exui_value value;exui_version version;
                if(offset!=length)result=EXUI_INVALID;
                else result=exui_read(ctx->registry,id,&ctx->access,&value,&version);
                if(result==EXUI_OK) {
                    size_t text=value.type==EXUI_TEXT?bounded_length(value.text,EXUI_MAX_TEXT):0;
                    if(text>EXUI_MAX_TEXT)return EXUI_INVALID;
                    if(capacity<48+text)return EXUI_CAPACITY;
                    w64(out+16,version.epoch);w64(out+24,version.revision);w32(out+32,value.type);w64(out+36,(uint64_t)value.number);
                    w32(out+44,(uint32_t)text);memcpy(out+48,value.text,text);used=48+text;
                }
            }else {
                exui_change change;exui_version version;memset(&change,0,sizeof(change));
                if(length-offset<48)result=EXUI_INVALID;
                else {
                    const uint8_t *p=in+offset;size_t text=r32(p+44);
                    change.expected=(exui_version){r64(p),r64(p+8)};change.origin=r64(p+16);change.request_id=r64(p+24);
                    change.value.type=(exui_type)r32(p+32);change.value.number=(int64_t)r64(p+36);
                    if(text>EXUI_MAX_TEXT||offset+48+text!=length||(unsigned)change.value.type>EXUI_ACTION||
                       (change.value.type!=EXUI_TEXT&&text))result=EXUI_INVALID;
                    else if(!ctx->can_write)result=EXUI_PERMISSION;
                    else {
                        memcpy(change.value.text,p+48,text);change.value.text[text]=0;
                        if(strlen(change.value.text)!=text)result=EXUI_INVALID;
                        else if(capacity<32)return EXUI_CAPACITY;
                        else result=exui_change_value(ctx->registry,id,&ctx->access,&change,&version);
                        if(result==EXUI_OK){w64(out+16,version.epoch);w64(out+24,version.revision);used=32;}
                    }
                }
            }
        }
    }
    w32(out,EXUI_WIRE_MAGIC);w32(out+4,EXUI_ABI);w32(out+8,command);w32(out+12,result);
    if(result!=EXUI_OK)used=16;
    *written=used;return EXUI_OK; /* Well-formed reply can contain an owner error. */
}
exui_result exui_wire_decode(uint32_t expected,const uint8_t *in,size_t length,exui_wire_reply *reply) {
    exui_wire_reply result;size_t used=16,values=0;
    if(!reply||!in||length<16||length>EXUI_WIRE_LIMIT||r32(in)!=EXUI_WIRE_MAGIC||r32(in+4)!=EXUI_ABI||
       r32(in+8)!=expected||expected<EXUI_WIRE_PROBE||expected>EXUI_WIRE_FEATURE_CHANGE||r32(in+12)>EXUI_UNSUPPORTED)return EXUI_INVALID;
    memset(&result,0,sizeof(result));result.command=expected;result.result=(exui_result)r32(in+12);
    if(result.result!=EXUI_OK){if(length!=16)return EXUI_INVALID;*reply=result;return EXUI_OK;}
    if(expected==EXUI_WIRE_PROBE) {
        if(length!=40)return EXUI_INVALID;
        result.capabilities=(exui_wire_capabilities){r32(in+16),r32(in+20),r32(in+24),r32(in+28),r64(in+32)};
        if(result.capabilities.schema!=EXUI_THEME_SCHEMA||result.capabilities.field_count!=EXUI_THEME_FIELD_COUNT||
           result.capabilities.registry_abi!=EXUI_ABI||!result.capabilities.supported_fields||
           (result.capabilities.supported_fields&~EXUI_THEME_ALL))return EXUI_UNSUPPORTED;
        used=40;
    } else if(expected==EXUI_WIRE_SNAPSHOT) {
        if(length<64)return EXUI_INVALID;
        exui_theme_snapshot *s=&result.snapshot;
        s->version=(exui_version){r64(in+16),r64(in+24)};s->saved_revision=r64(in+32);s->supported_fields=r64(in+40);
        s->editing_origin=r64(in+48);s->transaction=r64(in+56);
        if(!s->version.epoch||!s->version.revision||!s->saved_revision||s->saved_revision>s->version.revision||
           !s->supported_fields||(s->supported_fields&~EXUI_THEME_ALL)||((s->editing_origin==0)!=(s->transaction==0)))return EXUI_INVALID;
        exui_result parsed=read_values(in+64,length-64,EXUI_THEME_ALL,&s->values,&values);if(parsed!=EXUI_OK)return parsed;
        used=64+values;
    } else if(expected==EXUI_WIRE_EVENTS||expected==EXUI_WIRE_MUTATE) {
        if(length<20)return EXUI_INVALID;result.event_count=r32(in+16);used=20;
        if(result.event_count>2||(expected==EXUI_WIRE_MUTATE&&result.event_count!=1))return EXUI_INVALID;
        for(unsigned i=0;i<result.event_count;++i){exui_result parsed=read_event(in+used,length-used,&result.events[i],&values);if(parsed!=EXUI_OK)return parsed;used+=values;}
    }else {
        if(length<32)return EXUI_INVALID;
        result.feature_version=(exui_version){r64(in+16),r64(in+24)};
        if(!result.feature_version.epoch||!result.feature_version.revision)return EXUI_INVALID;
        used=32;
        if(expected==EXUI_WIRE_FEATURE_READ) {
            if(length<48)return EXUI_INVALID;
            result.feature_value.type=(exui_type)r32(in+32);result.feature_value.number=(int64_t)r64(in+36);size_t text=r32(in+44);
            if((unsigned)result.feature_value.type>EXUI_ACTION||text>EXUI_MAX_TEXT||length!=48+text||
               (result.feature_value.type!=EXUI_TEXT&&text))return EXUI_INVALID;
            memcpy(result.feature_value.text,in+48,text);result.feature_value.text[text]=0;
            if(strlen(result.feature_value.text)!=text)return EXUI_INVALID;
            used=48+text;
        }
    }
    if(used!=length)return EXUI_INVALID;*reply=result;return EXUI_OK;
}
