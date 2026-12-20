/* SPDX-License-Identifier: MIT */
/* No platform implementation or live EGL/DRM imports in this test. */
#include "layer_query.h"
#include <xf86drmMode.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks;
#define TEST(x) do { if (!(x)) { fprintf(stderr, "test failure line %d\n", __LINE__); \
                                 exit(1); } ++checks; } while (0)
static unsigned char ids[6];
static EGLDeviceEXT devices[] = {&ids[0]}, *devList = devices;
static EGLOutputLayerEXT layers[] = {&ids[1], &ids[2]};
static int devCount = 1, isOutputInitDone = 1;
static struct TestPlatform { int curDevIndx, curConnIndx; } platform;
static struct {
    EGLStreamKHR stream;
    EGLSurface surface;
    EGLDisplay display;
    struct TestPlatform *platform;
} demoState;
static struct TestWindow { int index, enflag; EGLStreamKHR stream; } windows[2];
static struct NvGlOutputDevice {
    int index, layerUsed, layerDefault, layerIndex, layerCount, enflag;
    EGLDisplay eglDpy;
    EGLDeviceEXT device;
    EGLOutputLayerEXT *layerList;
    struct TestWindow *windowList;
} outputs[1], *nvGlOutDevLst = outputs;

static uint32_t connector = 21, controller = 34, plane = 55;
static drmModeRes res;
static drmModePlaneRes planes;
static struct TestConnector { int crtcMapping, valid; } connectors[1];
static struct TestCrtc { int layer, mapped, used; } crtcs[1];
static struct TestPlane { int used, planeType, layer; } info[1];
static struct NvGlDemoDRMDevice {
    int fd, isPlane, curConnIndx, currPlaneIndx, currCrtcIndx;
    drmModePlaneRes *planes;
    drmModeRes *res;
    struct TestConnector *connInfo;
    struct TestCrtc *crtcInfo;
    struct TestPlane *planeInfo;
} drm, *nvGlDrmDev = &drm;
static const char *names[] = {
    "CRTC_ID","ACTIVE","CRTC_ID","FB_ID","type",
    "SRC_X","SRC_Y","SRC_W","SRC_H","CRTC_X","CRTC_Y","CRTC_W","CRTC_H","rotation"
};
static uint32_t ids_prop[P1_NPROPS];
static uint64_t values[P1_NPROPS];
static drmModePropertyRes attributes[P1_NPROPS];
static struct drm_mode_property_enum enums[3];
static drmModeObjectProperties records[3];
static drmModeCrtc current;
static int query_count, crtc_reads, crtc_frees, props_reads, props_frees, get_count, free_count;
static int missing_property, missing_object, drift, fail_width, fail_query, wrong_handle;
static int hits, attribute, plane_path, no_mode, area;
static EGLint state;
static const char *extensions;

static EGLBoolean fake_stream(EGLDisplay d, EGLStreamKHR stream, EGLenum key, EGLint *v)
{
    TEST(d==demoState.display && stream==demoState.stream && key==EGL_STREAM_STATE_KHR);
    *v=state;
    return state ? EGL_TRUE : EGL_FALSE;
}

static EGLBoolean fake_surface(EGLDisplay d, EGLSurface s, EGLint a, EGLint *v)
{
    TEST(d == demoState.display && s == demoState.surface && (a==EGL_WIDTH || a==EGL_HEIGHT));
    *v = a == EGL_WIDTH ? 720 : 1280;
    return fail_width ? EGL_FALSE : EGL_TRUE;
}

static const char *fake_string(EGLDisplay d, EGLint key)
{
    TEST(d==demoState.display && key==EGL_EXTENSIONS);
    return extensions;
}

static EGLBoolean fake_layers(EGLDisplay d, const EGLAttrib *filter, EGLOutputLayerEXT *r,
                              EGLint n, EGLint *total)
{
    TEST(d==demoState.display);
    if (!filter) {
        TEST(n==0 && !r);
        *total=area;
        return EGL_TRUE;
    }
    TEST(n==2 && filter[0]==(plane_path?EGL_DRM_PLANE_EXT:EGL_DRM_CRTC_EXT));
    TEST(filter[1]==(plane_path?plane:controller) && filter[2]==EGL_NONE);
    *total=hits;
    r[0]=layers[wrong_handle ? 1-plane_path : plane_path];
    return EGL_TRUE;
}

static EGLBoolean fake_attribute(EGLDisplay d, EGLOutputLayerEXT layer, EGLint a, EGLAttrib *v)
{
    TEST(d==demoState.display && layer==layers[plane_path]);
    TEST(a==(plane_path?EGL_DRM_PLANE_EXT:EGL_DRM_CRTC_EXT));
    ++query_count;
    *v=attribute;
    return fail_query ? EGL_FALSE : EGL_TRUE;
}

static drmModeCrtcPtr fake_crtc(int fd, uint32_t object)
{
    TEST(fd==drm.fd && object==controller);
    if (no_mode) return NULL;
    ++crtc_reads;
    return &current;
}

