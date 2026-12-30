#!/bin/sh
for i in `seq 504 511`
do
	if [ ! -d "/sys/class/gpio/gpio$i" ];
	then
		echo $i > /sys/class/gpio/export
		[ $? -ne 0 ] && echo "gpio$i export error!!" && exit 1
		echo "in" > /sys/class/gpio/gpio$i/direction
		[ $? -ne 0 ] && echo "gpio$i set direction error!!" && exit 1
	fi
	
done
echo "Successfully"

