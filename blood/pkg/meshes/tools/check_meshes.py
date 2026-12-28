"""Build the Blood reader and the C++ loader oracle, run both on the gaza_2 meshes, compare.

Run from anywhere:
  python3 blood/pkg/meshes/tools/check_meshes.py --data <dir with static/ and bundled/>
  python3 blood/pkg/meshes/tools/check_meshes.py --game ~/Games/openbf2-blood   # extracts first

The C++ oracle compiles the repository's own Geom sources with tools/oracle.cpp and
tools/oracle_fixups (see build_oracle). Comparisons cover version, counts, bounds,
attribute list, material bounds/part counts and every draw's alpha mode, ranges,
shader/combo, u4/u5 and texture names.
"""
import argparse, json, os, re, shutil, subprocess, sys, tempfile

sys.dont_write_bytecode = True
from pathlib import Path

HERE = Path(__file__).resolve().parent
PKG = HERE.parent
ROOT = PKG.parents[2]

TUS = [
    'Code/BF2/Geom/MeshTemplate.cpp',
    'Code/BF2/Geom/StaticMeshTemplate.cpp',
    'Code/BF2/Geom/StaticMeshMaterial.cpp',
    'Code/BF2/Geom/StaticMeshStateManager.cpp',
    'Code/BF2/Geom/BundledMeshTemplate.cpp',
    'Code/BF2/Geom/BundledMeshMaterial.cpp',
    'Code/BF2/Geom/BundledMeshStateManager.cpp',
]


def build_blood_check(out):
    blood = os.environ.get('BLOOD') or shutil.which('blood') or 'blood'
    r = subprocess.run([blood, 'build', '-o', str(out)], cwd=str(PKG), capture_output=True, text=True)
    if r.returncode != 0:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit('blood build failed')


def build_oracle(outdir):
    outdir.mkdir(parents=True, exist_ok=True)
    flags = [
        '-std=c++14', '-O1', '-w',
        '-DBF2_IMAGE_RENDDX9=1', '-DBF2_PLUGIN_ABI_NATIVE=1', '-DBF2_PLATFORM_POSIX=1',
        '-DBF2_LINUX_CLIENT=1', '-D_LINUX=1', '-DDEDICATED=0', '-D_ITERATOR_DEBUG_LEVEL=0',
        '-DBF2_STATIC_PLUGINS=1', '-DBF2_NATIVE_X87=1',
        '-I' + str(ROOT), '-ICode/BF2/Platform/Gfx/MacInclude', '-ICode/BF2/Platform/Gfx/Include',
        '-include', 'Code/BF2/Platform/Gfx/MacSupport.h',
    ]
    objs = []
    for src in [str(HERE / 'oracle.cpp')] + TUS:
        name = Path(src).stem + '.o'
        obj = outdir / name
        r = subprocess.run(['g++'] + flags + ['-c', src, '-o', str(obj)], cwd=str(ROOT), capture_output=True, text=True)
        if r.returncode != 0:
            sys.stderr.write(r.stdout + r.stderr)
            raise SystemExit('oracle compile failed: ' + src)
        objs.append(str(obj))
    exe = outdir / 'oracle'
    r = subprocess.run(['g++', '-no-pie', '-o', str(exe)] + objs + ['-Wl,--unresolved-symbols=ignore-all'], capture_output=True, text=True)
    if r.returncode != 0:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit('oracle link failed')
    return exe


def parse_tex(s):
    return sorted(t for t in re.findall(r'\[([^\]]*)\]', s) if t != '-')


