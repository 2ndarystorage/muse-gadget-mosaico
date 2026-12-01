#!/bin/zsh
cd -- "${0:A:h}"
/usr/bin/env python3 mosaico_google_tts_key.py --provider openai
echo
read -r '?Enterキーで閉じます。'
