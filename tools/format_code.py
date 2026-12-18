#!/usr/bin/env python3
"""Apply/check the project's pinned C++ style without changing dependencies."""
import argparse
from pathlib import Path
import os
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    candidate = os.environ.get('CLANG_FORMAT') or shutil.which('clang-format')
    if not candidate:
        candidate = str(ROOT/'build/tools/clang-format/clang_format/data/bin/clang-format')
    if not Path(candidate).is_file():
        parser.error('clang-format18.1.8 is required; see Hook.md for development-tool setup')
    version = subprocess.check_output([candidate, '--version'], text=True)
    if '18.1.8' not in version:
        parser.error('use clang-format18.1.8 so local and hook results agree')
    files = sorted(p for name in ['sourceCode/services', 'sourceCode/support', 'sourceCode/tools', 'tests']
                   for p in (ROOT/name).rglob('*') if p.suffix in ('.h','.hpp','.cpp','.cc') and p.is_file())
    options = ['--dry-run','--Werror'] if args.check else ['-i']
    for start in range(0,len(files),32):
        subprocess.run([candidate,'--style=file',*options,*map(str,files[start:start+32])],check=True,cwd=ROOT)
    print(f'PASS C++ format {"check" if args.check else "apply"}: {len(files)} project files; dependencies excluded')


if __name__ == '__main__':
    main()
