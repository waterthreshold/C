#!/bin/sh
TARGET_IP=172.16.7.45
# echo "To shut down the network interface (eth0)"
# ifconfig eth0 down
# echo "To Bring up the network interface"
# ifconfig eth0 up

# ifconfig eth0 192.168.1.100 netmask 255.255.255.0

# ifconfig eth0

udhcpc -i eth0 -p /var/run/udhcpc1.pid -s /usr/share/udhcpc/default.script
ping -c 2 -w 10 ${TARGET_IP}
 
# [ $? -ne 0 ] && echo "Ping Failed!!" && exit 1
[ $? -eq 0 ] && echo "PASS" > /tmp/pipe1 || echo "FAIL" > /tmp/pipe1
# ssh -fy  root@localhost  "ls"