def parse_oracle(lines):
    files, cur, geom, lod = {}, None, None, None
    for line in lines:
        line = line.rstrip('\n')
        if not line:
            continue
        if line.startswith(('S ', 'B ')):
            parts = line.split(' ', 2)
            m = re.match(r'head=(\d+) ver=(\d+) vc=(\d+) ic=(\d+) stride=(\d+) prim=(\d+) bounds= ([0-9a-f ]+) attrs=(\d+)', parts[2])
            assert m, parts[2]
            cur = {'fmt': parts[0], 'ver': int(m.group(2)), 'vc': int(m.group(3)), 'ic': int(m.group(4)),
                   'stride': int(m.group(5)), 'prim': int(m.group(6)), 'bounds': m.group(7).split(),
                   'attrs': [], 'geoms': []}
            files[parts[1]] = cur
        elif line.startswith(' A '):
            cur['attrs'].append(tuple(int(x) for x in line.split()[1:7]))
        elif line.startswith(' G') and ' lods=' in line:
            geom = int(line.split()[0][1:])
            while len(cur['geoms']) <= geom:
                cur['geoms'].append([])
        elif line.startswith('  L'):
            mm = re.match(r'  L(\d+) ([0-9a-f ]+) (?:vc=(\d+) pc=(\d+)|partCount=(\d+))', line)
            assert mm, line
            lod = {'bounds': mm.group(2).split(),
                   'vc': int(mm.group(3)) if mm.group(3) else None,
                   'pc': int(mm.group(4)) if mm.group(4) else None,
                   'part': int(mm.group(5)) if mm.group(5) else None, 'draws': []}
            cur['geoms'][geom].append(lod)
        elif line.startswith('   M '):
            rest = line[5:]
            if 'kind=' in rest:
                mm = re.match(r'kind=(\d+) vs=(\d+) is=(\d+) pc=(\d+) vc=(\d+) u4=(\d+) u5=(\d+) name=(.*?) alphaTest=(\d+) tex=(.*)$', rest)
                assert mm, rest
                dr = {'alpha': int(mm.group(1)), 'vs': int(mm.group(2)), 'is': int(mm.group(3)), 'pc': int(mm.group(4)),
                      'vc': int(mm.group(5)), 'shader': mm.group(8), 'tex': parse_tex(mm.group(10))}
            else:
                mm = re.match(r'alpha=(\d+) vs=(\d+) is=(\d+) pc=(\d+) vc=(\d+) u4=(\d+) u5=(\d+) shader=(.*?) combo=(\d+) tex=(.*)$', rest)
                assert mm, rest
                dr = {'alpha': int(mm.group(1)), 'vs': int(mm.group(2)), 'is': int(mm.group(3)), 'pc': int(mm.group(4)),
                      'vc': int(mm.group(5)), 'u4': int(mm.group(6)), 'u5': int(mm.group(7)), 'shader': mm.group(8),
                      'combo': int(mm.group(9)), 'tex': parse_tex(mm.group(10))}
            lod['draws'].append(dr)
    return files


def parse_blood(lines):
    files, cur, lod = {}, None, None
    for line in lines:
        line = line.rstrip('\n')
        if not line:
            continue
        if line.startswith('ERR '):
            files[line[4:]] = {'err': True}
            continue
        if line.startswith(('S ', 'B ')):
            parts = line.split(' ', 2)
            m = re.match(r'ver=(\d+) vc=(\d+) ic=(\d+) stride=(\d+) prim=(\d+) bounds=([0-9a-f ]+) geoms=(\d+) attrs=(\d+)', parts[2])
            assert m, parts[2]
            cur = {'fmt': parts[0], 'ver': int(m.group(1)), 'vc': int(m.group(2)), 'ic': int(m.group(3)),
                   'stride': int(m.group(4)), 'prim': int(m.group(5)), 'bounds': m.group(6).split(),
                   'attrs': [], 'geoms': [[] for _ in range(int(m.group(7)))]}
            files[parts[1]] = cur
        elif line.startswith(' A '):
            cur['attrs'].append(tuple(int(x) for x in line.split()[1:7]))
        elif line.startswith(' L '):
            parts = line.split()
            g, l = int(parts[1]), int(parts[2])
            m = re.match(r'vc=(\d+) pc=(\d+) part=(\d+) draws=(\d+)', ' '.join(parts[9:]))
            assert m, line
            lod = {'bounds': parts[3:9], 'vc': int(m.group(1)), 'pc': int(m.group(2)), 'part': int(m.group(3)), 'draws': []}
            cur['geoms'][g].append(lod)
        elif line.startswith('  D '):
            mm = re.match(r'  D (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) alpha=(\d+) two=(\w+) test=(\w+) combo=(\d+) shader=(.*?) u4=(\d+) u5=(\d+) tex=(.*)$', line)
            assert mm, line
            lod['draws'].append({'alpha': int(mm.group(8)), 'vs': int(mm.group(6)), 'is': int(mm.group(3)),
                                 'pc': int(mm.group(5)), 'vc': int(mm.group(7)), 'shader': mm.group(12),
                                 'combo': int(mm.group(11)), 'u4': int(mm.group(13)), 'u5': int(mm.group(14)),
                                 'tex': parse_tex(mm.group(15)), 'two': mm.group(9) == 'true', 'test': mm.group(10) == 'true'})
    return files


