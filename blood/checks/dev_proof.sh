# Tests ten times, each new test against a broken copy, then one broken line per behaviour.
cd "$REPO/blood"; export XDG_CACHE_HOME=$WORK/cache; mkdir -p "$WORK/cache"
for i in 1 2 3 4 5 6 7 8 9 10; do XDG_CACHE_HOME=$(mktemp -d "$WORK/c.XXXX") $BLOOD test pkg/flash 2>&1 | tail -1; done
red() { # NAME FILE OLD NEW
  d=$(mktemp -d "$WORK/red.XXXX"); cp -r pkg "$d/"; cp ./*.blood "$d/" 2>/dev/null
  python3 - "$d/$2" "$3" "$4" <<'P'
import sys
p, a, b = sys.argv[1:]; s = open(p).read(); assert s.count(a) == 1, (p, s.count(a)); open(p, "w").write(s.replace(a, b))
P
  echo "broken: $1"; (cd "$d" && $BLOOD test pkg/flash 2>&1 | grep -E "fail |listed=|^flash.*(native|int)" | cut -c1-240 | tail -5)
}
red "integers are not cut to 32 bits" pkg/flash/script/value.blood "{ x.to_i32() } else { -2147483648 }" "{ x.to_i32() } else { 2147483647 }"
red "registers are not put back" pkg/flash/script/function.blood "for r in 0..10i32 { set_register(mut m, e, r, saved[r.to_u64()]) }" "for r in 0..0i32 { set_register(mut m, e, r, saved[r.to_u64()]) }"
[ "$1" = tests ] || python3 checks/dev_breaks.py "$WORK/fs" 1000
