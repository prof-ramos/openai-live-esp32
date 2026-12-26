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
