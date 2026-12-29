#!/usr/bin/env python3
"""Damaged-copy check for the clips package.

For every function in the clips package sources, make a copy of the package with one
function damaged, build it, and verify that either the movie parity harness or the
clips tests rejects the damaged copy.  Reports every function outcome.

Usage:
    python3 blood/pkg/flash/clips/tools/check_damage.py \
        --oracle <clips_oracle> --blood-src blood --work <temp dir> --cache <cache dir>
"""
import argparse
import pathlib
import re
import shutil
import subprocess
import sys

FILES = ["types.blood", "props.blood", "timeline.blood", "events.blood", "builtins.blood", "side.blood"]
BLOOD_BIN = "blood"


def find_functions(path):
    src = path.read_text()
    out = []
    for m in re.finditer(r'(?m)^(?:pub |priv )?fn ([A-Za-z_][A-Za-z0-9_]*)', src):
        name = m.group(1)
        i = m.end()
        # find body opening brace, skipping the error set of a `fails { ... }` clause
        open_at = None
        while i < len(src):
            ch = src[i]
            if ch == '{':
                header = src[m.end():i]
                if re.search(r'fails\s*$', header):
                    depth = 1
                    i += 1
                    while i < len(src) and depth > 0:
                        if src[i] == '{':
                            depth += 1
                        elif src[i] == '}':
                            depth -= 1
                        i += 1
                    continue
                open_at = i
                break
            i += 1
        if open_at is None:
            continue
        depth = 1
        j = open_at + 1
        while j < len(src) and depth > 0:
            if src[j] == '{':
                depth += 1
            elif src[j] == '}':
                depth -= 1
            j += 1
        close_at = j - 1
        header = src[m.start():open_at]
        out.append((name, open_at, close_at, header))
    return src, out


def default_return(header):
    # header is text from `fn` through `{`
    hdr = header.strip()
    if '->' not in hdr:
        if 'fails' in hdr and re.search(r'\)\s*fails\s*\{[^}]*\}\s*$', hdr):
            return 'return\n'
        return 'return\n'
    ret = hdr.split('->', 1)[1]
    ret = re.split(r'\s+fails\s*\{', ret)[0].strip()
    compact = ret.replace(' ', '')
    table = {
        'bool': 'return false\n',
        'f32': 'return 0.0\n', 'f64': 'return 0.0\n',
        'i32': 'return 0\n', 'i64': 'return 0\n', 'i16': 'return 0\n', 'i8': 'return 0\n',
        'u32': 'return 0\n', 'u64': 'return 0\n', 'u16': 'return 0\n', 'u8': 'return 0\n',
        'usize': 'return 0\n',
        'str': 'return ""\n',
        'flash.Rect': 'return flash.Rect { x_min: 0.0, x_max: 0.0, y_min: 0.0, y_max: 0.0 }\n',
        'flash.Matrix': 'return flash.matrix_identity()\n',
        'flash.Cxform': 'return flash.cxform_identity()\n',
        'flash.Point': 'return flash.point(0.0, 0.0)\n',
        'flash.script.Value': 'return .Undefined\n',
        'flash.script.ObjectId': 'return flash.script.no_object()\n',
    }
    if compact.startswith('Option<'):
        return 'return .None\n'
    if compact.startswith('Vec<'):
        return 'return Vec.new()\n'
    if compact.startswith('Map<'):
        return 'return Map.new()\n'
    if compact in table:
        return table[compact]
    return None


def literal_mutations(body):
    out = []
    for a, b in [('true', 'false'), ('false', 'true'), ('==', '!='), ('!=', '=='),
                 ('>=', '<'), ('<=', '>'), ('+ 1', '+ 2'), ('- 1', '- 2'),
                 ('0.0', '1.0'), ('-1', '2'), (' 0', ' 1'), (' 1', ' 2')]:
        idx = body.find(a)
        if idx >= 0:
            out.append(body[:idx] + b + body[idx + len(a):])
    # first integer literal
    m = re.search(r'\b(\d+)\b', body)
    if m:
        n = int(m.group(1))
        rep = str(n + 1)
        out.append(body[:m.start()] + rep + body[m.end():])
    return out


