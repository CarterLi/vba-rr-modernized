import struct, sys, zlib

def read_ppm(path):
    data = open(path, 'rb').read()
    assert data[:2] == b'P6'
    fields, i = [], 2
    while len(fields) < 3:
        while data[i:i+1].isspace():
            i += 1
        if data[i:i+1] == b'#':
            while data[i:i+1] != b'\n':
                i += 1
            continue
        start = i
        while not data[i:i+1].isspace():
            i += 1
        fields.append(int(data[start:i]))
    i += 1
    w, h, _ = fields
    return w, h, data[i:i + w * h * 3]

def write_png(path, w, h, rgb, scale=1):
    if scale != 1:
        rows = []
        for y in range(h):
            row = rgb[y * w * 3:(y + 1) * w * 3]
            wide = b''.join(row[x * 3:x * 3 + 3] * scale for x in range(w))
            rows.extend([wide] * scale)
        rgb = b''.join(rows)
        w, h = w * scale, h * scale
    raw = b''.join(b'\x00' + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h))

    def chunk(tag, payload):
        return (struct.pack('>I', len(payload)) + tag + payload +
                struct.pack('>I', zlib.crc32(tag + payload) & 0xffffffff))

    png = (b'\x89PNG\r\n\x1a\n' +
           chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) +
           chunk(b'IDAT', zlib.compress(raw, 9)) +
           chunk(b'IEND', b''))
    open(path, 'wb').write(png)

if __name__ == '__main__':
    src, dst = sys.argv[1], sys.argv[2]
    scale = int(sys.argv[3]) if len(sys.argv) > 3 else 1
    w, h, rgb = read_ppm(src)
    write_png(dst, w, h, rgb, scale)
    print('%s -> %s (%dx%d)' % (src, dst, w * scale, h * scale))
