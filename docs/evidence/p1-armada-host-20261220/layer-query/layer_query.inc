/* SPDX-License-Identifier: MIT */
/* Shared by the optional owner-side adapter and a standalone synthetic harness. */
#include "layer_query.h"
#include <string.h>

static int p1_bitmask(drmModePropertyPtr prop, uint64_t raw, uint32_t *out)
{
    static const char *const names[] = {
        "rotate-0", "rotate-90", "rotate-180", "rotate-270", "reflect-x", "reflect-y"
    };
    if (!drm_property_type_is(prop, DRM_MODE_PROP_BITMASK) ||
        prop->count_enums <= 0 || !prop->enums) return 1; /* Raw only */
    if (prop->count_enums > 64) return 0;
    uint64_t described = 0;
    uint32_t seen = 0, selected = 0;
    for (int n = 0; n < prop->count_enums; ++n) {
        const struct drm_mode_property_enum *e = &prop->enums[n];
        if (e->value >= 64 || !memchr(e->name, 0, sizeof e->name)) return 0;
        uint64_t mask = UINT64_C(1) << e->value;
        if (mask & described) return 0;
        described |= mask;
        unsigned i;
        for (i = 0; i < 6 && strcmp(names[i],e->name); ++i) {}
        if (i == 6) {
            if (mask & raw) return 1; /* Unknown transformation */
            continue;
        }
        if (seen & P1_PRESENT(i)) return 0;
        seen |= P1_PRESENT(i);
        if (raw & mask) selected |= P1_PRESENT(i);
    }
    if (raw & ~described) return 1;
    unsigned rotations = selected & 15u;
    if (!rotations || (rotations & (rotations - 1u))) return 0;
    *out = selected;
    return 1;
}

static int p1_props(int fd, uint32_t object, uint32_t type, unsigned first, unsigned end,
                    struct P1Layer *s)
{
    static const char *const keys[P1_NPROPS] = {
        "CRTC_ID","ACTIVE","CRTC_ID","FB_ID","type",
        "SRC_X","SRC_Y","SRC_W","SRC_H","CRTC_X","CRTC_Y","CRTC_W","CRTC_H","rotation"
    };
    if (!pdrmModeObjectGetProperties || !pdrmModeFreeObjectProperties ||
        !pdrmModeGetProperty || !pdrmModeFreeProperty) return 1;
    drmModeObjectPropertiesPtr props = pdrmModeObjectGetProperties(fd,object,type);
    if (!props) return 1;
    int ok = props->count_props <= 256 &&
             (!props->count_props || (props->props && props->prop_values));
    for (uint32_t j = 0; ok && j < props->count_props; ++j) {
        drmModePropertyPtr prop = pdrmModeGetProperty(fd,props->props[j]);
        if (!prop) {
            /* An unreadable descriptor could hide a duplicate name.
             * Withhold all fields on this object. */
            for (unsigned k = first; k < end; ++k) {
                s->present &= ~P1_PRESENT(k);
                s->value[k] = 0;
            }
            if (type == DRM_MODE_OBJECT_PLANE) s->transform = 0;
            break;
        }
        ok = prop->prop_id && prop->prop_id == props->props[j] &&
             memchr(prop->name,0,sizeof prop->name) != NULL;
        for (unsigned k = first; ok && k < end; ++k) {
            if (strcmp(prop->name,keys[k])) continue;
            uint64_t value = props->prop_values[j];
            ok = !(s->present & P1_PRESENT(k));
            if (ok && k == P1_ROTATION) ok = p1_bitmask(prop,value,&s->transform);
            else if (ok && (k == P1_CRTC_X || k == P1_CRTC_Y))
                ok = value <= UINT32_MAX || value >= UINT64_MAX - INT32_MAX;
            else if (ok) ok = value <= UINT32_MAX;
            if (ok && k == P1_ACTIVE) ok = value <= 1;
            if (!ok) break;
            s->present |= P1_PRESENT(k);
            s->value[k] = value;
        }
        pdrmModeFreeProperty(prop);
    }
    pdrmModeFreeObjectProperties(props);
    return ok;
}

