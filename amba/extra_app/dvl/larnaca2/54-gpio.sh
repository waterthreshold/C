#!/bin/sh
OUT_PIN=121
IN_PIN=137
toggle_bit(){
val=`cat /sys/class/gpio/gpio${OUT_PIN}/value`
python -c "print(${val}^1)"
}

#echo "1. Export DO, and DI"
[ ! -d "/sys/class/gpio/gpio${IN_PIN}" ] && echo ${IN_PIN} > /sys/class/gpio/export
[ ! -d "/sys/class/gpio/gpio${OUT_PIN}" ] && echo ${OUT_PIN} > /sys/class/gpio/export

#echo "2. Initialize DO, and DI"
echo out > /sys/class/gpio/gpio${OUT_PIN}/direction
echo in > /sys/class/gpio/gpio${IN_PIN}/direction

#echo "3. control DO, read DO to HIGH:"
ORIG_RESULT=`cat /sys/class/gpio/gpio${IN_PIN}/value`
echo "`toggle_bit`" >  /sys/class/gpio/gpio${OUT_PIN}/value
sleep 1 # For timing issue 
RESULT=`cat /sys/class/gpio/gpio${IN_PIN}/value`
[ $RESULT  -ne ${ORIG_RESULT} ] && echo "$ORIG_RESULT turn to ${RESULT} successfully" ||  echo "$ORIG_RESULT turn to ${RESULT} failed"
 
 

 

#echo "3. control DO, read DO to LOW:"
ORIG_RESULT=`cat /sys/class/gpio/gpio${IN_PIN}/value`
echo "`toggle_bit`" >  /sys/class/gpio/gpio${OUT_PIN}/value
RESULT=`cat /sys/class/gpio/gpio${IN_PIN}/value`
[ $RESULT -ne ${ORIG_RESULT} ] && echo "$ORIG_RESULT turn to ${RESULT} successfully" && exit 0

echo "failed"
