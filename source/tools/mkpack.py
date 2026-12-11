#!/usr/bin/env python3
"""Bundle the built-in .wsz skins into one file that is linked into the lmplayer binary.
Format: b'LMSP', u32 count, then per skin: u16 name length, name (UTF-8), u32 size, .wsz bytes."""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_skins import SKINS
src, out = sys.argv[1], sys.argv[2]
names = [P['name'] for P in SKINS if os.path.exists(os.path.join(src, P['name'] + '.wsz'))]
blob = bytearray(b'LMSP' + struct.pack('<I', len(names)))
for n in names:
    d = open(os.path.join(src, n + '.wsz'), 'rb').read(); nb = n.encode()
    blob += struct.pack('<H', len(nb)) + nb + struct.pack('<I', len(d)) + d
os.makedirs(os.path.dirname(out) or '.', exist_ok=True)
if os.path.exists(out) and open(out, 'rb').read() == blob: sys.exit(0)  # unchanged: keep the timestamp
open(out, 'wb').write(blob)
print('%s: %d skins, %.1f MB' % (out, len(names), len(blob) / 1e6))
