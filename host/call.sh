#!/usr/bin/env bash
# launcher สั้นๆ สำหรับเครื่องเรียกคิว
# ใช้:  ./call.sh            (auto-detect port)
#       ./call.sh /dev/cu.usbserial-10
cd "$(dirname "$0")" || exit 1
exec python3 call_queue.py "$@"
