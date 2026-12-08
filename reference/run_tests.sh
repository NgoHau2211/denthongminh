#!/usr/bin/env bash
set -e

# Chuyển vào thư mục chứa script
cd "$(dirname "$0")"

echo "========================================================="
echo "   TIEN HANH BIEN DICH VA CHAY UNITY TEST CHO ESP32      "
echo "========================================================="

make clean
make test

echo ""
echo "========================================================="
echo "   [SUCCESS] TAT CA TEST CASE DA VUOT QUA THANH CONG!    "
echo "========================================================="
