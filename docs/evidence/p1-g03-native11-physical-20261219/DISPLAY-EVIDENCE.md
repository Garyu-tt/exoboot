# G01 glyph audit and G03 panel comparison

The archived G01 fbcon marker matches the original Ubuntu font at every white
pixel after rotating the native capture 90 degrees counterclockwise. The G01
LCD orientation remains open. See [the G03 photo](G03-LCD-2238.md) for a later observation.
No G03 Xorg, guest 3D or panel claim follows from these offline checks.

## Physical G01 capture

The retained sample is frame 291, resource frame 289, resource 2, texture 1,
producer 291 and consumer 291. Its P6 and ELF hashes are in `g01-glyphs.json`.
The original Ubuntu 6.8.0-151-generic vmlinuz SHA-256 is
`fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be`.
The retained extraction receipt is `p1-s35-kernel-elf-2645-01/result.json`.

The check follows the unique VGA8x16 name pointer in that ELF's .rodata to
the 8 by 16, 256-character font at file offset 0x18afee0. It compares all
119 character cells of the four text lines against the white pixel set of
the entire P6. The lines include the executed nonce, phase A, kernel version
and driver string from the G01 guest marker. The match has 3,317 ink pixels,
zero missing and zero extra. Each of the other three dimension-swapping
transforms has 6,634 mismatches. The 16 gray pixels occupy the 8 by 2 cursor
position on the next line. This distinguishes the net composed orientation
for this fbcon resource, including the direction of individual glyphs.

## Coordinate trace

1. The archived guest reported 1280 by 720, 32 bpp on virtio_gpudrmfb.
   The G01 runner imported a full-size texture with format 2, flags 1.
   No separate raw GL texture dump was used. A later Xorg resource may have
   different flags. Check its own import line and full crop.
2. Skrillex eb8e343d, `tools/virgl/virtio_gpu_virgl.c`, obtains renderer
   resource information and forwards texture, source crop and damage.
   Exoboot 88fe317c, `tools/p1/native-virgl-presenter.c` lines 278–285,
   uses texture coordinate t = 1 − v with VIRGL_RESOURCE_Y_0_TOP, t = v
   otherwise, before the physical transform.
3. In `native-presenter-geometry.c`, rotation 90 maps guest pixel centers
   to native pixel indices (719 − y, x), with scale 1 for the full crop.
   The G03 launcher requests the same 720x1280:90. A correctly composed
   guest window at 520x140+40+40 would cover native x 540–679, y 40–559
   before window borders.
4. `native-virgl-presenter.c` reads RGBA from the composed buffer before
   eglSwapBuffers, waits for the EGL stream consumer and publishes top-first
   RGB by reversing GL row order. The capture is one-shot on a subsequent
   scanout or flush. A stationary image can have no further flush until it
   closes. Client dispatch alone cannot establish that its contents were drawn.
5. `native-output-device.c` requests NvGlDemo current mode. NVIDIA's
   nvgldemo_win_egldevice.c binds the EGL stream to the output layer.
   The stream counters do not describe the physical scan direction, panel
   mounting or any later transform. No rotation change is justified here.

## Reproduce locally

Python 3 standard library only. Use these commands from this directory.
Set P1_ROOT to the existing laptop p0 directory and EXO to the Exoboot checkout.
The libXfont2 extraction uses read-only debugfs on the retained regular image
in WSL. Keep that binary local and separate from versioned evidence.

```sh
export P1_ROOT EXO
export P1_QEMU_LOG="$EXO/docs/evidence/p1-stock-ubuntu-20261218/qemu-plasma-control-03/qemu-stock-plasma-03/serial.log"
export P1_XFONT="$(mktemp)"
debugfs -R 'cat /usr/lib/x86_64-linux-gnu/libXfont2.so.2.0.0' \
  "$P1_ROOT/p1-stock-ubuntu-desktop-a6a743-v1/ubuntu-desktop.ext4" > "$P1_XFONT"
python3 -B -m unittest -v test_panel_geometry test_renderer_report
python3 -B panel_geometry.py g01 \
  "$P1_ROOT/p1-g01-prep-2645-01/capture-evidence-01/frame.ppm" \
  "$P1_ROOT/p1-s35-kernel-elf-2645-01/vmlinux.original.elf"
```

Three tests use the optional local inputs above. Synthetic masks stay in
test memory. Tests cover four orientations, perspective corner mapping, skew,
brightness variation, duplicate markers, altered nonce, blank photo, malformed
PPM, one changed archived pixel, a wrong glyph source, ambiguous or mixed
renderer reports and the retained QEMU llvmpipe control.

## G03 Xorg and photo checks

First use the separate collector to verify identity, guest actions, authenticated
xdpyinfo, metadata and real frame ordering. Preserve the observed frame's import
record. Compare its original pixels independently.

