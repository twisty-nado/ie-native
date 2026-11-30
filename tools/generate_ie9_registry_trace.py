"""Prepare pass-through diagnostic exports; never changes normal shim metadata."""
import json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
metadata=json.loads((root/'src/generated/a9vapi32.json').read_text())
overrides={'RegOpenKeyExW':'_IE9TraceRegOpenKeyExW@20','RegQueryValueExW':'_IE9TraceRegQueryValueExW@24','RegGetValueW':'_IE9TraceRegGetValueW@28'}
for row in metadata['exports']:
    for name in row['names']:
        if name in overrides:row['target']=overrides[name]
(root/'src/generated/a9vapi32-trace.json').write_text(json.dumps(metadata,indent=2))
