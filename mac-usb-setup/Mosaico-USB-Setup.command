#!/bin/zsh
cd -- "${0:A:h}" || exit 1
setup_python=''
for candidate in /opt/homebrew/bin/python3 /usr/local/bin/python3 python3 /usr/bin/python3; do
  if command -v "$candidate" >/dev/null 2>&1 && "$candidate" -c 'import sys;sys.exit(0 if sys.version_info >= (3,9) else 1)' >/dev/null 2>&1; then
    setup_python="$candidate"
    break
  fi
done
if [[ -n "$setup_python" ]]; then
  "$setup_python" mosaico_usb_setup.py "$@"
else
  echo 'Python 3.9以降が必要です。https://www.python.org/downloads/macos/ からインストールしてください。'
  echo '使い方は同じフォルダの「Getting-Started.md」を参照してください。'
fi
echo
read -r '?Enterキーで閉じます。'
