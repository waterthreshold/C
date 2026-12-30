#!/bin/sh
echo "Please interupt by control + C"
while true
do
echo 1 > /sys/class/leds/StatusLED/brightness

sleep 2
echo 0 > /sys/class/leds/StatusLED/brightness

sleep 2
done