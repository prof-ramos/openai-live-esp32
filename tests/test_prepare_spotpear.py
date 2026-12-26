# SPDX-License-Identifier: Apache-2.0
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import prepare_spotpear


class OfflinePreparationTests(unittest.TestCase):
    def test_offline_ignores_environment_secret_and_creates_empty_profile(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            with patch.dict(os.environ, {"OPENAI_API_KEY": "synthetic-not-a-real-key"}), \
                 patch.object(sys, "argv", ["prepare_spotpear", "--offline", "--cache", tmp]), \
                 patch.object(prepare_spotpear, "prepare") as prepare:
                prepare_spotpear.main()
            header = (root / "private/live_voice_secrets.h").read_text()
            self.assertIn('LIVE_API_KEY[] = ""', header)
            self.assertNotIn("synthetic-not-a-real-key", header)
            self.assertIn('{"", ""}', header)
            self.assertIn('LIVE_WIFI_PROFILE_COUNT = 1;', header)
            self.assertEqual((root / 'private/live_voice_secrets.h').stat().st_mode & 0o777, 0o600)
            prepare.assert_called_once_with(root / "vendor/peer")

    def test_offline_refuses_credential_paths(self):
        with patch.object(sys, "argv", ["prepare_spotpear", "--offline", "--key-file", "/does/not/exist"]), \
             patch.object(prepare_spotpear, "prepare") as prepare:
            with self.assertRaises(SystemExit):
                prepare_spotpear.main()
            prepare.assert_not_called()

    def test_remote_diagnostics_without_live_credential(self):
        import hashlib
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'cert').write_text('-----BEGIN CERTIFICATE-----\nfixture\n-----END CERTIFICATE-----\n')
            (root / 'key').write_text('-----BEGIN PRIVATE KEY-----\nfixture\n-----END PRIVATE KEY-----\n')
            (root / 'token').write_text('ab' * 32)
            (root / 'wifi').write_text('{"ssid":"test-net","password":"testpass"}')
            args = ['prepare_spotpear', '--cache', tmp, '--wifi-file', str(root / 'wifi'),
                    '--remote-cert', str(root / 'cert'), '--remote-key', str(root / 'key'),
                    '--remote-token', str(root / 'token')]
            with patch.dict(os.environ, {'OPENAI_API_KEY':'synthetic-ignored'}), \
                 patch.object(sys, 'argv', args), patch.object(prepare_spotpear, 'prepare'):
                prepare_spotpear.main()
            voice = (root / 'private/live_voice_secrets.h').read_text()
            remote = root / 'private/spotpear_remote_secrets.h'
            header = remote.read_text()
            self.assertIn('LIVE_API_KEY[] = ""', voice)
            self.assertIn('SPOTPEAR_REMOTE_ENABLED = true', header)
            self.assertNotIn('ab' * 32, header)
            digest = hashlib.sha256(('ab' * 32).encode()).digest()
            self.assertIn(', '.join(str(b) for b in digest), header)
            self.assertEqual(remote.stat().st_mode & 0o777, 0o600)
