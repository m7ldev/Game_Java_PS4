# writes the package project for everything under the current folder (run from stage/)
import os, sys, datetime
from xml.sax.saxutils import quoteattr

content_id = sys.argv[1]
files, dirs = [], set()
for root, ds, fs in os.walk('.'):
    for d in ds:
        dirs.add(os.path.relpath(os.path.join(root, d), '.'))
    for f in fs:
        p = os.path.relpath(os.path.join(root, f), '.')
        if p in ('pkg.gp4',):
            continue
        files.append(p)
files.sort(key=lambda p: (not p.startswith('sce_sys/param.sfo'), p))
now = datetime.datetime.now()


def tree(prefix, depth):
    out = []
    kids = sorted(d for d in dirs if os.path.dirname(d) == prefix)
    for k in kids:
        name = os.path.basename(k)
        sub = tree(k, depth + 1)
        pad = '  ' * (depth + 2)
        if sub:
            out.append('%s<dir targ_name=%s>' % (pad, quoteattr(name)))
            out += sub
            out.append('%s</dir>' % pad)
        else:
            out.append('%s<dir targ_name=%s />' % (pad, quoteattr(name)))
    return out


print('<?xml version="1.0"?>')
print('<psproject xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xmlns:xsd="http://www.w3.org/2001/XMLSchema" fmt="gp4" version="1000">')
print('  <volume>')
print('    <volume_type>pkg_ps4_app</volume_type>')
print('    <volume_ts>%s</volume_ts>' % now.strftime('%Y-%m-%d %H:%M:%S'))
print('    <package content_id="%s" passcode="00000000000000000000000000000000" storage_type="digital50" app_type="full" c_date="%s" />' % (content_id, now.strftime('%Y-%m-%d')))
print('    <chunk_info chunk_count="1" scenario_count="1">')
print('      <chunks>')
print('        <chunk id="0" layer_no="0" label="Chunk #0" />')
print('      </chunks>')
print('      <scenarios default_id="0">')
print('        <scenario id="0" type="sp" initial_chunk_count="1" label="Scenario #0">0</scenario>')
print('      </scenarios>')
print('    </chunk_info>')
print('  </volume>')
print('  <files img_no="0">')
for f in files:
    print('    <file targ_path=%s orig_path=%s />' % (quoteattr(f), quoteattr(f)))
print('  </files>')
print('  <rootdir>')
for line in tree('', 0):
    print(line)
print('  </rootdir>')
print('</psproject>')
