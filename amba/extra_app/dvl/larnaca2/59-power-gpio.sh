#!/bin/sh
POE_PIN=47
echo ${POE_PIN} > /sys/class/gpio/export
echo in > /sys/class/gpio/gpio${POE_PIN}/direction
cat /sys/class/gpio/gpio${POE_PIN}/value
RESULT=`cat /sys/class/gpio/gpio${POE_PIN}/value` 
[ $RESULT -eq 1 ] && echo "Successfully" || echo "failed" 