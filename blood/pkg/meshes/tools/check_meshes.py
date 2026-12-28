"""Build the Blood reader and the C++ loader oracle, run both on the gaza_2 meshes, compare.

Run from anywhere:
  python3 blood/pkg/meshes/tools/check_meshes.py --data <dir with static/ and bundled/>
  python3 blood/pkg/meshes/tools/check_meshes.py --game ~/Games/openbf2-blood   # extracts first

The C++ oracle compiles the repository's own Geom sources with tools/oracle.cpp.
blood/checks/parts/meshes.py runs the same comparison as a part of the parity command.
CHECKS.md lists what is compared.
"""
import argparse, json, os, re, shutil, struct, subprocess, sys, tempfile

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
# The Linux client's code generation flags (CMakeLists.txt, RelWithDebInfo), so the C++ load times are
# the game's. Relative paths: the compiler runs from the repository root.
CXXFLAGS = [
    '-std=c++14', '-O2', '-w', '-fno-strict-aliasing', '-fwrapv', '-fno-delete-null-pointer-checks',
    '-ffp-contract=off', '-fno-omit-frame-pointer', '-fno-devirtualize', '-fno-devirtualize-speculatively',
    '-DBF2_IMAGE_RENDDX9=1', '-DBF2_PLUGIN_ABI_NATIVE=1', '-DBF2_PLATFORM_POSIX=1',
    '-DBF2_LINUX_CLIENT=1', '-D_LINUX=1', '-DDEDICATED=0', '-D_ITERATOR_DEBUG_LEVEL=0',
    '-DBF2_STATIC_PLUGINS=1', '-DBF2_NATIVE_X87=1',
    '-I' + str(ROOT), '-ICode/BF2/Platform/Gfx/MacInclude', '-ICode/BF2/Platform/Gfx/Include',
    '-include', 'Code/BF2/Platform/Gfx/MacSupport.h',
]
LINK = ['-Wl,--unresolved-symbols=ignore-all']
KINDS = ('static', 'bundled')


class CheckFailed(Exception):
    """The comparison could not be made; this is not a difference between the two readers."""


def command(args, cwd=None):
    r = subprocess.run([str(a) for a in args], cwd=cwd, capture_output=True, text=True, errors='replace')
    if r.returncode != 0:
        tail = (r.stderr or r.stdout).strip().split('\n')[-6:]
        raise CheckFailed(f'{Path(str(args[0])).name} ended {r.returncode}: ' + ' | '.join(tail))
    return r


def build_blood_check(out):
    blood = os.environ.get('BLOOD') or shutil.which('blood') or 'blood'
    command([blood, 'build', '-o', out], cwd=str(PKG))


def build_oracle(outdir):
    outdir.mkdir(parents=True, exist_ok=True)
    objs = []
    for src in [str(HERE / 'oracle.cpp')] + TUS:
        obj = outdir / (Path(src).stem + '.o')
        command(['nice', '-n', '15', 'g++', *CXXFLAGS, '-c', src, '-o', obj], cwd=str(ROOT))
        objs.append(obj)
    exe = outdir / 'oracle'
    command(['nice', '-n', '15', 'g++', '-no-pie', '-o', exe, *objs, *LINK])
    return exe


def textures(s):
    return re.findall(r'\[([^\]]*)\]', s)


def match(pattern, line):
    m = re.match(pattern, line)
    if not m:
        raise CheckFailed(f'unreadable output line: {line[:200]!r}')
    return m


def new_mesh(m):
    return {'ver': int(m['ver']), 'vertex_count': int(m['vc']), 'index_count': int(m['ic']),
            'vertex_stride': int(m['stride']), 'primitive_type': int(m['prim']), 'bounds': m['bounds'].split(),
            'trailer': int(m['trailer']), 'stride_floats': int(m['floats']), 'attributes': [], 'geoms': []}


