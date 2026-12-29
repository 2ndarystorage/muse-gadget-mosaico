"""Pack independently decodable indexed images without changing palette or pixels."""
import argparse
from pathlib import Path
import struct
import zlib


def pack(raw, record_size):
    if record_size < 1 or not raw or len(raw) % record_size:
        raise ValueError("Expected whole, equal-size indexed image records")
    records = [
        zlib.compress(raw[start:start + record_size], level=9)
        for start in range(0, len(raw), record_size)
    ]
    offsets = [4 * (len(records) + 2)]
    for record in records:
        offsets.append(offsets[-1] + len(record))
    return struct.pack(f"<{len(offsets) + 1}I", len(records), *offsets) + b"".join(records)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("record_size", type=int)
    args = parser.parse_args()
    args.output.write_bytes(pack(args.source.read_bytes(), args.record_size))