static void free_crtc(drmModeCrtcPtr item)
{
    TEST(item==&current);
    ++crtc_frees;
}

static drmModeObjectPropertiesPtr fake_props(int fd, uint32_t object, uint32_t kind)
{
    TEST(fd==drm.fd);
    int slot = object==connector ? 0 : (object==controller ? 1 : 2);
    TEST((slot==0 && kind==DRM_MODE_OBJECT_CONNECTOR) ||
         (slot==1 && kind==DRM_MODE_OBJECT_CRTC) ||
         (slot==2 && object==plane && kind==DRM_MODE_OBJECT_PLANE));
    if (missing_object==slot) return NULL;
    if (drift && props_reads==5) ++values[P1_FB];
    ++props_reads;
    return &records[slot];
}

static void free_props(drmModeObjectPropertiesPtr item)
{
    TEST(item>=records && item<records+3);
    ++props_frees;
}

static drmModePropertyPtr fake_get(int fd, uint32_t key)
{
    TEST(fd==drm.fd && key>=1 && key<=P1_NPROPS);
    if (key==(uint32_t)missing_property) return NULL;
    ++get_count;
    return &attributes[key-1];
}

static void free_prop(drmModePropertyPtr item)
{
    TEST(item>=attributes && item<attributes+P1_NPROPS);
    ++free_count;
}

#define eglQueryString fake_string
#define eglQuerySurface fake_surface
static PFNEGLGETOUTPUTLAYERSEXTPROC peglGetOutputLayersEXT = fake_layers;
static PFNEGLQUERYOUTPUTLAYERATTRIBEXTPROC peglQueryOutputLayerAttribEXT = fake_attribute;
static drmModeCrtcPtr (*pdrmModeGetCrtc)(int,uint32_t) = fake_crtc;
static void (*pdrmModeFreeCrtc)(drmModeCrtcPtr) = free_crtc;
static drmModeObjectPropertiesPtr (*pdrmModeObjectGetProperties)(int,uint32_t,uint32_t) = fake_props;
static void (*pdrmModeFreeObjectProperties)(drmModeObjectPropertiesPtr) = free_props;
static drmModePropertyPtr (*pdrmModeGetProperty)(int,uint32_t) = fake_get;
static void (*pdrmModeFreeProperty)(drmModePropertyPtr) = free_prop;
#include "layer_query.inc"

static void init(int direct)
{
    plane_path=direct; hits=1; area=2;
    state=EGL_STREAM_STATE_OLD_FRAME_AVAILABLE_KHR;
    extensions="EGL_KHR_stream EGL_EXT_output_drm EGL_EXT_output_base";
    query_count=crtc_reads=crtc_frees=props_reads=props_frees=get_count=free_count=0;
    missing_property=drift=fail_width=fail_query=wrong_handle=no_mode=0;
    missing_object=-1;
    demoState.display=&ids[3]; demoState.stream=&ids[4]; demoState.surface=&ids[5];
    demoState.platform=&platform;
    memset(windows,0,sizeof windows);
    windows[direct].index=direct;
    windows[direct].enflag=1;
    windows[direct].stream=demoState.stream;
    outputs[0]=(struct NvGlOutputDevice){.layerUsed=1,.layerDefault=direct,.layerIndex=direct,
       .layerCount=2,.enflag=1,.eglDpy=demoState.display,.device=devList[0],
       .layerList=layers,.windowList=windows};
    res=(drmModeRes){.connectors=&connector,.count_connectors=1,.crtcs=&controller,.count_crtcs=1};
    planes=(drmModePlaneRes){.planes=&plane,.count_planes=1};
    memset(&drm,0,sizeof drm);
    drm.fd=9; drm.isPlane=1; drm.res=&res; drm.planes=&planes;
    drm.connInfo=connectors; drm.crtcInfo=crtcs; drm.planeInfo=info;
    drm.connInfo[0].crtcMapping=0;
    drm.connInfo[0].valid=1;
    drm.crtcInfo[0].mapped=1;
    drm.crtcInfo[0].used=!direct;
    drm.planeInfo[0].planeType=direct?DRM_PLANE_TYPE_OVERLAY:DRM_PLANE_TYPE_PRIMARY;
    drm.planeInfo[0].used=direct; drm.planeInfo[0].layer=1;
    attribute=(int)(direct?plane:controller);
    current=(drmModeCrtc){.crtc_id=controller,.mode_valid=1,.mode={.hdisplay=1280,.vdisplay=720}};
    memset(attributes,0,sizeof attributes);
    memset(values,0,sizeof values);
    for (unsigned i=0; i<P1_NPROPS; ++i) {
        ids_prop[i]=attributes[i].prop_id=i+1;
        strcpy(attributes[i].name,names[i]);
    }
    values[P1_CONNECTOR_CRTC]=values[P1_PLANE_CRTC]=controller;
    values[P1_ACTIVE]=1; values[P1_FB]=89; values[P1_TYPE]=(unsigned)drm.planeInfo[0].planeType;
    values[P1_SRC_W]=720u<<16; values[P1_SRC_H]=1280u<<16;
    values[P1_CRTC_W]=1280; values[P1_CRTC_H]=720; values[P1_CRTC_X]=UINT64_MAX;
    enums[0]=(struct drm_mode_property_enum){.value=0,.name="rotate-0"};
    enums[1]=(struct drm_mode_property_enum){.value=7,.name="rotate-90"};
    enums[2]=(struct drm_mode_property_enum){.value=9,.name="reflect-x"};
    attributes[P1_ROTATION].flags=DRM_MODE_PROP_BITMASK;
    attributes[P1_ROTATION].count_enums=3;
    attributes[P1_ROTATION].enums=enums;
    values[P1_ROTATION]=(1u<<7)|(1u<<9);
    for (unsigned i=0; i<3; ++i) {
        records[i].count_props=i==2?P1_NPROPS-2:1;
        records[i].props=ids_prop+i;
        records[i].prop_values=values+i;
    }
}

