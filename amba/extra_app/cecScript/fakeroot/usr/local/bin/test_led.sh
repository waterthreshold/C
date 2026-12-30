#!/bin/sh
blink_REDLED(){
	trap "exit 0" TERM INT
	while [ 1 ];
	do
		echo 1  > /sys/class/leds/PowerLED/brightness
		sleep 0.5
		echo 0 > /sys/class/leds/PowerLED/brightness
		sleep 0.5
		[ $LED_STOP -eq 1 ] && exit
	done 
}
LED_STOP=0
blink_REDLED &
PROCESSID=$!
echo $PROCESSID
count=0
while [ 1 ]; do
	count=$(( count + 1 ))
	if [ $count -eq 11 ]; then
        kill $PROCESSID   # sends SIGTERM (default)
        wait $PROCESSID 2>/dev/null
        echo "Stopped cleanly"
        break
    fi
	sleep 1 
done 