#!/bin/sh
# i2cset -y 1 0x21 0x03 0xf8
# i2cset -f -y 1 0x21 0x01 0x07
# i2cset -f -y 1 0x21 0x01 0x00
GPIO_START=504
GPIO_END=511
for i in `seq ${GPIO_START} ${GPIO_END}`
do
echo "GPIO-$i...."
amba_debug -g $i
echo
done