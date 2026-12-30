#!/bin/sh
#echo 123
printk_level=`cat /proc/sys/kernel/printk`
echo 1 >  /proc/sys/kernel/printk
for str in $(i2cdetect -l | awk '{print $1}')
do
	bus=$(echo "${str}" | sed 's/i2c-//g')
	echo "Bus address: ${bus}:"
	i2cdetect -y $bus 
done 
echo $printk_level > /proc/sys/kernel/printk 

i2cget -f -y 1 0x70 0x00 # temprature sensor 

cat /sys/class/hwmon/hwmon0/temp1_input # temprature sensor 