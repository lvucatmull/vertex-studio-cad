"""Pack 32-bit RGBA PNG frames in the Windows Vista+ ICO container."""
import pathlib
import struct
import sys

root = pathlib.Path(sys.argv[1])
sizes = [16, 24, 32, 48, 64, 128, 256]
frames = [(size, (root / f'keyflow-{size}.png').read_bytes()) for size in sizes]
offset = 6 + 16 * len(frames)
entries = []
for size, data in frames:
    assert data[:8] == b'\x89PNG\r\n\x1a\n'
    assert struct.unpack('>II', data[16:24]) == (size, size)
    assert data[24:26] == bytes([8, 6]), 'Require 8-bit RGBA PNG'
    entries.append(struct.pack('<BBBBHHII', size % 256, size % 256, 0, 0, 1, 32, len(data), offset))
    offset += len(data)
(root / 'Animation Studio Original.ico').write_bytes(
    struct.pack('<HHH', 0, 1, len(frames)) + b''.join(entries) + b''.join(data for _, data in frames))
