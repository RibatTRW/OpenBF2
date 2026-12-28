"""Extract the meshes gaza_2 uses from the hand-over game folder.

Writes static/<zip entry> for every mesh file a staticobjects.con template points at,
and bundled/<zip entry> for every .bundledmesh entry in the mod's archives.
"""
import zipfile, re, os, glob, json


def extract(game, out):
    levels = os.path.join(game, 'mods/pr/levels/gaza_2')
    zips = sorted(glob.glob(os.path.join(game, 'mods/pr/content/*.zip'))) + sorted(glob.glob(os.path.join(levels, '*.zip')))
    server = zipfile.ZipFile(os.path.join(levels, 'server.zip'))
    txt = server.read('staticobjects.con').decode('latin1')
    names = sorted(set(re.findall(r'Object\.create\s+(\S+)', txt)))
    files = {}
    basename_con = {}
    bundled = {}
    for z in zips:
        with zipfile.ZipFile(z) as zf:
            for info in zf.infolist():
                lp = info.filename.lower()
                files.setdefault(lp, (z, info.filename))
                if lp.endswith('.con') or lp.endswith('.tweak'):
                    basename_con.setdefault(os.path.basename(lp), []).append((z, info.filename))
                if lp.endswith('.bundledmesh'):
                    bundled[lp] = (z, info.filename)
    zfs = {}

    def read(z, p):
        if z not in zfs:
            zfs[z] = zipfile.ZipFile(z)
        return zfs[z].read(p).decode('latin1')

    def find_geo(name):
        for z, p in basename_con.get(name.lower() + '.con', []):
            d = read(z, p)
            for m in re.finditer(r'GeometryTemplate\.create\s+(\w+)\s+(\S+)', d):
                if m.group(2).lower() == name.lower():
                    return m.group(1), z, p
        return None

    out_static = os.path.join(out, 'static')
    out_bundled = os.path.join(out, 'bundled')
    os.makedirs(out_static, exist_ok=True)
    os.makedirs(out_bundled, exist_ok=True)
    resolved = {}
    missing = []
    for n in names:
        hit = None
        for z, p in basename_con.get(n.lower() + '.con', []):
            if '/objects/' in '/' + p.lower() or 'staticobjects' in p.lower() or n.lower() in p.lower():
                if re.search(r'ObjectTemplate\.create\s+\S+\s+' + re.escape(n) + r'\b', read(z, p)):
                    hit = (z, p)
                    break
        if not hit:
            missing.append({'template': n, 'reason': 'no template con'})
            continue
        z, p = hit
        d = read(z, p)
        m = re.search(r'GeometryTemplate\.create\s+(\w+)\s+(\S+)', d)
        if m:
            typ, geo, geohit = m.group(1), m.group(2), (m.group(1), z, p)
        else:
            gm = re.search(r'ObjectTemplate\.geometry\s+(\S+)', d)
            if not gm:
                missing.append({'template': n, 'reason': 'no geometry reference'})
                continue
            geo = gm.group(1)
            geohit = find_geo(geo)
            if geohit is None:
                missing.append({'template': n, 'reason': 'no GeometryTemplate.create for ' + geo})
                continue
            typ = geohit[0]
        ext = {'StaticMesh': '.staticmesh', 'BundledMesh': '.bundledmesh'}.get(typ)
        if not ext:
            missing.append({'template': n, 'reason': 'not a mesh: ' + typ})
            continue
        d2 = os.path.dirname(geohit[2] if not m else p).lower()
        cand = d2 + '/meshes/' + geo.lower() + ext
        if cand not in files:
            missing.append({'template': n, 'reason': typ + ' file absent: ' + cand})
            continue
        z2, p2 = files[cand]
        resolved[n] = {'type': typ, 'geo': geo, 'entry': p2}
        dest = os.path.join(out_static, p2)
        if not os.path.exists(dest):
            os.makedirs(os.path.dirname(dest), exist_ok=True)
            with zipfile.ZipFile(z2) as zf:
                open(dest, 'wb').write(zf.read(p2))
    for lp, (z, entry) in bundled.items():
        dest = os.path.join(out_bundled, entry)
        if not os.path.exists(dest):
            os.makedirs(os.path.dirname(dest), exist_ok=True)
            with zipfile.ZipFile(z) as zf:
                open(dest, 'wb').write(zf.read(entry))
    return {'templates': len(names), 'resolved': resolved, 'missing': missing, 'bundled_count': len(bundled)}


if __name__ == '__main__':
    import argparse
    ap = argparse.ArgumentParser()
    ap.add_argument('--game', required=True)
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    r = extract(a.game, a.out)
    print(json.dumps({'templates': r['templates'], 'resolved': len(r['resolved']), 'missing': r['missing'], 'bundled_count': r['bundled_count']}, indent=1))
