#!/bin/sh

APP="/home/pi/smartlight/build/smartlight-dashboard"

# Mỗi tài khoản chỉ giữ một cửa sổ dashboard.
pkill -f "^${APP}$" 2>/dev/null || true
sleep 1

if [ "$(id -un)" = "admin" ] && [ -d /var/lib/smartlight ]; then
  cd /var/lib/smartlight || exit 1
else
  cd /home/pi/smartlight || exit 1
fi

exec env QT_QUICK_BACKEND=software "$APP"
