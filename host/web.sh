#!/usr/bin/env bash
# launcher เว็บ UI เรียกคิว
# ใช้:  ./web.sh                 (auto-detect port, http 8080)
#       ./web.sh /dev/cu.usbserial-10 9000
cd "$(dirname "$0")" || exit 1
exec python3 queue_server.py "$@"
