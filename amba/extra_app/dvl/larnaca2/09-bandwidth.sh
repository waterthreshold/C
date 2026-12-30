#!/bin/sh
server_ip="172.16.7.45"
ethtool -s eth0 advertise 0x20 #1000 baseT/Full
iperf3 -c $server_ip -i10 -t60 -b 1000M --logfile iperf-1000-1000.txt
iperf3 -c $server_ip -i10 -t60 -b 100M --logfile iperf-1000-100.txt
iperf3 -c $server_ip -i10 -t60 -b 10M --logfile iperf-1000-10.txt

ethtool -s eth0 advertise 0x08 #100 baseT/full
# iperf3 -c 192.168.0.100 -i10 -t60 -b 1000M --logfile iperf-1000-1000.txt
iperf3 -c $server_ip -i10 -t60 -b 100M --logfile iperf-100-100.txt
iperf3 -c $server_ip -i10 -t60 -b 10M --logfile iperf-100-10.txt
