#!/bin/sh
TEST_STRING="LEFKOSIA-EEPROM"
WC_PIN=63
TEST_STRING_BYTE_COUNT=`echo "$TEST_STRING" | wc -c`
ORIG_TEXT=`head -c ${TEST_STRING_BYTE_COUNT} /sys/bus/i2c/devices/2-0054/eeprom`
if [ "${ORIG_TEXT}" == "${TEST_STRING}" ]; then
	TEST_STRING="AAAAAAAA"
	#TEST_STRING_BYTE_COUNT=`echo "$TEST_STRING" | wc -c`
fi
head -c $TEST_STRING_BYTE_COUNT /sys/bus/i2c/devices/2-0054/eeprom
[ -d "/sys/class/gpio/gpio${WC_PIN}" ] && echo ${WC_PIN} > /sys/class/gpio/unexport

[ ! -d "/sys/class/gpio/gpio${WC_PIN}" ] && echo ${WC_PIN} > /sys/class/gpio/export # write protect on
echo out > /sys/class/gpio/gpio${WC_PIN}/direction
echo 1 > /sys/class/gpio/gpio${WC_PIN}/value
cat /sys/class/gpio/gpio${WC_PIN}/value
sleep 1
echo ${TEST_STRING} | tee /sys/bus/i2c/devices/2-0054/eeprom
RESULT=`head -c $TEST_STRING_BYTE_COUNT /sys/bus/i2c/devices/2-0054/eeprom`
echo "original string=${ORIG_TEXT}, Result=$RESULT"
if [ "$ORIG_TEXT" == "$RESULT" ];
then 
	echo "$0 Successfully !!"
else
	echo "$0 Failed !!"
fi

TEST_STRING="LEFKOSIA-EEPROM"
ORIG_TEXT=`head -c ${TEST_STRING_BYTE_COUNT} /sys/bus/i2c/devices/2-0054/eeprom`
if [ "${ORIG_TEXT}" == "${TEST_STRING}" ]; then
	TEST_STRING="AAAAAAAA"
	TEST_STRING_BYTE_COUNT=`echo "$TEST_STRING" | wc -c`
fi
# amba_debug -g 63 -d 0 # write protect off
echo 0 > /sys/class/gpio/gpio${WC_PIN}/value
sleep 1
cat /sys/class/gpio/gpio${WC_PIN}/value
echo ${TEST_STRING} | tee /sys/bus/i2c/devices/2-0054/eeprom
RESULT=`head -c $TEST_STRING_BYTE_COUNT /sys/bus/i2c/devices/2-0054/eeprom`
echo "Result : ${RESULT} TEST_STRING=${TEST_STRING}"
head -c $TEST_STRING_BYTE_COUNT /sys/bus/i2c/devices/2-0054/eeprom
if [ "$TEST_STRING" == "$RESULT" ];
then 
	echo "$0 Successfully !!"
else
	echo "$0 Failed !!"
fi