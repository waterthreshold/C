#!/bin/sh
# MAC define S=5, N=2, h=4, m=3, o=00
# shmoo as head charater
# 54:30:0 
# and all reseved digit for future used
# 54:30:00:00:00
# let latest charater as soc type (SS, NN, FF) for exmaple 
# 54:30:00:55:00:XX lastest digit was 55 means SS pcs
# 54:30:00:22:00:XX  lastest digit was 22 means NN pcs
# 54:30:00:FF:00:XX lastest digit was FF means FF pcs
[ $# -ne 2 ] && echo "two paprmater reuquire <SOC_TYPE> <id(integer)>" && exit 1
SOC_TYPE=`echo "${1}" | tr abcdefghijklmnopqrstuvwxyz ABCDEFGHIJKLMNOPQRSTUVWXYZ`
[ `echo "${SOC_TYPE}" | grep -iE "^[fns]{2}$" | wc -c` -eq 0 ] && exit 1
# echo ${SOC_TYPE}
echo "$2" | grep -qE "^[0-9]{1,3}$"
[ $? -ne 0 ] && echo "second parmater not integer" && exit 1 
NUM=$2
if [ "${SOC_TYPE}" = "SS" ]; then 
upgrade_partition  -e /dev/mmcblk0p6 -E -i 0 --mac "54:30:00:55:00:`printf %02x $NUM`"
# 54:30:00:00:00:55 (SS)
elif [ "${SOC_TYPE}" = "NN" ]; then 
upgrade_partition  -e /dev/mmcblk0p6 -E -i 0 --mac "54:30:00:22:00:`printf %02x $NUM`"
# 54:30:00:00:00:22 (NN)
elif [ "${SOC_TYPE}" = "FF" ]; then 
upgrade_partition  -e /dev/mmcblk0p6 -E -i 0 --mac "54:30:00:ff:00:`printf %02x $NUM`"
# 54:30:00:00:00:ff (FF)
else
	echo "Something getting wrong!! you shold not see this msg"
fi
ret=$? 
[ $ret -eq 0 ] && upgrade_partition -e /dev/mmcblk0p6 --show_env
SHMOO_HOSTNAME="${SOC_TYPE}-${NUM}"
echo "hostname: ${SHMOO_HOSTNAME}"
hostnamectl set-hostname "${SHMOO_HOSTNAME}"
