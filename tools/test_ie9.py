"""Run the shared loopback harness with IE9-specific standards-mode fixtures."""
from pathlib import Path
import subprocess
import sys

script = Path(__file__).with_name('test_ie8_functional.py')
raise SystemExit(subprocess.call([sys.executable, str(script), *sys.argv[1:], '--version', '9']))