def candidates(header, body):
    out = []
    dr = default_return(header)
    if dr is not None:
        out.append('\n    ' + dr + body)
    out.extend(literal_mutations(body))
    return out


def build(damage_src, out_bin, cache):
    env = dict(**__import__('os').environ)
    env['XDG_CACHE_HOME'] = str(cache)
    return subprocess.run([BLOOD_BIN, 'build', 'flash.clips.main', '-o', str(out_bin)],
                          cwd=damage_src, env=env, capture_output=True, text=True, timeout=60)


def parity_catches(oracle, tool, work):
    r = subprocess.run([sys.executable, str(TOOL_DIR / 'check_clips.py'),
                        '--oracle', str(oracle), '--blood-bin', str(tool),
                        '--work', str(work), '--frames', '20'],
                       capture_output=True, text=True, timeout=60)
    return r.returncode != 0, r.stdout + r.stderr


def tests_catch(damage_src, cache):
    env = dict(**__import__('os').environ)
    env['XDG_CACHE_HOME'] = str(cache)
    r = subprocess.run([BLOOD_BIN, 'test', 'pkg/flash/clips/clips_tests.blood'],
                       cwd=damage_src, env=env, capture_output=True, text=True, timeout=60)
    return r.returncode != 0, r.stdout + r.stderr


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--oracle', required=True)
    ap.add_argument('--blood-src', required=True)
    ap.add_argument('--work', required=True)
    ap.add_argument('--cache', required=True)
    ap.add_argument('--only', default=None, help='comma-separated function names')
    ap.add_argument('--files', default=None, help='comma-separated source files')
    args = ap.parse_args()
    work = pathlib.Path(args.work).resolve()
    cache = pathlib.Path(args.cache).resolve()
    src = pathlib.Path(args.blood_src).resolve()
    oracle = pathlib.Path(args.oracle).resolve()
    damage_src = work / 'blood'
    if damage_src.exists():
        shutil.rmtree(damage_src)
    shutil.copytree(src, damage_src)
    tool = work / 'damage_tool'
    check_work = work / 'parity_check'
    only = set(args.only.split(',')) if args.only else None
    only_files = set(args.files.split(',')) if args.files else None
    results = []
    for fname in FILES:
        if only_files is not None and fname not in only_files:
            continue
        orig_path = damage_src / 'pkg/flash/clips' / fname
        orig = orig_path.read_text()
        src_text, funcs = find_functions(orig_path)
        for name, open_at, close_at, header in funcs:
            if only is not None and name not in only:
                continue
            body = src_text[open_at + 1:close_at]
            caught = False
            tried = 0
            first_detail = ''
            for cand in candidates(header, body):
                tried += 1
                mutated = src_text[:open_at + 1] + cand + src_text[close_at:]
                orig_path.write_text(mutated)
                try:
                    b = build(damage_src, tool, cache)
                    if b.returncode != 0:
                        continue
                    hit, detail = parity_catches(oracle, tool, check_work)
                    if not hit:
                        hit, detail = tests_catch(damage_src, cache)
                    if hit:
                        caught = True
                        first_detail = detail.splitlines()[0] if detail.splitlines() else ''
                        break
                finally:
                    orig_path.write_text(orig)
                if tried >= 8:
                    break
            results.append((fname, name, caught, tried, first_detail))
            print(f"{'CAUGHT' if caught else 'MISSED'} {fname}:{name} tries={tried}", flush=True)
        orig_path.write_text(orig)
    missed = [r for r in results if not r[2]]
    print(f"\nTOTAL functions={len(results)} caught={len(results) - len(missed)} missed={len(missed)}")
    for r in missed:
        print(f"MISSED {r[0]}:{r[1]}")
    sys.exit(0 if not missed else 1)


TOOL_DIR = pathlib.Path(__file__).resolve().parent
if __name__ == '__main__':
    main()
