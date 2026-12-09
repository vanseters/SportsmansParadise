# Dev tool: regenerates patches/ from the working copies in game/ and
# engine/include/ against the originals on the disc (Source/ and
# Source/AppHeaders/). Text is compared LF-normalised with a final newline,
# the same way sp2prep normalises the files it extracts.
import difflib, os, sys
disc, root = sys.argv[1], sys.argv[2]
def norm(b):
    t = b.replace(b'\r\n', b'\n').replace(b'\r', b'\n')
    if t and not t.endswith(b'\n'): t += b'\n'
    return t.decode('latin-1').splitlines(keepends=True)
sets = [('game', os.path.join(disc, 'Source'), os.path.join(root, 'game')),
        ('engine', os.path.join(disc, 'Source', 'AppHeaders'), os.path.join(root, 'engine', 'include'))]
total = 0
for tag, orig, work in sets:
    out = os.path.join(root, 'patches', tag)
    os.makedirs(out, exist_ok=True)
    for f in os.listdir(out): os.remove(os.path.join(out, f))
    for name in sorted(os.listdir(work)):
        o = os.path.join(orig, name)
        if not os.path.isfile(o): print('no original for', name); continue
        a, b = norm(open(o, 'rb').read()), norm(open(os.path.join(work, name), 'rb').read())
        if a == b: continue
        d = ''.join(difflib.unified_diff(a, b, 'a/' + name, 'b/' + name, n=3))
        open(os.path.join(out, name + '.diff'), 'wb').write(d.encode('latin-1'))
        total += 1
print(total, 'patches')