def parse_oracle(text):
    files, cur, geom, lod = {}, None, None, None
    ns = None
    for line in text.split('\n'):
        if not line:
            continue
        if line.startswith('PARSE '):
            ns = int(match(r'PARSE ns=(\d+) ', line)[1])
        elif line.startswith('ERR header '):
            files[line[len('ERR header '):]] = None
        elif line.startswith(('S ', 'B ')):
            m = match(r'[SB] (?P<path>.*?) head=\d+ ver=(?P<ver>\d+) vc=(?P<vc>\d+) ic=(?P<ic>\d+) stride=(?P<stride>\d+) prim=(?P<prim>\d+) bounds=(?P<bounds>[0-9a-f ]+) attrs=\d+ trailer=(?P<trailer>\d+) floats=(?P<floats>\d+)$', line)
            cur = files[m['path']] = new_mesh(m)
        elif line.startswith(' A '):
            cur['attributes'].append(tuple(int(x) for x in line.split()[1:9]))
        elif line.startswith(' geoms='):
            cur['geoms'] = [[] for _ in range(int(line[len(' geoms='):]))]
        elif line.startswith(' G'):
            geom = int(line.split()[0][1:])
        elif line.startswith('  L'):
            m = match(r'  L\d+ (?P<bounds>[0-9a-f ]+) (?:vc=(?P<vc>\d+) pc=(?P<pc>\d+)|partCount=(?P<part>\d+))', line)
            lod = {'bounds': m['bounds'].split(), 'draws': []}
            if m['part'] is None:
                lod['vertex_count'], lod['primitive_count'] = int(m['vc']), int(m['pc'])
            else:
                lod['part_count'] = int(m['part'])
            cur['geoms'][geom].append(lod)
        elif line.startswith('   M '):
            head = r'   M two=(?P<two>\d) test=(?P<test>\d) ref=(?P<ref>-?\d+) '
            static = ' box=' in line
            if static:
                m = match(head + r'alpha=(?P<alpha>\d+) vs=(?P<vs>\d+) is=(?P<first>\d+) pc=(?P<pc>\d+) vc=(?P<vc>\d+) u4=(?P<u4>\d+) u5=(?P<u5>\d+) box=(?P<box>[0-9a-f ]+) shader=(?P<shader>.*?) combo=(?P<combo>\d+) tex=(?P<tex>.*)$', line)
            else:
                m = match(head + r'kind=(?P<alpha>\d+) vs=(?P<vs>\d+) is=(?P<first>\d+) pc=(?P<pc>\d+) vc=(?P<vc>\d+) name=(?P<shader>.*?) tex=(?P<tex>.*)$', line)
            draw = {'alpha_mode': int(m['alpha']), 'vertex_start': int(m['vs']), 'first_index': int(m['first']),
                    'primitive_count': int(m['pc']), 'vertex_count': int(m['vc']), 'shader': m['shader'],
                    'textures': textures(m['tex']), 'two_sided': m['two'] == '1', 'alpha_test': m['test'] == '1',
                    'alpha_ref': int(m['ref'])}
            # The loader keeps no index count; this is how many indices its renderer draws.
            draw['index_count'] = draw['primitive_count'] * 3 if cur['primitive_type'] == 4 else draw['primitive_count'] + 2
            if static:
                draw.update(shader_combo=int(m['combo']), u4=int(m['u4']), u5u6=int(m['u5']), bounds=m['box'].split())
            lod['draws'].append(draw)
    if ns is None:
        raise CheckFailed('the C++ oracle did not report its parse time')
    return files, ns


def parse_blood(text):
    files, cur = {}, None
    summary = None
    for line in text.split('\n'):
        if not line:
            continue
        if line.startswith('SUMMARY '):
            summary = {k: int(v) for k, v in (kv.split('=') for kv in line.split()[1:])}
        elif line.startswith('ERR '):
            files[line[4:]] = None
        elif line.startswith(('S ', 'B ')):
            m = match(r'[SB] (?P<path>.*?) ver=(?P<ver>\d+) vc=(?P<vc>\d+) ic=(?P<ic>\d+) stride=(?P<stride>\d+) prim=(?P<prim>\d+) bounds=(?P<bounds>[0-9a-f ]+) geoms=(?P<geoms>\d+) attrs=\d+ trailer=(?P<trailer>\d+) floats=(?P<floats>\d+)$', line)
            cur = files[m['path']] = new_mesh(m)
            cur['geoms'] = [[] for _ in range(int(m['geoms']))]
        elif line.startswith(' A '):
            cur['attributes'].append(tuple(int(x) for x in line.split()[1:9]))
        elif line.startswith(' L '):
            m = match(r' L (\d+) (\d+) ([0-9a-f ]+) vc=(\d+) pc=(\d+) part=(\d+) ', line)
            cur['geoms'][int(m[1])].append({'bounds': m[3].split(), 'vertex_count': int(m[4]),
                                            'primitive_count': int(m[5]), 'part_count': int(m[6]), 'draws': []})
        elif line.startswith('  D '):
            m = match(r'  D (?P<g>\d+) (?P<l>\d+) (?P<first>\d+) (?P<ic>\d+) (?P<pc>\d+) (?P<vs>\d+) (?P<vc>\d+) alpha=(?P<alpha>\d+) two=(?P<two>\w+) test=(?P<test>\w+) combo=(?P<combo>\d+) shader=(?P<shader>.*?) u4=(?P<u4>\d+) u5=(?P<u5>\d+) box=(?P<box>[0-9a-f ]+) tex=(?P<tex>.*)$', line)
            cur['geoms'][int(m['g'])][int(m['l'])]['draws'].append({
                'first_index': int(m['first']), 'index_count': int(m['ic']), 'primitive_count': int(m['pc']),
                'vertex_start': int(m['vs']), 'vertex_count': int(m['vc']), 'alpha_mode': int(m['alpha']),
                'two_sided': m['two'] == 'true', 'alpha_test': m['test'] == 'true', 'shader_combo': int(m['combo']),
                'shader': m['shader'], 'u4': int(m['u4']), 'u5u6': int(m['u5']), 'bounds': m['box'].split(),
                'textures': textures(m['tex'])})
    if summary is None:
        raise CheckFailed('the Blood check did not reach its summary')
    return files, summary


