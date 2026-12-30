#!/bin/sh
cec_ir_control.sh ON

echo "Duty 100% for IR-A"
cec_ir_control.sh A 0

sleep 3

echo "[Duty 80% for IR-A]"
cec_ir_control.sh A 51