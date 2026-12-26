#!/usr/bin/env python3
"""Prepare pinned dependencies and external configuration for the Spotpear port."""
import argparse
import hashlib
import json
import os
import re
import tempfile
from pathlib import Path

from prepare_peer import prepare
from prepare_voice import load_wifi, write_secrets


def remote_header(private, cert=None, key=None, token=None):
    enabled = cert is not None
    digest = hashlib.sha256(token.encode("ascii")).digest() if enabled else bytes(32)
    text = ("#pragma once\n#include <cstdint>\n"
            f"static constexpr bool SPOTPEAR_REMOTE_ENABLED = {'true' if enabled else 'false'};\n"
            f"static constexpr char SPOTPEAR_REMOTE_CERT[] = {json.dumps(cert or '')};\n"
            f"static constexpr char SPOTPEAR_REMOTE_KEY[] = {json.dumps(key or '')};\n"
            "static constexpr uint8_t SPOTPEAR_REMOTE_DIGEST[32] = {"
            + ", ".join(str(b) for b in digest) + "};\n")
    # Replace atomically; NamedTemporaryFile is created with 0600.
    with tempfile.NamedTemporaryFile(mode="w", dir=private, delete=False) as f:
        f.write(text)
        temp = Path(f.name)
    temp.replace(private / "spotpear_remote_secrets.h")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", type=Path, default=Path.home() / ".cache/spotpear-os2")
    parser.add_argument("--offline", action="store_true", help="Build with empty credentials; networking stays off")
    parser.add_argument("--key-file", type=Path)
    parser.add_argument("--wifi-file", type=Path)
    parser.add_argument("--remote-cert", type=Path)
    parser.add_argument("--remote-key", type=Path)
    parser.add_argument("--remote-token", type=Path)
    args = parser.parse_args()
    remote_paths = (args.remote_cert, args.remote_key, args.remote_token)
    remote = all(remote_paths)
    if any(remote_paths) and not remote:
        parser.error("remote diagnostics requires certificate, key and token files together")
    cert = remote_key = token = None
    if remote:
        if args.offline:
            parser.error("--offline does not accept remote credentials")
        cert, remote_key, token = (p.read_text().strip() for p in remote_paths)
        cert += "\n"
        remote_key += "\n"
        if "-----BEGIN CERTIFICATE-----" not in cert or "PRIVATE KEY-----" not in remote_key:
            parser.error("remote certificate and key must be PEM")
        if not re.fullmatch(r"[0-9a-f]{64}", token):
            parser.error("remote token must be 64 lowercase hex characters")
    if args.offline:
        if args.key_file or args.wifi_file:
            parser.error("--offline does not accept credentials")
        # The shared Wi-Fi component requires at least one compile-time row.
        # An empty SSID and key keep main() from initializing it at runtime.
        key, profiles = "", [{"ssid": "", "password": ""}]
    else:
        # A diagnostics-only build must not silently consume an environment API key.
        key = args.key_file.read_text().strip() if args.key_file else "" if remote else os.environ.get("OPENAI_API_KEY", "")
        if (not key and not remote) or not args.wifi_file:
            parser.error("provide --key-file (or OPENAI_API_KEY) and --wifi-file, or --offline")
        try:
            profiles = load_wifi(args.wifi_file)
        except ValueError as exc:
            parser.error(str(exc))
        if not profiles:
            parser.error("at least one Wi-Fi profile is required")
    args.cache.mkdir(parents=True, exist_ok=True, mode=0o700)
    args.cache.chmod(0o700)
    write_secrets(args.cache / "private", key, profiles)
    remote_header(args.cache / "private", cert, remote_key, token)
    prepare(args.cache / "vendor/peer")
    print(f"Prepared Spotpear files in {args.cache} (credentials not printed)")


if __name__ == "__main__":
    main()
