import hashlib
import pathlib
import sys

root = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(root / "utils/ESP-Iris/components/esp_iris/tools"))
from iris_gateway.system_update import load_system_update_bundle

build = root / "esp32/build"
bundle = load_system_update_bundle(build / "Muse-Gadget-Mosaico-v1.8.0.irisfw")
assert (bundle.chip_id, bundle.flash_size) == (0x20, 16 << 20)
table, app = bundle.components
assert (table.kind.name, table.target_offset) == ("PARTITION_TABLE", 0x8000)
assert (app.kind.name, app.target_offset) == ("APPLICATION", 0x210000)
assert app.data == (build / "muse-gadget.bin").read_bytes()
assert table.data == (build / "partition_table/partition-table.bin").read_bytes().ljust(4096, b"\xff")
assert hashlib.sha256(table.data.ljust(4096, b"\xff")).hexdigest() == bundle.target_layout_sha256
import struct
for pos in range(0, len(table.data)-31, 32):
    magic, kind, subtype, offset, size, label, flags = struct.unpack_from("<HBBII16sI", table.data, pos)
    if magic == 0x50AA and label.rstrip(b"\x00") == b"main_app":
        assert (kind, subtype, offset) == (0, 0x10, app.target_offset)
        assert len(app.data) <= size
        print(f"main_app @ {offset:#x}: {len(app.data)} bytes / {size} bytes")
        break
else:
    raise ValueError("main_app missing")
print("Verified both bundle components, flash size, chip ID and target partition.")
