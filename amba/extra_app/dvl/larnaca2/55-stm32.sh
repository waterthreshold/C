#!/bin/sh
# echo "MCU-BOOT (GPIO105) pulls high"
# amba_debug -g 55 -d 1 
# echo "MCU-RST(GPIO14) pulls low"
# amba_debug -g 51 -d 0 

# sleep 1 
# echo "MCU-RST(GPIO14) pulls high"
# amba_debug -g 51 -d 1
# stm32flash /dev/ttyS3


# echo "MCU-BOOT (GPIO105) pulls high"
# amba_debug -g 56 -d 1 
# echo "MCU-RST(GPIO14) pulls low"
# amba_debug -g 52 -d 0 

# sleep 1 
# echo "MCU-RST(GPIO14) pulls high"
# amba_debug -g 52 -d 1
# stm32flash /dev/ttyS4

cec_stm32.py --cameraid A -v
cec_stm32.py --cameraid B -v
cec_stm32.py --cameraid C -v
cec_stm32.py --cameraid D -v