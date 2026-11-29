#!/usr/bin/env python3
"""Set every entry's DOS time and date in a zip/jar/apk to 2026-01-01 00:00, in place.
  python3 -I tools/zipnorm.py <file> ...
Only the time fields of each local header and central-directory record change, so the layout (stored
entries, alignment, order, compression) stays exactly what the tool that wrote it made, and the same input
gives the same bytes. An APK signed with v2+ must be normalized before signing."""
import struct
import sys

DOS_TIME, DOS_DATE = 0, ((2026 - 1980) << 9) | (1 << 5) | 1


def norm(path):
    with open(path, 'r+b') as f:
        data = f.read()
        eocd = data.rfind(b'PK\x05\x06', max(0, len(data) - 65557))
        if eocd < 0:
            sys.exit(f'{path}: not a zip')
        count, size, off = struct.unpack_from('<HII', data, eocd + 10)
        p = off
        for _ in range(count):
            if data[p:p + 4] != b'PK\x01\x02':
                sys.exit(f'{path}: bad central directory')
            nlen, xlen, clen = struct.unpack_from('<HHH', data, p + 28)
            local = struct.unpack_from('<I', data, p + 42)[0]
            f.seek(p + 12); f.write(struct.pack('<HH', DOS_TIME, DOS_DATE))
            if data[local:local + 4] != b'PK\x03\x04':
                sys.exit(f'{path}: bad local header')
            f.seek(local + 10); f.write(struct.pack('<HH', DOS_TIME, DOS_DATE))
            p += 46 + nlen + xlen + clen


for a in sys.argv[1:] or sys.exit(__doc__):
    norm(a)
