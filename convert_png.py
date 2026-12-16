"""Convert saved WQV records into both candidate grayscale PNGs; Python 3 standard library only."""
import argparse
from pathlib import Path
import struct
import zlib

def chunk(kind, data):
    return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)

def png(record, low_first):
    if len(record) != 7229:
        raise ValueError('Expected exactly 7229 bytes')
    pixels = bytearray()
    for b in record[29:]:
        pair = (b & 15, b >> 4) if low_first else (b >> 4, b & 15)
        pixels.extend(255 - 17 * n for n in pair)
    rows = b''.join(b'\0' + pixels[i:i+120] for i in range(0, len(pixels), 120))
    return b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 120, 120, 8, 0, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b'')

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('captures', type=Path, help='Directory containing .wqv files')
    args = parser.parse_args()
    for file in sorted(args.captures.glob('*.wqv')):
        for order in ('low', 'high'):
            dest = file.with_name(file.stem + '_' + order + '.png')
            dest.write_bytes(png(file.read_bytes(), order == 'low'))
            print(dest)

if __name__ == '__main__':
    main()
