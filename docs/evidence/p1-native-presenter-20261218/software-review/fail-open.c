#include "native-virgl-presenter.h"
#include "native-output-device.h"
#include <assert.h>
#include <stdio.h>
int p1_native_output_device_open(P1NativeOutputDevice *out, unsigned w, unsigned h) { (void)out;(void)w;(void)h; return 0; }
void p1_native_output_device_close(P1NativeOutputDevice *out) { (void)out; fputs("CLEANUP_REACHED\n",stderr); }
int main(void) { P1NativePresenter p={0}; int result=p1_native_presenter_open(&p,"720x1280:90",stderr); assert(result==0); assert(p.state==0); puts("FAIL_OPEN_RETURNED"); return 0; }
