"""Convierte una fuente .woff (v1) en .ttf. Uso: python woff2ttf.py entrada.woff salida.ttf"""
import struct, sys, zlib

def convert(src, dst):
    data = open(src, 'rb').read()
    sig, flavor, length, num, _, _, _, _, _, _, _, _, _ = struct.unpack('>4sIIHHIHHIIIII', data[:44])
    assert sig == b'wOFF', 'no es WOFF 1.0'
    tables = []
    for i in range(num):
        tag, off, clen, olen, csum = struct.unpack('>4sIIII', data[44 + i * 20: 64 + i * 20])
        raw = data[off:off + clen]
        tables.append((tag, csum, raw if clen == olen else zlib.decompress(raw)))
    # cabecera sfnt
    es = max(i for i in range(16) if 2 ** i <= num)
    out = bytearray(struct.pack('>IHHHH', flavor, num, 2 ** es * 16, es, num * 16 - 2 ** es * 16))
    offset = 12 + 16 * num
    body = bytearray()
    for tag, csum, t in tables:
        out += struct.pack('>4sIII', tag, csum, offset + len(body), len(t))
        body += t + b'\0' * ((4 - len(t) % 4) % 4)
    open(dst, 'wb').write(out + body)

convert(sys.argv[1], sys.argv[2])
