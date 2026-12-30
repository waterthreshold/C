#!/bin/sh
modprobe gyro_bmi270_mc 
cat /proc/bosch_imu0/name
cat /proc/bosch_imu0/in_accel_x_raw
cat /proc/bosch_imu0/in_accel_y_raw
cat /proc/bosch_imu0/in_accel_z_raw
cat /proc/bosch_imu0/temperature