def read_values(f):
    """One mesh's (vertex floats, indices) as raw little-endian bytes."""
    out = []
    for _ in range(2):
        head = f.read(8)
        if len(head) != 8:
            raise CheckFailed(f'{f.name} ends early')
        size = 4 * struct.unpack('<Q', head)[0]
        data = f.read(size)
        if len(data) != size:
            raise CheckFailed(f'{f.name} ends early')
        out.append(data)
    return out


def first_unequal(a, b):
    """The first 4-byte word at which two byte strings differ, or None."""
    if a == b:
        return None
    a, b = memoryview(a), memoryview(b)
    low, high = 0, min(len(a), len(b)) // 4
    while low < high:
        middle = (low + high) // 2
        if a[low * 4:(middle + 1) * 4] == b[low * 4:(middle + 1) * 4]:
            low = middle + 1
        else:
            high = middle
    return low


def as_float(word):
    return f'{struct.unpack("<f", word)[0]!r} (bits {struct.unpack("<I", word)[0]:08x})' if word else 'absent'


def as_index(word):
    return str(struct.unpack('<I', word)[0]) if word else 'absent'


def compare_values(cpp_mesh, blood, cpp, out):
    """blood and cpp are (vertex floats, indices); out takes (field, where, blood value, C++ value)."""
    i = first_unequal(blood[0], cpp[0])
    if i is not None:
        width = cpp_mesh['stride_floats'] or 1
        vertex, column = divmod(i, width)
        where = f'float {i}, vertex {vertex}'
        for _, _, kind, _, usage, usage_index, offset, count in cpp_mesh['attributes']:
            if offset <= column < offset + count:
                where += f', type {kind} usage {usage}/{usage_index} component {column - offset}'
        if len(blood[0]) != len(cpp[0]):
            where += f', {len(blood[0]) // 4} floats against {len(cpp[0]) // 4}'
        out.append(('vertex values', where, as_float(blood[0][i * 4:i * 4 + 4]), as_float(cpp[0][i * 4:i * 4 + 4])))
    i = first_unequal(blood[1], cpp[1])
    if i is not None:
        where = f'index {i}'
        if len(blood[1]) != len(cpp[1]):
            where += f', {len(blood[1]) // 4} indices against {len(cpp[1]) // 4}'
        out.append(('index values', where, as_index(blood[1][i * 4:i * 4 + 4]), as_index(cpp[1][i * 4:i * 4 + 4])))


def compare_fields(blood, cpp):
    out = []

    def same(field, where, b, c):
        if b != c:
            out.append((field, where, b, c))

    for key in ('ver', 'vertex_count', 'index_count', 'vertex_stride', 'primitive_type', 'bounds', 'trailer',
                'stride_floats', 'attributes'):
        same(key, 'mesh', blood[key], cpp[key])
    same('geometry count', 'mesh', len(blood['geoms']), len(cpp['geoms']))
    for g, (bg, cg) in enumerate(zip(blood['geoms'], cpp['geoms'])):
        same('lod count', f'geom {g}', len(bg), len(cg))
        for l, (bl, cl) in enumerate(zip(bg, cg)):
            where = f'geom {g} lod {l}'
            for key in ('bounds', 'vertex_count', 'primitive_count', 'part_count'):
                if key in cl:
                    same('lod ' + key, where, bl[key], cl[key])
            same('draw count', where, len(bl['draws']), len(cl['draws']))
            for d, (bd, cd) in enumerate(zip(bl['draws'], cl['draws'])):
                for key, value in cd.items():
                    if key == 'alpha_ref':
                        continue
                    note = f' (kind {cd["alpha_mode"]}, C++ alphaTestRef {cd["alpha_ref"]})' if key == 'alpha_test' else ''
                    same(key, f'{where} draw {d}{note}', bd[key], value)
    return out