static struct P1Layer read_result(int expected)
{
    struct P1Layer r;
    memset(&r,0xff,sizeof r);
    TEST(p1_layer_query(demoState.display,demoState.stream,demoState.surface,fake_stream,&r)==expected);
    TEST(crtc_reads==crtc_frees && props_reads==props_frees && get_count==free_count);
    if (!expected) TEST(!r.scope && !r.present && !r.candidate_plane && !r.routed);
    return r;
}

int main(void)
{
    struct P1Layer r;
    for (int direct=0; direct<=1; ++direct) {
        init(direct);
        r=read_result(1);
        TEST(r.scope==(direct?P1_PLANE_LAYER:P1_CRTC_LAYER) && query_count==2);
        TEST(r.routed==P1_ROUTED && r.mode_width==1280 && r.surface_height==1280);
        TEST(r.present==P1_PRESENT(P1_NPROPS)-1u && r.value[P1_CRTC_X]==UINT64_MAX);
        TEST(r.transform==18 && r.candidate_plane==plane && r.crtc==controller);
        init(direct); attribute=0; TEST(read_result(1).scope==P1_UNKNOWN);
        init(direct); state=0; TEST(!read_result(1).scope && !query_count);
        init(direct); state=EGL_STREAM_STATE_DISCONNECTED_KHR; read_result(0);
        init(direct); state=EGL_STREAM_STATE_CONNECTING_KHR; read_result(0);
        init(direct); state=EGL_STREAM_STATE_NEW_FRAME_AVAILABLE_KHR;
        TEST(read_result(1).stream_state==EGL_STREAM_STATE_NEW_FRAME_AVAILABLE_KHR);
        init(direct); fail_query=1; TEST(read_result(1).scope==P1_UNKNOWN);
        init(direct); hits=2; TEST(read_result(1).scope==P1_UNKNOWN && query_count==0);
        init(direct); extensions="EGL_EXT_output_drm_extra"; TEST(!read_result(1).scope && !query_count);
        init(direct); wrong_handle=1; read_result(0);
        init(direct); attribute=76; read_result(0);
        init(direct); windows[direct].stream=NULL; read_result(0);
        init(direct); outputs[0].layerIndex=-1; read_result(0);
        init(direct); outputs[0].layerDefault=1-direct; read_result(0);
        init(direct); area=1; read_result(0);
        init(direct); outputs[0].layerUsed=2; read_result(0);
        init(direct); drm.currPlaneIndx=1; read_result(0);
        init(direct); drm.connInfo[0].crtcMapping=-1; read_result(0);
        init(direct); drift=1; read_result(0);
        init(direct); fail_width=1; no_mode=1; r=read_result(1);
        TEST(!r.mode_width && !r.surface_width && r.routed==P1_ROUTED);
        init(direct); missing_object=1; TEST(read_result(1).routed==P1_UNMEASURED);
        init(direct); missing_property=P1_CRTC_W+1; r=read_result(1);
        TEST(!r.transform && r.present==3 && !r.routed);
        init(direct); values[P1_FB]=0; TEST(read_result(1).routed==P1_INACTIVE);
        init(direct); values[P1_ACTIVE]=0; TEST(read_result(1).routed==P1_INACTIVE);
        init(direct); values[P1_PLANE_CRTC]=99; read_result(0);
        init(direct); values[P1_CONNECTOR_CRTC]=99; read_result(0);
        init(direct); values[P1_SRC_W]=0; read_result(0);
        init(direct); values[P1_ROTATION]=129; read_result(0);
        init(direct); values[P1_ROTATION]=2; TEST(!read_result(1).transform);
        init(direct); records[2].count_props--; r=read_result(1);
        TEST(!r.transform && !(r.present & P1_PRESENT(P1_ROTATION)));
        init(direct); strcpy(attributes[P1_CRTC_Y].name,"CRTC_X"); read_result(0);
        init(direct); values[P1_CRTC_Y]=UINT64_C(1)<<42; read_result(0);
    }
    printf("layer query synthetic PASS guards=%d\n",checks);
    return 0;
}
