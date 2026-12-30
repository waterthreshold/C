#!/bin/sh
if [ -e "/sys/bus/iio/devices/iio:device0/in_voltage0_raw" ]; then
echo "/sys/bus/iio/devices/iio:device0/in_voltage0_raw"
cat /sys/bus/iio/devices/iio:device0/in_voltage0_raw
echo "28 succesfully"
fi
if [ -e "/sys/bus/iio/devices/iio:device0/in_voltage1_raw" ]; then
echo "/sys/bus/iio/devices/iio:device0/in_voltage1_raw"
cat /sys/bus/iio/devices/iio:device0/in_voltage1_raw
echo "29 succesfully"
fi
# cat /sys/bus/iio/devices/iio:device0/in_voltage3_raw