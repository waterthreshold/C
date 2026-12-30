#!/bin/sh
die(){
	msg=$1
	echo "$msg"
	exit 1
}
echo 8 > /sys/class/gpio/export
echo out > /sys/class/gpio/gpio8/direction
echo 1 > /sys/class/gpio/gpio8/value
usb_role_switch.sh host

[ $? -eq 0 ] && echo "Switch to Host mode!!"
sleep 5

ls /storage/sda1
[ $? -ne 0 ] && die "failed"

ls /dev/sd*
sleep 2
mkfs.vfat /dev/sda1
[ ! -d /tmp/testusb ] && mkdir /tmp/testusb
mount /dev/sda1 /tmp/testusb
dd if=/dev/zero of=/tmp/testusb/testusb.img bs=1M count=64
cp -f /tmp/testusb/testusb.img /tmp/
orig_sha256=$(sha256sum /tmp/testusb/testusb.img | awk '{print $1}')
cpy_sha256=$(sha256sum /tmp/testusb.img | awk '{print $1}' ) 
if [ "${orig_sha256}" = "${cpy_sha256}" ]; then
	echo "same Sha256 checksum. test sucessfully"
else
	echo "different Sha256 checksum detected. test failed"
fi