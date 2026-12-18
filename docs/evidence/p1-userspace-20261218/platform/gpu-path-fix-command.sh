#!/p0/busybox sh
# Linux firmware_class.path keeps embedded newline bytes.
printf '%s' '/run/p0/p1-a6a743/gpu/lib/firmware' > /sys/module/firmware_class/parameters/path
