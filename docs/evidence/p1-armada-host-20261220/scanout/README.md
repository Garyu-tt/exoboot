<!-- SPDX-License-Identifier: MIT -->
# Host plane geometry across the EGLStream boundary

This is an offline comparison of normalized metadata. It has no graphics
API, hardware access, process discovery, mode changes, image input or
observer integration. There is no G09 observation here.

## What the public Exoboot sources establish

All references below are relative to the Exoboot checkout. G08 refers
to docs/evidence/p1-g08-native16-physical-20261220. Armada refers to
docs/evidence/p1-armada-host-20261220.

* G08/G08-START-1442.md lines 74–79 and verify_g08_prefix.py line 33
  give the opened 720×1280 producer, 1280×720 guest and 90° presenter
  request. tools/p1/native-output-device.c lines 19–40 select current mode
  and a window size and check the returned demo dimensions. Armada/README.md
  lines 54–55 describe the vendor's initial EGL size queries and DRM setup.
  Neither an active KMS rectangle nor a later live surface query is logged.
* tools/p1/native-virgl-presenter.c lines 296–312 and 485–529 use that
  native size for the viewport and advertise the rotated guest extent.
  Lines 352–391 check swap and EGLStream counters. These counters contain
  no connector, CRTC, plane, framebuffer, crop, transform or pitch identity.
  The screenshot and cursor checks address other parts of the pipeline.
* G08/G08-CLIENT-1837.md lines 31–45 report host Linux 4.9.140-l4t,
  tegra_udrm links for card0 and renderD128, tegra_fb on tegradc, fb0
  U:720x1280p-60, virtual 720×1280, stride 2880, 32 bpp, fb0 rotate 0
  and fbcon rotate 3. No connector status or active plane rectangle was
  obtained. The guest card0 is a separate VirtIO device. The host fb0
  stride equals 720 × 4 bytes. That arithmetic says nothing about the
  pitch or DMA identity of a displayed EGL buffer.
* Armada/route/native-output-route.h treats the bound output layer and
  properties as identity tokens. It preserves the owner and does not
  read active atomic plane properties. Armada/timing measures software
  stages. Neither fills this metadata gap.

The file g08-summary.json transcribes only published scalar values from
two different times. It deliberately has no paired live reads. The
parser returns null for the active path, live EGL size, rectangles,
transform, framebuffer identity measurements and independent scales.
There is no factual basis here for assigning fbcon rotate 3 to EGL,
assuming zero KMS rotation, or selecting a corrective angle.

## Minimum data for a future read-only check

These are input requirements for an existing authorized metadata source,
not instructions to change capabilities or attach to a live owner. The
parser consumes one preselected path at a time. Preserve provenance for
the same boot, display device, owner and time bracket independently.
Use only metadata already exposed without modifying the running system.
If no safe view exists, record null. An ordinary sysfs survey did not
provide the necessary KMS data on G08.

1. Keep the **startup** guest, native and requested presenter rotation
   separate. A contemporary surface size needs an owner-side observation
   of EGL_WIDTH and EGL_HEIGHT on that producer surface. A second process
   cannot infer its EGLSurface from fb0. A layer association requires an
   independently known output layer mapped to that display device and
   plane, for example available EGL_EXT_output_drm attributes of the
   actual consumer. An enumeration of possible layers, a matching CRTC
   alone or one active plane is insufficient. Leave the association null
   if the owner provides no such mapping.
2. On the **display** device, a preexisting read-only view of the current
   KMS object properties is sufficient for a narrower plane-only result.
   Use the equivalent of drmModeObjectGetProperties with property names
   and bitmask enum indices from drmModeGetProperty. Keep the connector
   connection status and CRTC_ID, the CRTC object ID, ACTIVE and valid
   current mode dimensions, the plane ID, CRTC_ID, FB_ID, SRC_X/Y/W/H,
   CRTC_X/Y/W/H and rotation. Use current cached connector information
   only. The legacy plane list alone lacks the rectangles. Do not equate
   missing atomic properties on a restricted view with zero or no KMS.
3. Include framebuffer dimensions and pitch only from already available
   metadata for **that** FB_ID and device. Avoid operations that return
   new GEM handles. An imported VirGL texture ID, guest resource ID,
   fbdev name or pitch cannot identify an EGLStream scanout buffer. The
   vendor may use an intermediate buffer. This parser never asserts DMA
   buffer identity, hardware register state or physical panel output.
4. Retain two complete scalar observations, in order, of the same selected
   path. Unknown properties can be omitted or null in both. The parser
   rejects a change, including an FB_ID flip, and performs no interpolation.
   Equality is a consistency check. It cannot rule out intervening changes,
   concurrent owners or a stale view. If the driver hides these properties
   the current transform remains unknown. No modeset, TEST_ONLY, capability
   change, capture, second EGL session or debug interface is required here.

## Input and math

The JSON schema is p1-host-scanout-v1. Origins are public-summary,
synthetic and supplied. The origin label is descriptive only. The CLI
requires the independent SHA-256 of at most 16 KiB of ASCII JSON. See
anisotropic.fixture.json for two identical **synthetic** reads. Device
pairs denote the display node's major and minor number. Object IDs are
scoped to that device. The layer device and IDs must come from the
independent association, never copied from a candidate to force a match.
The parser accepts signed normalized CRTC_X/Y, integer pixel CRTC_W/H
and unsigned 16.16 SRC values. Rotation uses the raw bitmask and the
driver-advertised bit **indices**. A missing angle or bit table leaves
the scale undecided. Conflicting angles, integer substitutes such as
JSON booleans, unknown bits and mismatched references are rejected.

The reported scale follows each **source** axis, in pixels per source
pixel. For source size (w,h) and destination size (W,H), scales are
(W/w,H/h) for rotate-0 or rotate-180, and (H/w,W/h) for a quarter turn.
Reflection flags are preserved separately. Nominal rectangle ratios do
not account for clipping, other planes, later transforms or hidden
resampling. The parser does not compose these properties with the
presenter's requested clockwise rotation.

| Synthetic rectangles | KMS angle | Source X scale | Source Y scale |
| --- | --- | --- | --- |
| 720×1280 to 1280×720 | 0° | 16/9 to X | 9/16 to Y |
| 720×1280 to 1280×720 | 90° | 1 to Y | 1 to X |
| 720×1280 to 720×1280 | 90° | 16/9 to Y | 9/16 to X |

An active KMS path can be described without knowing which EGL layer owns
it. A true layer_matches_plane compares supplied identifiers. It cannot
bind a buffer or frame to a particular producer counter. A source rectangle
with unknown angle remains reportable on its own.

## Local checks

~~~sh
sha256sum -c SHA256SUMS
python3 -B -m unittest -q test_scanout
python3 -BO -m unittest -q test_scanout
python3 -B scanout.py g08-summary.json --sha256 3685b7e52338319252bd3869d3cdc3ee21d15befc1377a2631c4d01fa34d31f1
python3 -B scanout.py anisotropic.fixture.json --sha256 ebc04839f1b81d8c69e38c2a1be6c43f2a83ba389fb27bfdc1d9111eac876089
~~~

Exit 0 means the supplied metadata are internally consistent, including
an explicitly unknown path. Exit 2 rejects malformed or contradictory
inputs. Thirteen offline tests cover all rotation and reflection flag
combinations, independent scales, clipping, fractional 16.16 origins,
missing fields, stale observations, identity conflicts and the two
publicly reported fbdev and fbcon settings.
