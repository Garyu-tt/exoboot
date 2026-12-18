# virgl_preflight_command
d=/run/p0/p1-a6a743/virgl-preflight-01; if mkdir "$d"; then cat /proc/sys/kernel/random/boot_id > "$d/boot-id"; cat /proc/modules > "$d/modules"; cat /proc/meminfo > "$d/meminfo"; /p0/busybox dmesg > "$d/dmesg"; /p0/busybox sha256sum /run/p0/p1-a6a743/egl/MANIFEST.json > "$d/base-sha256"; /p0/busybox od -An -tx1 /sys/module/firmware_class/parameters/path > "$d/fw-path"; printf '\n__VIRGL_PREFLIGHT_A6__\n'; cat "$d/boot-id" "$d/base-sha256" "$d/fw-path"; /p0/busybox readlink /sys/devices/57000000.gpu/driver; cat /proc/uptime; fi

# virgl_decode_command
d=/run/p0/p1-a6a743/virgl; w=/run/p0/xfer-a6a743-virgl1/wire.b64; if [ "$(/p0/busybox sha256sum "$w" | /p0/busybox cut -d' ' -f1)" = 4856bcf1ae39cea06bc717e359474f92773dd1426daa2d7fb6efe377a8ab12e1 ] && mkdir "$d"; then /p0/busybox base64 -d "$w" | /p0/busybox gzip -dc > "$d/addon.tgz"; if [ "$(/p0/busybox sha256sum "$d/addon.tgz" | /p0/busybox cut -d' ' -f1)" = e355bb470cd702502bb117bd907ab3a863da8310684180feda7bbe1c09d7013f ]; then /p0/busybox tar -xzf "$d/addon.tgz" -C "$d" && /p0/busybox sha256sum "$d/MANIFEST.json" "$d/bin/host-virgl-probe"; fi; fi

# virgl_gles_command
d=/run/p0/p1-a6a743/virgl-gles-01; v=/run/p0/p1-a6a743/virgl; e=/run/p0/p1-a6a743/egl; if [ "$(cat /proc/sys/kernel/random/boot_id)" = 6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6 ] && mkdir "$d"; then cat /proc/uptime > "$d/start"; cat /proc/sys/kernel/random/boot_id > "$d/boot-id"; /p0/busybox dmesg > "$d/dmesg-before"; /p0/busybox timeout -s TERM -k 2 70 /p0/busybox sh "$v/run-host-virgl-probe.sh" "$e" --api gles --frames 4 --timeout 60 --output "$d/pixels" > "$d/stdout.jsonl" 2> "$d/stderr"; echo $? > "$d/status"; cat /proc/uptime > "$d/end"; /p0/busybox dmesg > "$d/dmesg-after"; printf '\n__VIRGL_GLES_A6_DONE__\n'; cat "$d/status" "$d/stderr"; /p0/busybox tail -n 8 "$d/stdout.jsonl"; fi

# virgl_gles_archive_command
p=/run/p0/p1-a6a743; if [ ! -e "$p/virgl-gles-01.tgz" ]; then /p0/busybox sha256sum "$p/virgl/bin/host-virgl-probe" "$p/virgl/lib/"* > "$p/virgl-gles-01/artifacts.sha256"; /p0/busybox tar -czf "$p/virgl-gles-01.tgz" -C "$p" virgl-preflight-01 virgl-gles-01 virgl/MANIFEST.json virgl/src virgl/run-host-virgl-probe.sh; /p0/busybox wc -c "$p/virgl-gles-01.tgz"; /p0/busybox sha256sum "$p/virgl-gles-01.tgz"; /p0/busybox grep -E 'gl_vendor|gl_renderer|gl_version|virgl_caps|virgl_pixels|context_lifetime|fence_retired' "$p/virgl-gles-01/stdout.jsonl"; fi

# virgl_gles_archive_v2_command
p=/run/p0/p1-a6a743; if [ ! -e "$p/virgl-gles-01-v2.tgz" ]; then /p0/busybox tar -cf "$p/virgl-gles-01.tar" -C "$p" virgl-preflight-01 virgl-gles-01 virgl/MANIFEST.json virgl/src virgl/run-host-virgl-probe.sh && /p0/busybox gzip -c "$p/virgl-gles-01.tar" > "$p/virgl-gles-01-v2.tgz" && /p0/busybox wc -c "$p/virgl-gles-01-v2.tgz" && /p0/busybox sha256sum "$p/virgl-gles-01-v2.tgz"; fi

# virgl_gl_command
d=/run/p0/p1-a6a743/virgl-gl-01; v=/run/p0/p1-a6a743/virgl; e=/run/p0/p1-a6a743/egl; if [ "$(cat /proc/sys/kernel/random/boot_id)" = 6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6 ] && mkdir "$d"; then cat /proc/uptime > "$d/start"; cat /proc/sys/kernel/random/boot_id > "$d/boot-id"; /p0/busybox dmesg > "$d/dmesg-before"; /p0/busybox timeout -s TERM -k 2 70 /p0/busybox sh "$v/run-host-virgl-probe.sh" "$e" --api gl --frames 4 --timeout 60 --output "$d/pixels" > "$d/stdout.jsonl" 2> "$d/stderr"; echo $? > "$d/status"; cat /proc/uptime > "$d/end"; /p0/busybox dmesg > "$d/dmesg-after"; printf '\n__VIRGL_GL_A6_DONE__\n'; cat "$d/status" "$d/stderr"; /p0/busybox tail -n 8 "$d/stdout.jsonl"; fi

# virgl_physical_archive_command
p=/run/p0/p1-a6a743; if [ ! -e "$p/virgl-physical-01.tgz" ]; then /p0/busybox sha256sum "$p/virgl/bin/host-virgl-probe" "$p/virgl/lib/"* > "$p/virgl-gl-01/artifacts.sha256"; /p0/busybox tar -cf "$p/virgl-physical-01.tar" -C "$p" virgl-preflight-01 virgl-gles-01 virgl-gl-01 virgl/MANIFEST.json virgl/src virgl/licenses virgl/run-host-virgl-probe.sh virgl-gles-01.tgz && /p0/busybox gzip -c "$p/virgl-physical-01.tar" > "$p/virgl-physical-01.tgz" && /p0/busybox wc -c "$p/virgl-physical-01.tgz" && /p0/busybox sha256sum "$p/virgl-physical-01.tgz"; fi

