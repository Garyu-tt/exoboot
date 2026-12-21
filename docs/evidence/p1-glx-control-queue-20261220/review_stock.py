#!/usr/bin/env python3
"""Read the pinned ext4 and inspect stock GLX and VirtIO trace support. No guest execution."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / 'p1-stock-plasma-route-20261220'))
from audit_stock import BASE, K, Image, require, sha

LIB = '/usr/lib/x86_64-linux-gnu/'
EXE = '/usr/bin/glxgears.x86_64-linux-gnu'
GLES = '/usr/bin/es2gears_wayland.x86_64-linux-gnu'
MODULE = '/usr/lib/modules/' + K + '/kernel/drivers/gpu/drm/virtio/virtio-gpu.ko.zst'
MOD_SHA = '629242529fd5e8ae630ca6a07c99e81c0aeb5de06f1ce677efdbe007f3879ef5'
KERNEL_SHA = 'fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be'
KERNEL_BYTES = 15128968
MAPPED = {
    EXE: '00dbc7d217af1e885200b0cdcdad345cd747f102cc7549319e50593f94f9cfbb',
    LIB + 'libdrm.so.2.125.0': 'ff39219aa058421e46afd36851342370cd1932d2557eb22f54e129755642bf67',
    LIB + 'libGLX_mesa.so.0.0.0': 'fbf54a7c8aa0805e73923c99289739317d90a63f32f791d31aa6b8d510bb673a',
    LIB + 'libgallium-25.2.8-0ubuntu0.24.04.5.so': '74a08df4f8e63b67f7500e996072a0d8f6c16359d0c04b10de765f8c6acb87dc',
}
PINS = {
    **MAPPED,
    GLES: '88586865f4efb9e983d49ee79f1d434d9d2f3e541da5b44ba89646d612cf353d',
    LIB + 'dri/libdril_dri.so': '6eaf2c5a544f84c8479365c5fd3f09aa0452f19ba724c3718aa21b777e3266d6',
    MODULE: '81f0462f73d92d08c699a9a33a33a6f08957bbd6e7576d831b4d8c4e3f83a89a',
}
FORMAT = ('vdev=%d vq=%u name=%s type=0x%x flags=0x%x fence_id=%llu '
          'ctx_id=%u num_free=%u seqno=%u')


def review_module(module):
    require(sha(module) == MOD_SHA)
    require(module.startswith(b'\x7fELF\x02\x01') and module[16:20] == b'\x01\0\x3e\0')
    require(module.endswith(b'~Module signature appended~\n'))
    for word in ('virtio_gpu_cmd_queue', 'virtio_gpu_cmd_response', FORMAT + '\n',
                 'virtio_gpu_execbuffer_ioctl', 'virtio_gpu_cmd_submit', 'control'):
        require(word.encode() + b'\0' in module)
    # Exact unrelocated .text offsets of this one Ubuntu kernel module.
    # No pattern search on arbitrary kernels. See README for the objdump review.
    headers, = struct.unpack_from('<Q', module, 40)
    require(struct.unpack_from('<H', module, 58)[0] == 64)
    pos, length = struct.unpack_from('<QQ', module, headers + 3*64 + 24)
    require((pos, length) == (0xa0, 0xa829))
    text = module[pos:pos+length]
    checks = {
        0x34ec: '894858488b10',              # save seqno, use request header
        0x3be1: '4d8b7e20418b4e58',          # load response and same buffer's seqno
        0x3c51: '4c89fae800000000',          # pass response header to trace call
        0x3bef: '418b0f81f900110000',        # compare response type with OK_NODATA
        0x5331: 'c7466007020000e8d3e2ffff',  # SUBMIT_3D, fenced control path
        0x998c: '418b07',                    # read hdr->type, flags, fence, context
        0x9995: '418b4704', 0x999c: '498b4708', 0x99a4: '418b4710',
        0x99b3: '8b459c894330',              # copy seqno to trace record
    }
    for offset, encoded in checks.items():
        require(text.startswith(bytes.fromhex(encoded), offset))
    return dict(kernel=K, sha256=MOD_SHA, wire_format=FORMAT,
                events=['virtio_gpu_cmd_queue', 'virtio_gpu_cmd_response'],
                verified_instruction_sites=len(checks))


def review(image):
    im = Image(image)
    require(BASE == '32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202')
    im.link('/usr/bin/glxgears', EXE.rsplit('/', 1)[1])
    im.link('/usr/bin/es2gears_wayland', GLES.rsplit('/', 1)[1])
    kernel = im.cat('/boot/vmlinuz-' + K)
    require(len(kernel) == KERNEL_BYTES and sha(kernel) == KERNEL_SHA)
    for name in ('virtio_gpu', 'swrast'):
        im.link(LIB + 'dri/' + name + '_dri.so', 'libdril_dri.so')
    config = im.cat('/boot/config-' + K).splitlines()
    for symbol in ('CONFIG_TRACEPOINTS=y', 'CONFIG_TRACING=y', 'CONFIG_DRM_VIRTIO_GPU=m'):
        require(symbol.encode() in config)
    for name, digest in PINS.items():
        data = im.cat(name)
        require(sha(data) == digest)
        if name != MODULE:
            require(data.startswith(b'\x7fELF\x02\x01') and data[18:20] == b'\x3e\0')
        if name == EXE:
            for field in (b'glGetString\0', b'glXSwapBuffers\0', b'GL_RENDERER   = %s\n\0',
                          b'GL_VERSION    = %s\n\0', b'GL_VENDOR     = %s\n\0',
                          b'%d frames in %3.1f seconds = %6.3f FPS\n\0'):
                require(field in data)
            require(data.startswith(bytes.fromhex('bf011f0000e888f4ffff488d3571220000'), 0x328e))
            require(data.startswith(b'GL_RENDERER   = %s\n\0', 0x5510))
        elif name == GLES:
            require(b'eglSwapBuffers\0' in data and b'glDrawArrays\0' in data)
            require(b'EGL_VENDOR = %s' in data and b'GL_RENDERER' not in data and b'glGetString\0' not in data)
        elif name == MODULE:
            module = subprocess.run(['/usr/bin/zstd', '-dc'], input=data, capture_output=True, check=True)
            require(not module.stderr)
            gpu = review_module(module.stdout)
        elif 'libgallium' in name:
            require(b'virgl (%s)\0' in data and b'virtio_gpu\0' in data)
    require(im.before == im.identity())
    return dict(image_sha256=BASE, kernel_sha256=KERNEL_SHA, kernel_bytes=KERNEL_BYTES,
                sha256=PINS, module=gpu, same_dri_shim_for_virtio_gpu_and_swrast=True,
                glxgears_has_gl_renderer_query_and_format=True, es2gears_wayland_has_gl_renderer_format=False,
                guest_execution=False, physical_display=False, acceleration_confirmed=False)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('stock_ext4', type=Path)
    try:
        result = review(p.parse_args().stock_ext4)
    except (OSError, ValueError, subprocess.SubprocessError, struct.error):
        raise SystemExit('Stock image or tool contract differs')
    print(json.dumps(result, indent=2, sort_keys=True))