static int p1_has_output_drm(const char *text)
{
    static const char token[] = "EGL_EXT_output_drm";
    if (!text) return 0;
    const char *p = text;
    while ((p = strstr(p, token)) != NULL) {
        if ((p == text || p[-1] == ' ') && (p[sizeof token-1] == ' ' || !p[sizeof token-1]))
            return 1;
        p += sizeof token-1;
    }
    return 0;
}

static int p1_layer_read(EGLDisplay display, EGLStreamKHR stream, EGLSurface surface,
                         PFNEGLQUERYSTREAMKHRPROC query_stream,
                         struct P1Layer *s, EGLOutputLayerEXT *bound)
{
    memset(s,0,sizeof *s);
    if (!display || !stream || !surface || display != demoState.display ||
        stream != demoState.stream || surface != demoState.surface ||
        !isOutputInitDone || !demoState.platform || !devList || !nvGlOutDevLst ||
        !nvGlDrmDev || !peglGetOutputLayersEXT) return 0;
    const int d = demoState.platform->curDevIndx;
    if (d < 0 || d >= devCount) return 0;
    const struct NvGlOutputDevice *out = &nvGlOutDevLst[d];
    const struct NvGlDemoDRMDevice *drm = nvGlDrmDev;
    int layer = out->layerIndex;
    if (!out->enflag || out->index != d || !out->device || out->device != devList[d] ||
        out->eglDpy != display || out->layerUsed != 1 || layer < 0 ||
        out->layerDefault != layer || layer >= out->layerCount ||
        !out->layerList || !out->windowList || !drm->isPlane || drm->fd <= 0 ||
        !drm->res || !drm->planes || !drm->res->connectors || !drm->res->crtcs ||
        !drm->planes->planes || !drm->connInfo || !drm->crtcInfo || !drm->planeInfo)
        return 0;
    EGLint count = 0;
    if (!peglGetOutputLayersEXT(display,NULL,NULL,0,&count) || count < out->layerCount)
        return 0;
    *bound = out->layerList[layer];
    if (!*bound || !out->windowList[layer].enflag || out->windowList[layer].index != layer ||
        out->windowList[layer].stream != stream) return 0;

    int c = drm->curConnIndx, p = drm->currPlaneIndx;
    if (c < 0 || c != demoState.platform->curConnIndx || c >= drm->res->count_connectors ||
        !drm->connInfo[c].valid || p < 0 || (uint32_t)p >= drm->planes->count_planes) return 0;
    int r = drm->connInfo[c].crtcMapping;
    if (r < 0 || r >= drm->res->count_crtcs || !drm->crtcInfo[r].mapped ||
        (drm->currCrtcIndx != -1 && drm->currCrtcIndx != r)) return 0;
    s->connector = drm->res->connectors[c];
    s->crtc = drm->res->crtcs[r];
    s->candidate_plane = drm->planes->planes[p];
    if (!s->connector || !s->crtc || !s->candidate_plane || s->crtc == s->connector ||
        s->crtc == s->candidate_plane || s->connector == s->candidate_plane) return 0;

    /* Only follow the mapping that this single local consumer installed.
     * A primary plane uses a CRTC layer, never promote it to a plane ID. */
    int primary = drm->planeInfo[p].planeType == DRM_PLANE_TYPE_PRIMARY;
    if (primary ? (!drm->crtcInfo[r].used || drm->crtcInfo[r].layer != layer) :
                  (!drm->planeInfo[p].used || drm->planeInfo[p].layer != layer)) return 0;
    EGLint w=0, h=0;
    if (eglQuerySurface(display,surface,EGL_WIDTH,&w) &&
        eglQuerySurface(display,surface,EGL_HEIGHT,&h) && w > 0 && h > 0) {
        s->surface_width = (uint32_t)w;
        s->surface_height = (uint32_t)h;
    }
    EGLint state=0;
    if (query_stream && query_stream(display,stream,EGL_STREAM_STATE_KHR,&state)) {
        if (state != EGL_STREAM_STATE_EMPTY_KHR &&
            state != EGL_STREAM_STATE_NEW_FRAME_AVAILABLE_KHR &&
            state != EGL_STREAM_STATE_OLD_FRAME_AVAILABLE_KHR) return 0;
        s->stream_state = (uint32_t)state;
    }
    if (s->stream_state && peglQueryOutputLayerAttribEXT &&
        p1_has_output_drm(eglQueryString(display,EGL_EXTENSIONS))) {
        EGLint key = primary ? EGL_DRM_CRTC_EXT : EGL_DRM_PLANE_EXT;
        uint32_t id = primary ? s->crtc : s->candidate_plane;
        EGLAttrib filter[] = {key,(EGLAttrib)id,EGL_NONE}, value=0;
        EGLOutputLayerEXT match[2] = {0};
        count = 0;
        if (peglGetOutputLayersEXT(display,filter,match,2,&count) && count == 1) {
            if (match[0] != *bound) return 0;
            if (peglQueryOutputLayerAttribEXT(display,*bound,key,&value) && value) {
                if (value != (EGLAttrib)id) return 0;
                s->scope = primary ? P1_CRTC_LAYER : P1_PLANE_LAYER;
            }
        }
    }

