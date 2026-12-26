#!/usr/bin/env python3
"""Read status or the last logical display frame from a paired Spotpear OS 2.0."""
import argparse
import http.client
import json
import re
import ssl
import struct
import zlib
from pathlib import Path


FRAME_BYTES = 240 * 240 * 2


def fetch(host, port, certificate, token, screen=False):
    if not re.fullmatch(r'[0-9a-f]{64}', token):
        raise ValueError('invalid diagnostic token file')
    pem = certificate.read_text()
    expected = ssl.PEM_cert_to_DER_cert(pem)
    context = ssl.create_default_context(cafile=str(certificate))
    # The exact leaf certificate is the device identity, even when DHCP changes
    # its address. Chain validation remains on; compare the pin before sending.
    context.check_hostname = False
    if context.verify_mode != ssl.CERT_REQUIRED:
        raise RuntimeError('certificate validation must be enabled')
    conn = http.client.HTTPSConnection(host, port, timeout=8, context=context)
    try:
        conn.connect()
        if conn.sock.getpeercert(binary_form=True) != expected:
            raise ssl.SSLError('paired device certificate mismatch')
        conn.request('GET', '/v1/screen' if screen else '/v1/status', headers={
            'X-Spotpear-Diagnostic': token,
        })
        res = conn.getresponse()
        if res.status != 200:
            raise RuntimeError(f'diagnostic returned HTTP {res.status}')
        cap = FRAME_BYTES if screen else 4096
        data = res.read(cap + 1)
        if len(data) > cap:
            raise RuntimeError('diagnostic response exceeded expected size')
        if screen and (len(data) != FRAME_BYTES or res.getheader('X-Spotpear-Frame-Format') != 'rgb565le;240x240'):
            raise RuntimeError('unexpected frame format')
        return data
    finally:
        conn.close()


def png_from_rgb565(data):
    if len(data) != FRAME_BYTES:
        raise ValueError('invalid frame length')
    rows = bytearray()
    for y in range(240):
        rows.append(0) # no PNG row filter
        for x in range(240):
            at = 2 * (y * 240 + x)
            pixel = data[at] | (data[at + 1] << 8)
            r, g, b = (pixel >> 11) & 31, (pixel >> 5) & 63, pixel & 31
            rows.extend(((r * 255 + 15) // 31, (g * 255 + 31) // 63, (b * 255 + 15) // 31))
    def chunk(name, payload):
        return struct.pack('>I', len(payload)) + name + payload + struct.pack('>I', zlib.crc32(name + payload) & 0xffffffff)
    return b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 240, 240, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b'')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('host')
    parser.add_argument('--port', type=int, default=8443)
    parser.add_argument('--cert', type=Path, required=True)
    parser.add_argument('--token-file', type=Path, required=True)
    parser.add_argument('--screen', type=Path, help='save last logical UI frame as PNG')
    args = parser.parse_args()
    data = fetch(args.host, args.port, args.cert, args.token_file.read_text().strip(), bool(args.screen))
    if args.screen:
        args.screen.write_bytes(png_from_rgb565(data))
        print(args.screen)
    else:
        print(json.dumps(json.loads(data), ensure_ascii=False, indent=2))


if __name__ == '__main__':
    main()
