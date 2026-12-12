"""Export exactly the evaluated weights with round-trip float32 precision."""
from pathlib import Path
import hashlib

base = Path(__file__).resolve().parent
for line in (base/'locked.sha256').read_text().splitlines():
    sha, name = line.split()
    assert hashlib.sha256((base/name).read_bytes()).hexdigest() == sha

weights = iter((base/'checkpoints/selected.txt').read_text().split())


def row(n):
    return '{' + ','.join('%.9ef' % float(next(weights)) for _ in range(n)) + '}'


with open('.build/model.inc', 'w') as out:
    for _ in range(2):
        count = int(next(weights))
        assert 1 <= count <= 24
        print('{%d,{' % count + ','.join(row(2) for _ in range(count)) + '}},', file=out)
    print('{' + row(6) + ',' + row(6) + '},', file=out)
    print(row(18) + ',', file=out)
    print(row(4) + ',', file=out)
    assert next(weights, None) is None
