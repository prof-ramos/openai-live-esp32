# SPDX-License-Identifier: Apache-2.0
import struct
import sys
import tempfile
import unittest
import zlib
from pathlib import Path
from unittest.mock import patch, MagicMock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import spotpear_diagnostics as diag


class DiagnosticClientTests(unittest.TestCase):
    def test_certificate_mismatch_never_sends_token(self):
        with tempfile.TemporaryDirectory() as tmp:
            cert = Path(tmp) / 'cert'; cert.write_text('fixture')
            with patch.object(diag.ssl, 'PEM_cert_to_DER_cert', return_value=b'expected'), \
                 patch.object(diag.ssl, 'create_default_context') as ctx, \
                 patch.object(diag.http.client, 'HTTPSConnection') as connection:
                ctx.return_value.verify_mode = diag.ssl.CERT_REQUIRED
                conn = connection.return_value
                conn.sock.getpeercert.return_value = b'wrong'
                with self.assertRaises(diag.ssl.SSLError):
                    diag.fetch('fixture.invalid', 8443, cert, 'a' * 64)
                conn.request.assert_not_called()
                conn.close.assert_called_once()

    def test_peer_pin_and_size_limit(self):
        with tempfile.TemporaryDirectory() as tmp:
            cert = Path(tmp) / 'cert'; cert.write_text('fixture')
            with patch.object(diag.ssl, 'PEM_cert_to_DER_cert', return_value=b'expected'), \
                 patch.object(diag.ssl, 'create_default_context') as ctx, \
                 patch.object(diag.http.client, 'HTTPSConnection') as connection:
                ctx.return_value.verify_mode = diag.ssl.CERT_REQUIRED
                conn = connection.return_value
                conn.sock.getpeercert.return_value = b'expected'
                res = MagicMock(status=200)
                res.read.return_value = b'x' * 4097
                conn.getresponse.return_value = res
                with self.assertRaises(RuntimeError):
                    diag.fetch('fixture.invalid', 8443, cert, 'a' * 64)
                conn.request.assert_called_once_with('GET', '/v1/status', headers={'X-Spotpear-Diagnostic':'a' * 64})

    def test_png_red_green_blue_pixels(self):
        data = b'\x00\xf8\xe0\x07\x1f\x00' + b'\0' * (diag.FRAME_BYTES - 6)
        png = diag.png_from_rgb565(data)
        self.assertEqual(png[:8], b'\x89PNG\r\n\x1a\n')
        off = 8
        while off < len(png):
            n = struct.unpack('>I', png[off:off+4])[0]
            if png[off+4:off+8] == b'IDAT':
                raw = zlib.decompress(png[off+8:off+8+n]); break
            off += n + 12
        self.assertEqual(raw[:10], bytes([0, 255,0,0, 0,255,0, 0,0,255]))
        with self.assertRaises(ValueError): diag.png_from_rgb565(b'bad')
