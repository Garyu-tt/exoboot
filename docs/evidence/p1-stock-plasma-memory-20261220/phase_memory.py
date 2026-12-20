#!/usr/bin/env python3
"""Offline sensitivity analysis. This tool cannot admit or start a guest."""
import argparse
import hashlib
import json
from pathlib import Path


KiB, MiB, PAGE = 1024, 1048576, 4096
GENERAL = 2033096 * KiB
GUEST, COW, BACKEND = 1536 * MiB, 128 * MiB, 8 * MiB
HOST, CAPTURE, EVIDENCE = 128 * MiB, 8 * MiB, 16 * MiB
CORE, STARTUP, DECODER = 24 * MiB, 280 * MiB, 128 * MiB
PRESTAGE, ALIGN = 32 * MiB, 2 * MiB
KERNEL, INITRD, ELF = 15128968, 38792704, 66692624
BASE, ROOT_BYTES = 682305938, 3 * 1024 * MiB
INPUTS = (KERNEL, INITRD, ELF)
SLACK = STARTUP - CORE - DECODER - sum(INPUTS)
FIXED = GUEST + BACKEND + HOST + CAPTURE + EVIDENCE + CORE


def rounded(n, align=PAGE):
    return (n + align - 1) // align * align


# A malloc payload can begin inside a page. Also keep the entire previous
# margin. This covers the page span of the payload, not allocator internals.
INPUT_SPAN = sum(rounded(n+PAGE-1) for n in INPUTS)
STAGE = 2*MiB + rounded(KERNEL, ALIGN) + rounded(INITRD, ALIGN)
BANK_PADDING = (GUEST // (512*MiB)) * ALIGN
STAGING_MAP = STAGE + ALIGN
# LP64 BackingEntry = uint64_t + uint32_t + tail alignment, one array per
# resource. The stock byte cap checks the shadow, not these arrays.
DEFAULT_ENTRIES = 1024 * 16384 * 16
REQUEST = sum(rounded(n+PAGE-1) for n in (MiB, MiB-32, 24+64*KiB))


def image_layout():
    count = ROOT_BYTES // 65536
    snapshot = rounded(64 + count*4)
    offset = rounded(192 + 2*snapshot)
    slots = (COW-offset) // 65536
    return dict(base_page_bytes=rounded(BASE), cow_cap=COW, chunks=count, index=count*48,
                map_wire=snapshot, map_in_memory=count*4, header_and_first_snapshot_pages=rounded(192+snapshot),
                data_offset=offset, slots=slots, cow_file_bytes=offset + slots*65536)


def phases(backing_mib, *, keep_decoder=False, keep_inputs=False, keep_staging=False,
           stock_entry_arrays=False):
    """Reserve full guest and backend even before their mappings are created."""
    if backing_mib not in (96, 128, 256):
        raise ValueError('unsupported scenario')
    copies = INPUT_SPAN+SLACK
    mapped = FIXED+BANK_PADDING
    carry = DECODER if keep_decoder else 0
    late = carry + (STAGING_MAP if keep_staging else 0)
    # COW attaches before GPU and before the last original kernel read.
    # Reserve its full cap as soon as the disk opens, even though a fresh
    # file initially writes only the header and first map.
    device = mapped+copies+late+COW
    run = mapped+COW+late+backing_mib*MiB+REQUEST
    if keep_inputs:
        run += INPUT_SPAN
    if stock_entry_arrays:
        run += DEFAULT_ENTRIES
    return dict(decode=FIXED+copies+DECODER,
                install=mapped+copies+carry+STAGING_MAP,
                disk_attach=device, presenter_gpu_rng=device, execution=run)


def threshold(peak, extra=0):
    if type(extra) is not int or extra < 0:
        raise ValueError('invalid additional charge')
    required = rounded(peak) + rounded(extra)
    return dict(required_kib=required//KiB, margin_kib=(GENERAL-required)//KiB,
                prestage_margin_kib=(GENERAL-required-PRESTAGE)//KiB)


def scenario(backing, extra=0):
    variants = {
        'conditional_inclusive_backing': {},
        'if_decoder_retained': dict(keep_decoder=True),
        'if_input_pages_retained': dict(keep_inputs=True),
        'if_staging_unmap_failed': dict(keep_staging=True),
        'if_shadow_only_and_stock_entry_arrays': dict(stock_entry_arrays=True),
    }
    out = {}
    for label, kwargs in variants.items():
        sizes = phases(backing, **kwargs)
        out[label] = dict(phases_kib={k: rounded(v)//KiB for k, v in sizes.items()},
                          **threshold(max(sizes.values()), extra))
    return out


def sources(root):
    """Reject missing signatures or changed operation order before calculating."""
    s = 'skrillex/'
    r = s+'tools/linux/'
    t = 'exoboot/tools/p1/'
    e = 'exoboot/docs/evidence/'
    g = e+'p1-g04-native12-physical-20261220/'
    rules = {
        r+'replay.c': ['kernel = read_input(', 'read_input(argv[2]', 'replay_kernel_zstd_prepare(',
            'replay_profile16_prepare(', 'replay_kernel_zstd_install(', 'replay_disk_attach_compressed(',
            'replay_net_attach(', 'replay_host_output_open(', 'replay_gpu_attach(', 'replay_input_attach(',
            'native_image.plan.entry', 'replay_rng_seed_install(', 'free(kernel); kernel = NULL;',
            'free(initrd); initrd = NULL;', 'replay_kernel_zstd_close(&native_image);', 'replay_execute('],
        r+'replay_kernel_zstd.c': ['malloc(output_size)', 'ZSTD_createDCtx()', 'ZSTD_d_windowLogMax, 27',
            'ZSTD_decompressDCtx(', 'ZSTD_freeDCtx(decoder)', 'free(owner->elf)'],
        r+'replay_profile16.c': ['mmap(NULL, bytes + ALIGNMENT', 'MAP_NORESERVE', 'reserve(BANK_BYTES,',
            'round_up(kernel_size) + round_up(initrd_size)', 'reserve(staging_size,', 'prepare_layout(p,',
            'munmap(staging, staging_size + ALIGNMENT)'],
        s+'include/skrillex/linux_direct16.h': ['RUNTIME_BYTES = 0x00200000', 'ALIGNMENT = 0x00200000'],
        r+'replay_compressed_disk.c': ['INDEX_ENTRY = 48, COW_HEADER = 192', 'MAP_HEADER = 64',
            'DECODER_MAX = 512 * 1024', 'ZSTD_initStaticDCtx(', 'round_page(MAP_HEADER + d->count * 4)',
            'ftruncate(d->cow_fd, (off_t)d->cow_bytes)', 'write_at(d->cow_fd, 0, h,', 'write_at(d->cow_fd, COW_HEADER,'],
        r+'replay_compressed_disk.h': ['REPLAY_COMPRESSED_CHUNK 65536u'],
        r+'replay_gpu.c': ['virgl_renderer_init(', 'skr_virtio_gpu_init(', 'skr_virtio_gpu_default_limits()'],
        s+'source/virtio_gpu.c': ['HEADER = 24,', 'BackingEntry { uint64_t address; uint32_t length;',
            '1024, 64, 16384, 1024 * 1024, 64 * 1024', '64u * 1024 * 1024, 256u * 1024 * 1024',
            'calloc(count, sizeof(*entries))', 'total_backing_bytes - state->backing_size', 'shadow = malloc(size)',
            'words = malloc(size ? size : 4)', 'HEADER + d->limits.capset_bytes', 'r.bytes = malloc(r.read_size)'],
        t+'native-memory-admission.awk': ['usable = free_bytes - cma_bytes', 'startup = fixed + startup_runtime_bytes',
            'steady = fixed + steady_runtime_bytes + gpu_shadow_mib * mib'],
        t+'launch_stock_compressed_s35.sh': ['15128968', '38792704', '128 + CAPTURE_RESERVE_MIB + 32',
            'guest_mib=1536 -v cow_cap_mib=128 -v backend_mib=8',
            'startup_runtime_bytes=293601280 -v steady_runtime_bytes=25165824', 'gpu_shadow_mib=256',
            'capacity poststage "$S/final-admission"', 'mount -t tmpfs -o size=128m'],
        t+'native-virgl-presenter.c': ['malloc(c->rgba_bytes + width * 3)'],
        g+'launch_stock_gpu_g04.sh': ['sealed "$BASE" 682305938', '+128 host +8 capture +16 evidence',
            'required=1976*1024'],
        g+'G04-START-0108.md': ['2033096 KiB', '2023424 KiB', '9672 KiB'],
        e+'p1-stock-amd64v1-s32-20261218/HANDOFF.md': ['13,603,432 bytes'],
        e+'p1-s35-running-diagnostics-20261219/summary.json': ['"elf_bytes": 66692624'],
    }
    result = {}
    for name, tokens in rules.items():
        buf = (root/name).read_bytes()
        cursor = 0
        lines = []
        for token in tokens:
            pos = buf.find(token.encode(), cursor)
            if pos < 0:
                raise ValueError('review changed source: '+name+' / '+token)
            lines.append(buf[:pos].count(b'\n')+1)
            cursor = pos+len(token)
        result[name] = dict(sha256=hashlib.sha256(buf).hexdigest(), checked_lines=lines)
    return result


def report(root, extra_kib=0):
    pins = sources(root)
    extra = extra_kib*KiB
    return dict(scope='offline planning only', launch_authorized=False, physical_bound_proved=False,
                historical_general_free_kib=GENERAL//KiB, extra_nonresident_kib=extra_kib,
                old_artifact_credit_bytes=0, cma_or_cache_credit_bytes=0,
                poststage_assumes_resident_base_and_boot_artifacts=True,
                prestage_extra_kib=PRESTAGE//KiB, disk=image_layout(),
                startup=dict(input_copy_bytes=sum(INPUTS), input_page_span=INPUT_SPAN,
                    retained_margin=SLACK, decoder_policy=DECODER, stage_payload=STAGE,
                    stage_mapping=STAGING_MAP, guest_mapping_extra=BANK_PADDING),
                graphics=dict(default_entry_arrays_payload=DEFAULT_ENTRIES, command_page_span=REQUEST),
                original_g04={k:v for k,v in threshold(FIXED-CORE+STARTUP).items() if k != 'prestage_margin_kib'},
                unchanged_gate_with_new_cow=threshold(FIXED-CORE+COW+STARTUP, extra),
                alternatives={str(b):scenario(b, extra) for b in (96,128,256)}, source_checks=pins)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('work', type=Path)
    parser.add_argument('--extra-kib', type=int, default=0,
                        help='additional allocations missing from the historical poststage snapshot')
    args = parser.parse_args()
    print(json.dumps(report(args.work, args.extra_kib), indent=2, sort_keys=True))
