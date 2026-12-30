#!/bin/sh
# ./upgradeCecFW.sh /sdcard/mmcblk1p1/Larnaca2_larnaca2_main_33db3297f_smt_20260204.1029_260414_164056_backup.bin &
# GLOBALPROCESS=0
# get_progress () {
	
# }
echo "FW upgrade ...."
while true; do
	echo -ne "\r/\r"
    sleep 0.1
	echo -ne "\r-\r"
    sleep 0.1
    echo -ne "\\"
     sleep 0.1
	
	MAX_PROCESS=`cat /tmp/progress`
	
	if [ ${MAX_PROCESS} -eq 100 ]; then
		GLOBALPROCESS=100
	elif [ "${GLOBALPROCESS}" -lt "${MAX_PROCESS}" ]; then 
		GLOBALPROCESS="$(( GLOBALPROCESS + 1 ))"
	fi
	# echo ${GLOBALPROCESS}
	echo -ne "  ........ ${GLOBALPROCESS}%"
	[ $GLOBALPROCESS -ge  100 ] && echo -ne " \n done" && exit
	sleep 0.1
done