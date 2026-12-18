#!/usr/bin/env python3
"""Run the diagnostic chain including the separate local Diagnostic service."""
import subprocess
import sys
from run_diagnostic_v1 import main

if __name__ == '__main__':
    try:
        sys.exit(main(with_local=True, default_target='CURRENT_TCU'))
    except (RuntimeError, subprocess.TimeoutExpired) as error:
        print(f'Diagnostic V2: {error}', file=sys.stderr)
        sys.exit(1)
