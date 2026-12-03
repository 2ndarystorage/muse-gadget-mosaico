#!/bin/zsh
cd -- "${0:A:h}"
/usr/bin/env python3 mosaico_usb_setup.py
echo
read -r '?Enterキーで閉じます。'