    if (pdrmModeGetCrtc && pdrmModeFreeCrtc) {
        drmModeCrtcPtr crtc = pdrmModeGetCrtc(drm->fd,s->crtc);
        if (crtc) {
            int ok = crtc->crtc_id == s->crtc;
            if (ok && crtc->mode_valid && crtc->mode.hdisplay && crtc->mode.vdisplay) {
                s->mode_width = crtc->mode.hdisplay;
                s->mode_height = crtc->mode.vdisplay;
            }
            pdrmModeFreeCrtc(crtc);
            if (!ok) return 0;
        }
    }
    if (!p1_props(drm->fd,s->connector,DRM_MODE_OBJECT_CONNECTOR,P1_CONNECTOR_CRTC,P1_ACTIVE,s) ||
        !p1_props(drm->fd,s->crtc,DRM_MODE_OBJECT_CRTC,P1_ACTIVE,P1_PLANE_CRTC,s) ||
        !p1_props(drm->fd,s->candidate_plane,DRM_MODE_OBJECT_PLANE,P1_PLANE_CRTC,P1_NPROPS,s))
        return 0;
    if ((s->present & P1_PRESENT(P1_TYPE)) &&
        s->value[P1_TYPE] != (uint32_t)drm->planeInfo[p].planeType) return 0;
    const uint32_t links = P1_PRESENT(P1_CONNECTOR_CRTC)|P1_PRESENT(P1_ACTIVE)|
                           P1_PRESENT(P1_PLANE_CRTC)|P1_PRESENT(P1_FB);
    for (unsigned k=P1_CONNECTOR_CRTC; k<=P1_FB; ++k) {
        if (!(s->present & P1_PRESENT(k))) continue;
        if (!s->value[k]) s->routed = P1_INACTIVE;
        else if ((k == P1_CONNECTOR_CRTC || k == P1_PLANE_CRTC) && s->value[k] != s->crtc)
            return 0;
    }
    if (s->routed != P1_INACTIVE && (s->present & links) == links) {
        for (unsigned k=P1_SRC_W; k<=P1_CRTC_H; ++k) {
            if (k==P1_CRTC_X || k==P1_CRTC_Y) continue;
            if ((s->present & P1_PRESENT(k)) && !s->value[k]) return 0;
        }
        s->routed = P1_ROUTED;
    }
    return 1;
}

int p1_layer_query(EGLDisplay display, EGLStreamKHR stream, EGLSurface surface,
                   PFNEGLQUERYSTREAMKHRPROC query_stream, struct P1Layer *result)
{
    if (!result) return 0;
    memset(result,0,sizeof *result);
    struct P1Layer a,b;
    EGLOutputLayerEXT first = NULL, second = NULL;
    if (!nvGlDrmDev) return 0;
    const int fd = nvGlDrmDev->fd;
    if (!p1_layer_read(display,stream,surface,query_stream,&a,&first) ||
        !p1_layer_read(display,stream,surface,query_stream,&b,&second) ||
        !nvGlDrmDev || nvGlDrmDev->fd != fd || first != second ||
        a.connector != b.connector || a.crtc != b.crtc || a.candidate_plane != b.candidate_plane ||
        a.surface_width != b.surface_width || a.surface_height != b.surface_height ||
        a.mode_width != b.mode_width || a.mode_height != b.mode_height ||
        a.stream_state != b.stream_state || a.scope != b.scope || a.routed != b.routed ||
        a.present != b.present || a.transform != b.transform ||
        memcmp(a.value,b.value,sizeof a.value)) return 0;
    *result = a;
    return 1;
}
