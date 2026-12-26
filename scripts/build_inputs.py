"""Fingerprint source inputs so old phase stamps never mask repository edits."""
import hashlib
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
digest = hashlib.sha256()
for arg in sys.argv[1:]:
    digest.update(arg.encode() + b'\0')
for name in ('port', 'scripts', 'patches', 'third_party', 'third_party.lock', 'build.sh'):
    base = root / name
    for path in sorted(base.rglob('*')) if base.is_dir() else [base]:
        if path == root / 'scripts/install.sh':
            continue
        if path.is_file() and '__pycache__' not in path.parts:
            digest.update(str(path.relative_to(root)).encode() + b'\0')
            digest.update(hashlib.sha256(path.read_bytes()).digest())
print(digest.hexdigest())
