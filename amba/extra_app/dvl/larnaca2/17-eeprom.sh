#!/bin/sh
WC_PIN=63
[ ! -d "/sys/class/gpio/gpio${WC_PIN}" ] && echo 63 > /sys/class/gpio/export
echo out > /sys/class/gpio/gpio${WC_PIN}/direction
echo 1 > /sys/class/gpio/gpio${WC_PIN}/value
result=`cat /sys/class/gpio/gpio${WC_PIN}/value`
[ $result -eq 1 ] && echo "Item 17. successfully" || echo "Item 17 failed"