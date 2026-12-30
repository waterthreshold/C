#!/bin/sh

echo "DUMP GPIO"
lsgpio | tee gpio_dump
[ -d "/sys/kernel/debug" ] &&  mount -t debugfs none /sys/kernel/debug
cat /sys/kernel/debug/gpio | tee -a gpio_dump