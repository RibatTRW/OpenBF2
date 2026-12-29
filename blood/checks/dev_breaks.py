# dev_breaks.py WORK CASES: one broken line per behaviour; each must differ from the C++ on random scripts.
import subprocess, sys, pathlib, os, concurrent.futures as cf
sys.dont_write_bytecode = True
repo = pathlib.Path(os.environ["REPO"]); sys.path.insert(0, str(repo / "blood/checks"))
import common; from parts import flash_script as f
S = repo / "blood/pkg/flash/script"
BREAKS = [
 ("(nothing broken)", "members.blood", "fn lower(b: u8) -> u8 {", "fn lower(b: u8) -> u8  {"),
 ("less than", "execute.blood", "0x0F => answer_two(mut m, e, .Flag(number_at(m, e, 1) < number_at(m, e, 0)))", "0x0F => answer_two(mut m, e, .Flag(number_at(m, e, 1) <= number_at(m, e, 0)))"),
 ("equality of text", "execute.blood", ".Text(t) => t == text_of(m, right)", ".Text(t) => t != text_of(m, right)"),
 ("null and undefined compare", "execute.blood", "(if is_no_object(id) { \"undefined\" } else { text_of(m, left) }) == other", "(if is_no_object(id) { \"null\" } else { text_of(m, left) }) == other"),
 ("unsigned shift", "execute.blood", "_ => (left.to_u32() >> shift.to_u32()).to_f64()", "_ => (left >> shift).to_f64()"),
 ("sum joins texts", "execute.blood", "0x47 => answer_two(mut m, e, sum(m, top(m, e, 1), top(m, e, 0)))", "0x47 => answer_two(mut m, e, sum(m, top(m, e, 0), top(m, e, 1)))"),
 ("jump", "execute.blood", "0x99 => { run.next += signed_pair_at(m, p, at) }", "0x99 => { run.next += signed_pair_at(m, p, at) * 0 }"),
 ("registers", "execute.blood", "0x87 => set_register(mut m, e, byte_at(m, p, at), top(m, e, 0))", "0x87 => set_register(mut m, e, byte_at(m, p, at), top(m, e, 1))"),
 ("arguments given by register", "function.blood", "if m.functions[at].flags & flag == 0 { continue }", "if m.functions[at].flags & flag != 0 { continue }"),
 ("arguments by name", "function.blood", "add_local(mut m, e, args[n.to_u64()].name, bottom(m, e, first - n))", "add_local(mut m, e, args[n.to_u64()].name, bottom(m, e, first + n))"),
 ("name without case", "members.blood", "if b >= 65 && b <= 90 { b + 32 }", "if b >= 66 && b <= 90 { b + 32 }"),
 ("inherited member", "object.blood", "if look(mut m, m.objects[at].instance_prototype, name, depth + 1) is .Some(v) { return .Some(v) }", ""),
 ("list length", "object.blood", 'if name == "length" { return .Some(.Number(m.objects[at].items.len().to_f64())) }', 'if name == "length" { return .Some(.Number(0.0)) }'),
 ("negative slice", "list.blood", "if end < 0 { end += size }", "if end < 0 { end = 0 }"),
 ("splice past the end", "list.blood", "if start + count > size { count = size - start }", "if start + count > size { count = 0 }"),
 ("substring start", "words.blood", 'if name == "substring" && start < 0 { start = 0 }', 'if name == "substring" && start < 0 { start = 1 }'),
 ("wide letters", "words.blood", "if code < least { 0xFFFD }", "if code >= least { 0xFFFD }"),
 ("number to text", "number.blood", 'if n == 0.0 { return "${sign_of(n)}0" }', 'if n == 0.0 { return "0" }'),
 ("text to number", "number.blood", 'reads(b, i, "nan")', 'reads(b, i, "nam")'),
 ("truth of a number", "convert.blood", ".Object(id) => !is_no_object(id),", ".Object(id) => is_no_object(id),"),
 ("path of a name", "environment.blood", 'if name == "_root" || name == "_level0" { return .Object(m.root) }', 'if name == "_root" { return .Object(m.root) }'),
 ("listener once", "key.blood", "for x in m.keys.listeners { if x == who { return } }", ""),
 ("last key", "key.blood", "if down { m.keys.last = code }", "if !down { m.keys.last = code }"),
 ("timer waits", "timer.blood", "timer.milliseconds * 0.001 < time - timer.last", "timer.milliseconds * 0.001 <= time - timer.last - 0.05"),
 ("not a number of the library", "math.blood", "0xFFF8_0000_0000_0000", "0x7FF8_0000_0000_0000"),
 ("random draws", "random.blood", "carry: 362436, at: 7", "carry: 362437, at: 7"),
 ("drop what is unused", "unused.blood", "count_environment(mut c, m.envs[0], 1)", "count_environment(mut c, m.envs[0], 1)\n    return"),
]
def damage(row):
    name, file, old, new = row
    n = (S / file).read_text().count(old)
    return None if n == 1 else f"{name}: found {n} times"
if os.environ.get("ONLY"): BREAKS = [b for b in BREAKS if b[0] in os.environ["ONLY"].split(",")]
if __name__ == "__main__":
    bad = [x for x in map(damage, BREAKS) if x]
    if bad or len(sys.argv) < 2: print("\n".join(bad) or "every line is there once"); sys.exit(bool(bad))
    w = pathlib.Path(sys.argv[1]); w.mkdir(parents=True, exist_ok=True); count = int(sys.argv[2])
    ctx = common.Ctx(work=w, data=pathlib.Path("/none"), blood=os.environ["BLOOD"])
    oracle = f.build_oracle(ctx)
    cases = f.edge_cases() + f.random_cases(0, count)
    (w / "breaks").mkdir(exist_ok=True)
    cpp = f.run_cpp(oracle, cases, w / "breaks/cpp.txt")
    kept, _, _ = f.without_skipped(cases, cpp)
    def one(i):
        name, file, old, new = BREAKS[i]
        try:
            program = f.build_blood(ctx, f"break{i}", [(f"pkg/flash/script/{file}", old, new)])
            f.write_cases(w / f"breaks/{i}.txt", kept)
            try:
                r = subprocess.run([str(program), str(w / f"breaks/{i}.txt")], capture_output=True, text=True, errors="surrogateescape", timeout=90)
            except subprocess.TimeoutExpired:
                return name, "caught: a script never ends"
            blood, _ = f.read_answers(r.stdout)
        except Exception as e:
            return name, f"DID NOT RUN: {str(e)[-300:]}"
        n = sum(cpp[c[0]] != blood.get(c[0]) for c in kept)
        if len(blood) < len(kept): return name, f"caught: stops after {len(blood)} scripts"
        return name, f"{'caught' if n else 'NOT CAUGHT'}: {n} of {len(kept)} differ"
    with cf.ThreadPoolExecutor(3) as pool:
        for name, said in pool.map(one, range(len(BREAKS))): print(f"{name:32} {said}", flush=True)