```sh
python3 -B panel_geometry.py xmessage "$CAPTURE/frame.ppm" "$P1_XFONT"
python3 -B panel_geometry.py xmessage "$CAPTURE/frame.ppm" "$P1_XFONT" \
  --photo "$PHOTO_PPM" --corners "$xTL" "$yTL" "$xTR" "$yTR" "$xBR" "$yBR" "$xBL" "$yBL"
```

The unchanged G02 script requests a dark blue #102040 window with white text,
an OK button and a 120 guest-second timeout. For this 71-character line the
original libXfont2 builtin fixed PCF gives 991 lit pixels. The matcher requires
a unique full 6x13 text mask including all 32 nonce characters inside the
requested region. It counts dark-blue pixels separately. Font substitution,
wrapping, cursor overlap or an intermediate repaint can yield an inconclusive
result. Preserve the frame and inspect it before diagnosing the cause. The
stock PCF comparison has only been exercised on an in-memory test mask.

Use an independent, sharp, high-resolution photo of the same stable scene,
with physical controls and all four LCD corners visible. Preserve the camera
original, digest, shot time, run identity and relevant serial/frame interval.
The G02 nonce is reused by design, so text alone cannot establish provenance.
Decode a separate analysis copy to canonical RGB8 P6 without scaling, cropping,
automatic orientation or mirroring. For example, an existing ffmpeg can decode
with `ffmpeg -n -noautorotate -i "$ORIGINAL" -frames:v 1 -pix_fmt rgb24 "$PHOTO_PPM"`.
Provide the active LCD edge corners in physical left-to-right handheld order
TL TR BR BL, in decoded raster edge coordinates. Exclude mirrored-camera shots.

The tool projects logical glyph pixels into that quadrilateral, scoring both
the entire marker and the nonce region by luminance correlation. It tests
±1 logical pixel alignment and eight normalized axis transforms, including
independent scaling of swapped axes. It reports a candidate only if the lower correlation reaches
0.55 and beats the next orientation by at least 0.18. These are heuristic
thresholds tested on synthetic arrays. A weak, tied or incomplete comparison
returns no orientation. Review the readable text, timestamp and image content
independently. A matching photo remains human evidence. The software never
sets physical_panel_confirmed. A different run's photo cannot fill this gap.

## Stock Wayland readiness and evidence boundary

The G03 launcher pins the 682,305,938-byte compressed base with SHA-256
`91d4da61021610118583bac9bd1509312ca8f84ee63f12e548abfc27f8467d5f`.
Its packing record binds the earlier 3 GiB ext4 with SHA-256
`32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202`.
Read-only debugfs inspection of the retained image found the following.

| Component | Available guest input |
|---|---|
| Session | systemd 255.4, graphical.target, SDDM 0.20.0, plasmawayland.desktop invoking the stock D-Bus wrapper and startplasma-wayland |
| Desktop | KWin Wayland 5.27.11, Plasma workspace Wayland 5.27.12, D-Bus 1.14.10, Xwayland, Konsole and Dolphin |
| Rendering | libdrm 2.4.125, Mesa 25.2.8, virtio_gpu_dri.so pointing to libdril_dri.so |
| Inspection | /usr/lib/qt5/bin/qdbus, eglinfo, glxinfo, eglgears_wayland, egltri_wayland and es2gears_wayland |

The current diagnostic chroot uses ro,noload on /dev/vda and private 4 MiB
/run and 8 MiB /tmp mounts. It does not start the installed system's normal
PID 1, seat management, display manager or user session. Xorg currently has
its own diagnostic path. Do not start a competing DRM owner. The installed
desktop needs the ordinary system and user buses, logind seat, a writable
session with adequate RAM and a verified graphical user environment. Preserve
the read-only base. No live boot, mount or session transition was attempted.

For a future verified Wayland session, retain the successful original user
session outputs of `/usr/lib/qt5/bin/qdbus org.kde.KWin /KWin supportInformation`
and `eglinfo -B -p wayland`, with exit statuses, run identity and timings.
Check the actual session in loginctl and the graphical user service environment
as in Exoboot's S33 GRAPHICS-ACCEPTANCE-HANDOFF.md. KWin can report operation
mode Xwayland in a Wayland session. GLX alone covers the Xwayland path.

```sh
python3 -B renderer_report.py "$KWIN_REPORT" --wayland "$WAYLAND_EGLINFO"
```

The checker classifies the renderer strings only. Its retained QEMU control
reports llvmpipe (LLVM 20.1.2, 256 bits) despite an active DRM backend. A
positive VirGL pair is tested synthetically. Correlate a real Wayland app
with the guest DRM render node, a real graphical update and the same runner's
nonsoftware VirGL backend. A host Tegra presenter alone cannot qualify guest
acceleration. In Skrillex eb8e343d, source/virtio_gpu.c handles SUBMIT_3D,
but SkrVirtioGpuStats and replay_gpu_close aggregate commands, contexts and
fences. Those totals cannot prove which guest application submitted 3D work.
