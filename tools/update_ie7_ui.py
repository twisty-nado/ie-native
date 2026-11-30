"""Update the private UI shim for future launches, preserving an open browser."""
import datetime
import hashlib
import json
import shutil
from pathlib import Path
from ie7_resources import icon

root = Path(__file__).resolve().parents[1]
runtime = (root / 'runtime/ie7-private').resolve()
if runtime.parent != (root / 'runtime').resolve() or not (runtime / 'iexplore.exe').is_file():
    raise RuntimeError('Prepare the private IE7 runtime first')
source = root / 'build/Release/u7theme.dll'
target = runtime / 'u7theme.dll'
pending = runtime / 'u7theme.dll.new'
backup = runtime / ('u7theme.dll.before-ui-fix-' + datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%d-%H%M%S-%f'))
shutil.copy2(source, pending)
(runtime / 'ie7-original.ico').write_bytes(icon(root / 'runtime/ie7/iexplore.exe', 7))
# Renaming a mapped image keeps existing processes on their original file.
# No browser is terminated; only future loads use the replacement.
target.rename(backup)
try:
    pending.rename(target)
except BaseException:
    backup.rename(target)
    raise
report = {'runtime': str(runtime), 'old_shim_preserved': str(backup),
          'new_shim_sha256': hashlib.sha256(target.read_bytes()).hexdigest(),
          'original_icon_sha256': hashlib.sha256((runtime / 'ie7-original.ico').read_bytes()).hexdigest(),
          'original_icon_source': 'runtime/ie7/iexplore.exe / RT_GROUP_ICON 7',
          'applies_to': 'new browser processes; existing windows were left open'}
(root / 'reports/ie7-ui-update.json').write_text(json.dumps(report, indent=2))
print('Updated the private IE7 UI shim and original icon. Existing browser windows were left open.')
