/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/remote/meapi_link.h"
#include <assert.h>
#include <stdio.h>
static uint8_t pixels[MS_SIZE], rx[MEAPI_MUX_FRAME], tx[MEAPI_MUX_FRAME];
static struct meapi_link link;
static const struct exo_passive_io io={0};
static unsigned captures;
static int capture(void){
    ++captures;
    return ms_offer(&link.screen,pixels,MS_SIZE,link.generation);
}
static int delta_mode;
static uint32_t delta(uint32_t base,int mode){assert(base==42);delta_mode=mode;return capture()?43:0;}
static void dispatch(uint32_t seq,uint32_t op,uint32_t offset,size_t n){
    uint8_t p[8];exo_cmd_put(p,op);exo_cmd_put(p+4,offset);
    assert(meapi_mux_encode(rx,sizeof rx,7,0,seq,p,n)==MEAPI_MUX_HEADER+n);
    assert(meapi_mux_ingest(&link.mux,rx,MEAPI_MUX_HEADER+n)==MUX_OK);
    link.out=ML_IDLE;
    meapi_link_dispatch(&link,&io,NULL);
    assert(link.out==ML_READY&&exo_cmd_get(tx)==MEAPI_REPLY);
    assert(exo_cmd_get(tx+12)==seq);
    assert(exo_cmd_get(tx+20)==meapi_mux_crc(tx,24+exo_cmd_get(tx+16)));
    assert(meapi_link_padding(tx,24+exo_cmd_get(tx+16)));
}
int main(void){
    for(size_t i=0;i<sizeof pixels;i++)pixels[i]=(uint8_t)(i*19u);
    assert(meapi_link_start(&link,rx,tx));link.generation=7;assert(meapi_mux_init(&link.mux,7));
    dispatch(1,MS_INFO,0,4);assert(exo_cmd_get(tx+24)==ML_DENIED);
    assert(!ms_offer(&link.screen,pixels,MS_SIZE-1,7));
    assert(ms_offer(&link.screen,pixels,MS_SIZE,7));
    dispatch(2,MS_INFO,0,4);assert(exo_cmd_get(tx+24)==0&&exo_cmd_get(tx+28)==MS_SIZE);
    dispatch(3,MS_READ,4,8);assert(exo_cmd_get(tx+24)==ML_BAD_REQUEST);
    unsigned seq=4,offset=0;
    while(offset<MS_SIZE){
        dispatch(seq++,MS_READ,offset,8);
        size_t n=MS_SIZE-offset;if(n>MS_CHUNK)n=MS_CHUNK;
        assert(exo_cmd_get(tx+16)==12+n&&exo_cmd_get(tx+24)==0);
        assert(exo_cmd_get(tx+28)==offset&&exo_cmd_get(tx+32)==MS_SIZE);
        assert(!memcmp(tx+36,pixels+offset,n));
        offset+=n;
    }
    assert(!link.screen.pixels);dispatch(seq++,MS_INFO,0,4);
    assert(exo_cmd_get(tx+24)==ML_DENIED);
    assert(ms_offer(&link.screen,pixels,MS_SIZE,8));
    dispatch(seq,MS_READ,0,8);assert(exo_cmd_get(tx+24)==ML_DENIED);
    ms_clear(&link.screen);
    dispatch(++seq,MS_CAPTURE,0,4);assert(exo_cmd_get(tx+24)==ML_DENIED);
    link.capture=capture;
    dispatch(++seq,MS_CAPTURE,0,8);assert(exo_cmd_get(tx+24)==ML_BAD_REQUEST&&!captures);
    dispatch(++seq,MS_CAPTURE,0,4);assert(exo_cmd_get(tx+24)==ML_OK&&captures==1);
    dispatch(++seq,MS_CAPTURE,0,4);assert(exo_cmd_get(tx+24)==ML_FULL&&captures==1);
    ms_clear(&link.screen);
    dispatch(++seq,MS_CAPTURE,0,4);assert(exo_cmd_get(tx+24)==ML_OK&&captures==2);
    ms_clear(&link.screen);link.capture_delta=delta;
    dispatch(++seq,MS_CAPTURE_DELTA,42,4);assert(exo_cmd_get(tx+24)==ML_BAD_REQUEST);
    dispatch(++seq,MS_CAPTURE_DELTA,42,8);assert(exo_cmd_get(tx+24)==ML_OK&&exo_cmd_get(tx+32)==43);
    dispatch(++seq,MS_CAPTURE_DELTA,42,8);assert(exo_cmd_get(tx+24)==ML_FULL);
    assert(delta_mode==0);ms_clear(&link.screen);
    dispatch(++seq,MS_CAPTURE_DELTA2,42,8);assert(exo_cmd_get(tx+24)==ML_OK&&delta_mode==1);
    printf("MEAPI screenshot: %u bytes, %u chunks, consent/generation/bounds PASS\n",offset,(offset+MS_CHUNK-1)/MS_CHUNK);
}
