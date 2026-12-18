#!/bin/bash

set -e

mount configfs /sys/kernel/config -t configfs

# Wait for any modules to load and initialize
try_count=0
while [ ${try_count} -lt 50 ]
do
	udc_dev_t210=700d0000.xudc
    if [ -e "/sys/class/udc/${udc_dev_t210}" ]; then
        udc_dev="${udc_dev_t210}"
        break
    fi
    sleep 0.1
    try_count=$((try_count + 1))
done
echo "found 700d0000.xudc" > /dev/kmsg
if [ "${udc_dev}" == "" ]; then
    echo No known UDC device found
    exit 1
fi

mkdir -p /sys/kernel/config/usb_gadget/l4t
cd /sys/kernel/config/usb_gadget/l4t

echo 0x0955 > idVendor
echo 0x7020 > idProduct
echo 0x0002 > bcdDevice
echo 0xEF > bDeviceClass
echo 0x02 > bDeviceSubClass
echo 0x01 > bDeviceProtocol

mkdir -p strings/0x409
if [ -f /proc/device-tree/serial-number ]; then
    serialnumber="$(cat /proc/device-tree/serial-number|tr -d '\000')"
else
    serialnumber=no-serial
fi
echo "${serialnumber}" > strings/0x409/serialnumber
# If this script is modified outside NVIDIA, the manufacturer and product values
# MUST be replaced with appropriate vendor-specific values.
echo "NVIDIA" > strings/0x409/manufacturer
echo "Linux for Tegra" > strings/0x409/product

cfg=configs/c.2
mkdir -p "${cfg}"
cfg_str=""

# If two USB configs are created, and the second contains RNDIS and ACM, then
# Windows will ignore at the ACM function in that config. Consequently, this
# script creates only a single USB config.
cfg_str="${cfg_str}+ACM"
func=functions/acm.GS0
mkdir -p "${func}"
ln -sf "${func}" "${cfg}"

mkdir -p "${cfg}/strings/0x409"

# :1 in the variable expansion strips the first character from the value. This
# removes the unwanted leading + sign. This simplifies the logic to construct
# $cfg_str above; it can always add a leading delimiter rather than only doing
# so unless the string is previously empty.
echo "${cfg_str:1}" > "${cfg}/strings/0x409/configuration"

echo "${udc_dev}" > UDC

getty -n -l /bin/bash ttyGS0 115200 linux&

cd - # Out of /sys/kernel/config/usb_gadget

exit 0
