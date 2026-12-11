#!/usr/bin/env python3
"""Bundle the built-in .wsz skins into one file that is linked into the lmplayer binary.
Format: b'LMS2', u32 count, then per skin: u16 name length, name, u16 group length, group (UTF-8), u32 size, .wsz bytes."""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_skins import SKINS
src, out = sys.argv[1], sys.argv[2]
skins = [P for P in SKINS if os.path.exists(os.path.join(src, P['name'] + '.wsz'))]
blob = bytearray(b'LMS2' + struct.pack('<I', len(skins)))
for P in skins:
    d = open(os.path.join(src, P['name'] + '.wsz'), 'rb').read(); nb = P['name'].encode(); cb = P.get('cat', '').encode()
    blob += struct.pack('<H', len(nb)) + nb + struct.pack('<H', len(cb)) + cb + struct.pack('<I', len(d)) + d
os.makedirs(os.path.dirname(out) or '.', exist_ok=True)
if os.path.exists(out) and open(out, 'rb').read() == blob: sys.exit(0)  # unchanged: keep the timestamp
open(out, 'wb').write(blob)
print('%s: %d skins, %.1f MB' % (out, len(skins), len(blob) / 1e6))
