"""Deterministic, straight-alpha impact artwork; no external art dependencies."""
import math
from pathlib import Path
import struct
import sys
import zlib

SIDE = 64
COLORS = [(29, 23, 29), (61, 48, 37), (88, 47, 24), (34, 25, 31),
          (116, 29, 53), (100, 44, 80), (54, 81, 114), (65, 38, 93),
          (128, 22, 44), (116, 29, 53), (100, 44, 80), (54, 81, 114)]


def chunk(kind, data):
    return struct.pack('!I', len(data)) + kind + data + struct.pack('!I', zlib.crc32(kind + data))


def build(path):
    rows = bytearray()
    for y in range(SIDE * 3):
        rows.append(0)
        for x in range(SIDE * 4):
            tile = y // SIDE * 4 + x // SIDE
            u, v = ((x % SIDE + .5) / SIDE * 2 - 1, (y % SIDE + .5) / SIDE * 2 - 1)
            angle, radius = math.atan2(v, u), math.hypot(u, v)
            ripple = .07 * math.sin(9 * angle + tile) + .04 * math.sin(17 * angle - tile)
            limit = .69 + ripple
            if tile < 3:
                cracks = abs(math.sin(7 * angle + tile)) < .06 and radius < .86
                alpha = max(0., min(1., (limit - radius) * 11)) * .85
                if cracks:
                    alpha = max(alpha, .56)
            elif tile == 3:
                alpha = max(0., 1 - radius / (.87 + ripple)) ** 1.3 * .85
            else:
                alpha = max(0., min(1., (limit - radius) * 16)) * .82
                for drop in range(7):
                    a = drop * 2.399 + tile
                    d = math.hypot(u - .78 * math.cos(a), v - .78 * math.sin(a))
                    alpha = max(alpha, max(0., 1 - d / (.035 + .009 * (drop % 3))) * .72)
            rows.extend((*COLORS[tile], round(alpha * 255)))
    header = struct.pack('!2I5B', SIDE * 4, SIDE * 3, 8, 6, 0, 0, 0)
    Path(path).write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) +
                           chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b''))


if __name__ == '__main__':
    build(sys.argv[1])
