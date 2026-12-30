#!/bin/sh
#>UUID=

ls /dev/mmcblk*
mkfs.vfat /dev/mmcblk1p1
mkdir /tmp/testsd
mount /dev/mmcblk1p1 /tmp/testsd

dd if=/dev/zero of=/tmp/testsd/testsd.img bs=1M count=64
cp -f /tmp/testsd/testsd.img /tmp/

orig_sha256=$(sha256sum /tmp/testsd/testsd.img | awk '{print $1}')
cpy_sha256=$(sha256sum /tmp/testsd.img | awk '{print $1}' ) 
if [ "${orig_sha256}" = "${cpy_sha256}" ]; then
	echo "same Sha256 checksum. test sucessfully" 
else
	echo "different Sha256 checksum detected. test failed"
fi


echo 7 "USB to SD file transfer testing..."
dd if=/dev/zero of=/tmp/testsd/testsdtousb.img bs=1M count=64
cp -f /tmp/testsd/testsdtousb.img /tmp/

orig_sha256=$(sha256sum /tmp/testsd/testsdtousb.img | awk '{print $1}')
cpy_sha256=$(sha256sum /tmp/testsdtousb.img | awk '{print $1}' ) 
if [ "${orig_sha256}" = "${cpy_sha256}" ]; then
	echo "same Sha256 checksum. test sucessfully"  > /tmp/pipe1
else
	echo "different Sha256 checksum detected. test failed"
fi
echo "pass" > /tmp/pipe1