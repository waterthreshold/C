#!/bin/sh
init.sh --os08a10
test_aaa_service -N 0 &
modprobe ambarella_fb resolution=720x480 mode=clut8bpp
res="3840x2160"
test_encode -A -i $res --cvbs auto -X --bsize $res --bmaxsize $res --smaxsize $res -H $res -b 0 --raw-capture 1
test_encode -A -i $res -X --bsize $res --bmaxsize $res --smaxsize $res -H $res -b 0 --raw-capture 1
test_encode -A -e
rtsp_server &