def compare(kind, blood_file, oracle_file):
    b = parse_blood(Path(blood_file).read_text().splitlines())
    o = parse_oracle(Path(oracle_file).read_text().splitlines())
    mismatches = []
    for path in sorted(o):
        bb = b.get(path)
        if bb is None:
            mismatches.append({'path': path, 'errors': ['missing from blood output']})
            continue
        if 'err' in bb:
            mismatches.append({'path': path, 'errors': ['blood parse error']})
            continue
        oo = o[path]
        errs = []
        for k in ('ver', 'vc', 'ic', 'stride', 'prim', 'bounds'):
            if bb[k] != oo[k]:
                errs.append(f'{k}: blood={bb[k]} oracle={oo[k]}')
        if bb['attrs'] != oo['attrs']:
            errs.append('attrs differ')
        if len(bb['geoms']) != len(oo['geoms']):
            errs.append('geom count differs')
        else:
            for g in range(len(oo['geoms'])):
                if len(bb['geoms'][g]) != len(oo['geoms'][g]):
                    errs.append(f'g{g} lod count differs')
                    continue
                for l in range(len(oo['geoms'][g])):
                    bl, ol = bb['geoms'][g][l], oo['geoms'][g][l]
                    if bl['bounds'] != ol['bounds']:
                        errs.append(f'g{g}l{l} bounds differ')
                    if kind == 'static':
                        if (bl['vc'], bl['pc']) != (ol['vc'], ol['pc']):
                            errs.append(f'g{g}l{l} vc/pc differ')
                    elif bl['part'] != ol['part']:
                        errs.append(f'g{g}l{l} partCount differs')
                    dl = max(len(bl['draws']), len(ol['draws']))
                    if len(bl['draws']) != len(ol['draws']):
                        errs.append(f'g{g}l{l} draw count blood={len(bl["draws"])} oracle={len(ol["draws"])}')
                    else:
                        for di in range(dl):
                            bd, od = bl['draws'][di], ol['draws'][di]
                            keys = ['alpha', 'vs', 'is', 'pc', 'vc', 'shader', 'tex'] + (['combo', 'u4', 'u5'] if kind == 'static' else [])
                            for kk in keys:
                                if bd.get(kk) != od.get(kk):
                                    errs.append(f'g{g}l{l}d{di} {kk}: blood={bd.get(kk)} oracle={od.get(kk)}')
        if errs:
            mismatches.append({'path': path, 'errors': errs[:8]})
    versions = {}
    for f in o.values():
        versions[f['ver']] = versions.get(f['ver'], 0) + 1
    return {'oracle_files': len(o), 'blood_files': len(b), 'versions': {str(k): versions[k] for k in sorted(versions)}, 'mismatches': mismatches}


def run_batch(exe, mode, files, out_file):
    total = {'files': 0, 'errors': 0, 'indices_checked': 0, 'bad_indices': 0, 'bad_ranges': 0}
    with open(out_file, 'w') as out:
        for i in range(0, len(files), 200):
            r = subprocess.run([str(exe), mode] + [str(f) for f in files[i:i + 200]], capture_output=True, text=True)
            out.write(r.stdout)
            for line in r.stderr.splitlines():
                if line.startswith('SUMMARY '):
                    for kv in line.split()[1:]:
                        k, v = kv.split('=')
                        total[k] += int(v)
                elif not line.startswith('done'):
                    out.write(line + '\n')
    return total


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--data', help='directory with extracted static/ and bundled/')
    ap.add_argument('--game', help='hand-over game folder to extract meshes from')
    ap.add_argument('--out', help='write JSON report here')
    ap.add_argument('--work', help='keep scratch output in this directory')
    a = ap.parse_args()
    tmp = Path(a.work) if a.work else Path(tempfile.mkdtemp(prefix='meshes-check-'))
    tmp.mkdir(parents=True, exist_ok=True)
    try:
        if a.data:
            data = Path(a.data)
            extract_info = {'source': str(data)}
        else:
            game = Path(a.game or os.environ.get('BF2_BLOOD_DATA') or Path.home() / 'Games/openbf2-blood/game/pr-gaza2')
            sys.path.insert(0, str(HERE))
            import extract_gaza
            data = tmp / 'data'
            extract_info = extract_gaza.extract(str(game), str(data))
        check = tmp / 'meshes-check'
        build_blood_check(check)
        oracle = build_oracle(tmp / 'oracle')
        report = {'extract': {k: v for k, v in extract_info.items() if k not in ('resolved',)} if isinstance(extract_info, dict) else extract_info}
        for kind in ('static', 'bundled'):
            files = sorted((data / kind).rglob('*.' + kind + 'mesh'))
            bfile, ofile = tmp / f'{kind}_blood.txt', tmp / f'{kind}_oracle.txt'
            info = run_batch(check, kind, files, bfile)
            run_batch(oracle, 'S' if kind == 'static' else 'B', files, ofile)
            cmp = compare(kind, bfile, ofile)
            report[kind] = {'mode': 'C++ succeeded on the files (mode ' + ('S' if kind == 'static' else 'B') + ')', **info, **cmp}
        if isinstance(extract_info, dict):
            report['extract'].pop('static', None)
            report['extract'].pop('bundled', None)
            report['extract']['bundled_count'] = len(list((data / 'bundled').rglob('*.bundledmesh')))
            report['extract']['static_count'] = len(list((data / 'static').rglob('*.staticmesh')))
        ok = all(report[k]['errors'] == 0 and not report[k]['mismatches'] and report[k]['bad_indices'] == 0 and report[k]['bad_ranges'] == 0 and report[k]['files'] == report[k]['oracle_files'] for k in ('static', 'bundled'))
        report['ok'] = ok
        text = json.dumps(report, indent=1)
        if a.out:
            Path(a.out).write_text(text + '\n')
        print(text)
        raise SystemExit(0 if ok else 1)
    finally:
        if not a.work:
            shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main()
