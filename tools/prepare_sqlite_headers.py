#!/usr/bin/env python3
"""Provision an official SQLite header in the user-owned build cache.

System/user-provided sqlite3.h is accepted without replacing it. The fallback
archive is pinned; runtime libsqlite3 must be supplied by the host.
"""
import argparse
import hashlib
import io
from pathlib import Path
import urllib.request
import zipfile

URL = 'https://www.sqlite.org/2026/sqlite-amalgamation-3530100.zip'
ARCHIVE_SHA256 = '36ad6e7f38540a3b21a2ac36340833f0a9e426bc1c752751c3ba669466827eae'
HEADER_SHA256 = '16d6e2f265fb13ece42329da39a865d4c540045b444d16b4bf9f7e1a7e39408f'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--include', type=Path, required=True)
    args = parser.parse_args()
    target = args.include.resolve()/'sqlite3.h'
    cache = Path(__file__).resolve().parents[1]/'build/deps/sqlite/include/sqlite3.h'
    if target.is_file():
        if target == cache and hashlib.sha256(target.read_bytes()).hexdigest() != HEADER_SHA256:
            raise SystemExit('SQLite cache header checksum mismatch; preserve and inspect it before retrying')
        return
    if target != cache:
        raise SystemExit('sqlite3.h missing from SQLITE_INCLUDE; install host development headers or use default build cache')
    with urllib.request.urlopen(URL, timeout=25) as response:
        archive = response.read(16*1024*1024)
    if hashlib.sha256(archive).hexdigest() != ARCHIVE_SHA256:
        raise SystemExit('SQLite archive checksum mismatch')
    with zipfile.ZipFile(io.BytesIO(archive)) as bundle:
        names = [name for name in bundle.namelist() if name.endswith('/sqlite3.h')]
        if len(names) != 1:
            raise SystemExit('SQLite archive header layout mismatch')
        header = bundle.read(names[0])
    if hashlib.sha256(header).hexdigest() != HEADER_SHA256:
        raise SystemExit('SQLite header checksum mismatch')
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(header)
    (target.parent.parent/'provenance.txt').write_text(
        f'{URL}\narchive-sha256 {ARCHIVE_SHA256}\nheader-sha256 {HEADER_SHA256}\n')
    print('Prepared verified SQLite3.53.1 header; host runtime library unchanged')


if __name__ == '__main__':
    main()