def batches(files, limit=64 << 20, count=200):
    """Splits the files so that one run's decoded values stay small enough to hold at once."""
    batch, size = [], 0
    for f in files:
        length = os.path.getsize(f)
        if batch and (size + length > limit or len(batch) >= count):
            yield batch
            batch, size = [], 0
        batch.append(f)
        size += length
    if batch:
        yield batch


def compare(kind, blood_exe, oracle_exe, files, scratch, run=command, prefix=('nice', '-n', '15')):
    """Runs both readers over the files. run(args) must raise when a program ends with a non-zero status."""
    total = {'meshes': len(files), 'rejected_by_both': 0, 'vertex_floats': 0, 'indices': 0, 'blood_ns': 0,
             'cpp_ns': 0, 'bad_indices': 0, 'bad_ranges': 0, 'versions': {}, 'mismatches': []}
    blood_values, cpp_values = Path(scratch) / f'{kind}-blood.values', Path(scratch) / f'{kind}-cpp.values'
    for batch in batches(files):
        names = [str(f) for f in batch]
        for f in (blood_values, cpp_values):
            f.unlink(missing_ok=True)
        blood, summary = parse_blood(run([*prefix, blood_exe, kind, blood_values, *names]).stderr)
        cpp, ns = parse_oracle(run([*prefix, oracle_exe, 'S' if kind == 'static' else 'B', cpp_values, *names]).stdout)
        if summary['files'] != len(batch):
            raise CheckFailed(f'the Blood check read {summary["files"]} of {len(batch)} files')
        total['blood_ns'] += summary['parse_ns']
        total['cpp_ns'] += ns
        total['bad_indices'] += summary['bad_indices']
        total['bad_ranges'] += summary['bad_ranges']
        with open(blood_values, 'rb') as bf, open(cpp_values, 'rb') as cf:
            for name in names:
                if name not in blood or name not in cpp:
                    raise CheckFailed(f'no answer for {name} from ' + ('Blood' if name not in blood else 'C++'))
                b, c = blood[name], cpp[name]
                bv = read_values(bf) if b is not None else None
                cv = read_values(cf) if c is not None else None
                if b is None and c is None:
                    total['rejected_by_both'] += 1
                    continue
                if b is None or c is None:
                    total['mismatches'].append({'path': name, 'differences': [
                        ('parse', 'file', 'rejected' if b is None else 'read', 'rejected' if c is None else 'read')]})
                    continue
                total['versions'][c['ver']] = total['versions'].get(c['ver'], 0) + 1
                total['vertex_floats'] += len(cv[0]) // 4
                total['indices'] += len(cv[1]) // 4
                found = compare_fields(b, c)
                compare_values(c, bv, cv, found)
                if found:
                    total['mismatches'].append({'path': name, 'differences': found})
            if bf.read(1) or cf.read(1):
                raise CheckFailed('a values file holds more than the meshes that were read')
        for f in (blood_values, cpp_values):
            f.unlink()
    return total


def by_field(mismatches):
    """For each differing field: how many meshes, how many places, and one example."""
    fields = {}
    for m in mismatches:
        seen = set()
        for field, where, blood, cpp in m['differences']:
            entry = fields.setdefault(field, {'meshes': 0, 'places': 0,
                                              'example': {'path': m['path'], 'where': where, 'blood': blood, 'cpp': cpp}})
            entry['places'] += 1
            if field not in seen:
                entry['meshes'] += 1
                seen.add(field)
    return fields


def mesh_files(data, kind):
    return sorted((Path(data) / kind).rglob('*.' + kind + 'mesh'))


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
        report = {'extract': {k: v for k, v in extract_info.items() if k != 'resolved'}}
        ok = True
        for kind in KINDS:
            r = compare(kind, check, oracle, mesh_files(data, kind), tmp)
            # The record is committed, so it names each mesh by its place in the game data.
            for m in r['mismatches']:
                m['path'] = Path(m['path']).relative_to(data).as_posix()
            r['differing_meshes'] = len(r['mismatches'])
            r['fields'] = by_field(r['mismatches'])
            r['mismatches'] = r['mismatches'][:20]
            ok = ok and r['meshes'] > 0 and not r['differing_meshes'] and not r['bad_indices'] and not r['bad_ranges']
            report[kind] = r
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
