#!/bin/sh
init.sh --na
sleep 0.2
amba_debug -g 67 -d 0
amba_debug -g 68 -d 0
sleep 0.1
amba_debug -g 67 -d 1
amba_debug -g 68 -d 1
sleep 0.1
amba_debug -g 116 -d 0
amba_debug -g 36 -d 0
amba_debug -g 40 -d 0
amba_debug -g 41 -d 0
sleep 0.2
amba_debug -g 41 -d 1
sleep 0.1
amba_debug -g 40 -d 1
sleep 0.1
amba_debug -g 36 -d 1
sleep 0.1
amba_debug -g 116 -d 1
sleep 1
modprobe imx675_mipi vinc_id=0x40b8 addr=0x36363636 lane=4 
sleep 2
test_aaa_service -a &
sleep 2
test_encode --resource-cfg /etc/ext_scripts/cv5_lefkosia_4_vin_2592x1944_linear.lua  --vout-cfg /usr/share/ambarella/lua_scripts/vout_hdmi.lua
sleep 1
test_encode -A -H 2592x1944 -b 0 -e
test_encode -B -H 2592x1944 -b 4 -e
test_encode -C -H 2592x1944 -b 6 -e
test_encode -D -H 2592x1944 -b 8 -e
rtsp_server &