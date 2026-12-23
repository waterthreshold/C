#!/bin/sh
lockfile="/tmp/cec_fw_info.pid"
trap 'cleanup'  INT TERM 
cleanup(){
	rm $lockfile
	printf "\nCleaning up before exit...\n"
	exit 1
}
ROOTPATH="${1:-/root}"
SLEEPTIME=${2:-60}

# lockfile="/tmp/cec_fw_info.lock"
# exec 9>"$lockfile"
# flock -n 9 || { echo "Already running"; exit 1; }
[ -e ${lockfile} ] && { echo "Already running"; exit 1; }
echo $$ >  ${lockfile}
MEMORYCSV="memory-%02d.csv"
CPULOADINGCSV="cpuloading-%02d.csv"
VPLOADINGCSV="vploading-%02d.csv"
TEMPCSV="temprature-%02d.csv"

for idx in 0 1 2 3; do
    case "$idx" in
        0) fmt="$MEMORYCSV" ;;
        1) fmt="$CPULOADINGCSV" ;;
        2) fmt="$VPLOADINGCSV" ;;
        3) fmt="$TEMPCSV" ;;
    esac

    for i in $(seq 0 50); do
        filepath=$(printf "%s/${fmt}" "$ROOTPATH" "$i")
        if [ ! -e "$filepath" ]; then
			case "$idx" in
			0) MEMORYCSVPATH="$filepath" ;;
			1) CPULOADINGCSVPATH="$filepath" ;;
			2) VPLOADINGCSVPATH="$filepath" ;;
			3) TEMPCSVPATH="$filepath" ;;
			esac
            break
        fi
    done
done

if [ -t 1 ]; then
    GREEN='\033[1;32m'
    RED='\033[1;31m'
    BOLD='\033[1m'
    RESET='\033[0m'
else
    GREEN=''
    RED=''
    BOLD=''
    RESET=''
fi
for var in MEMORYCSVPATH CPULOADINGCSVPATH VPLOADINGCSVPATH TEMPCSVPATH; do
    eval "val=\${$var-}"
	 if [ -n "$val" ]; then
		printf "%b%s%b is set: %b%s%b\n" "$BOLD" "$var" "$RESET" "$GREEN" "$val" "$RESET"
	else
		printf "%b%s%b is %bmissing or empty%b\n" "$BOLD" "$var" "$RESET" "$RED" "$RESET"
	fi
done
printf "%b%s%b is set: %b%s%b\n" "$BOLD" "SLEEPTIME" "$RESET" "$GREEN" "$SLEEPTIME" "$RESET"
touch $MEMORYCSVPATH
touch $CPULOADINGCSVPATH
touch $VPLOADINGCSVPATH
touch $TEMPCSVPATH

if [ -r /etc/fw_version ]; then
    echo "version: $(cat /etc/fw_version)"
else
    echo "version: unknown (/etc/fw_version not readable)"
fi
date
echo -e "\n\n"

while [ 1 ];
do
TEMP=`cat /sys/class/hwmon/hwmon0/temp1_input`
echo "Temprature: $((TEMP / 1000)) degree"
echo -n "$((TEMP / 1000))," >> $TEMPCSVPATH

line=`top -n 1 -b | grep -m 1  CPU:`
usr=$(echo "$line" | sed -n 's/.* \([0-9.]*\)% usr.*/\1/p')
sys=$(echo "$line" | sed -n 's/.* \([0-9.]*\)% sys.*/\1/p')
CPU_LOADING=`echo ${usr} + ${sys} | bc` 
echo "CPU: ${CPU_LOADING} %"
echo -n "${CPU_LOADING}," >> $CPULOADINGCSVPATH

MEMUSAGE=$(awk '
    /^MemTotal:/     { total = $2 }
    /^MemFree:/      { free  = $2 }
    /^MemAvailable:/ { avail = $2 }
    END {
        usable = (avail > 0) ? avail : free
        if (total > 0) {
            printf "%.2f", ((total - usable) / total) * 100
        } else {
            print "0.00"
        }
    }
' /proc/meminfo)
echo -n "${MEMUSAGE}," >> ${MEMORYCSVPATH}
echo "memory usage: ${MEMUSAGE}%"


VP_IDLE=$(cavalry_top -b -n 1 -c 1 | grep "VP IDLE" | sed -E 's/.* ([0-9]+\.[0-9]+)%.*/\1/')
VP_USAGE=$(echo "100 - ${VP_IDLE}" | bc) 
VP_USAGE=`printf %.1f ${VP_USAGE}`
echo "VP loading: ${VP_USAGE}%"
echo -n "${VP_USAGE}," >> ${VPLOADINGCSVPATH}

echo "uptime: `uptime | cut -d, -f 1`"
echo -e "\n\n"
sleep ${SLEEPTIME}

done