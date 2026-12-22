"""Shared identity checks for the public USB setup application."""
from pathlib import Path
DEVICE_ID = None  # Detect the user's device; never pin the author's device.
DEFAULT_TOOLS = Path(__file__).resolve().parent

def check_device(identity):
    if identity.get('board_id') != 'esp-mosaico' or not identity.get('endpoint','').startswith('usb:'):
        raise RuntimeError('USB接続のESP-Mosaicoを確認できませんでした。')
    if identity.get('firmware_mode') != 'normal' or identity.get('project_name') != 'muse-gadget':
        raise RuntimeError('本体を通常起動してください。AIボタンを押さずに電源を入れ、キャラクター画面で接続します。')
