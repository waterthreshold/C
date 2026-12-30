#!/bin/sh
dsp_monitor_service &
sleep 1
init.sh --na
amba_debug -g 89 -d 0
amba_debug -g 90 -d 0
sleep 0.2
amba_debug -g 89 -d 1
amba_debug -g 90 -d 1
sleep 0.1
amba_debug -g 117 -d 0
amba_debug -g 77 -d 0
sleep 0.2
amba_debug -g 117 -d 1
sleep 0.1
amba_debug -g 77 -d 1
sleep 0.1
modprobe imx675_mipi vinc_id=0x8b addr=0x3636 lane=4 
test_aaa_service -a &
sleep 0.5
rtsp_server &
test_encode --resource-cfg /etc/ext_scripts/cv72_vin_dual_5m_linear.lua --vout-cfg /usr/share/ambarella/lua_scripts/vout_hdmi.lua
test_encode -A -H 2592x1944 -b 0 -e
test_encode -B -H 2592x1944 -b 1 -e