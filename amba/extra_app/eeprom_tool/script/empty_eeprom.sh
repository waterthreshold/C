#!/bin/sh
get_eeprom_wcn_pin(){
	rtn=$(lsgpio | grep -i "IdEEPROM-WCn" |  awk '{print $2}' | tr -d ':' )
	[ -n "$rtn" ] && echo $rtn || exit 1
}
create_eeprom_target(){
	BUS_I2C=2
	ADDRESS_I2C=54
	RET=/sys/bus/i2c/devices/`printf %d-%04d ${BUS_I2C} ${ADDRESS_I2C}`
	echo $RET
}
get_eeprom_size (){
	file=$1
	first3=$(head -c 3 "$file")

	if [ "$first3" = "m24" ]; then
		rest=$(tail -c +4 "$file")
		# echo "Remaining: '$rest'"
		echo $(( rest * 1024 / 8 ))
	else
		exit 1
	fi
}

WCN_PIN=`get_eeprom_wcn_pin`
TARGET=`create_eeprom_target`
eeprom_size=`get_eeprom_size ${TARGET}/name`

amba_debug -g ${WCN_PIN} -d 0
sleep 1
dd  if=/dev/zero of=${TARGET}/eeprom  bs=1 count=${eeprom_size} conv=notrunc
amba_debug -g ${WCN_PIN} -d 1