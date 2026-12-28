"""What every part's check shares: where things are, how programs are built, and what a row says.

A part is a module in parts/ with NAME and check(ctx, damaged) -> list[Row]. With damaged=True the part runs
against a deliberately broken copy of the Blood part, or against broken input, and each of its rows must
then report differences. A row that does not is a check that cannot fail, and the run fails.
"""
import dataclasses
import os
import pathlib
import shutil
import subprocess
import zipfile

REPO = pathlib.Path(__file__).resolve().parents[2]
CHECKS = REPO / "blood" / "checks"


@dataclasses.dataclass
class Row:
    part: str
    kind: str                    # functions, whole game, pictures, network, or own (nothing in C++ to follow)
    cases: int = 0
    differences: int = None      # None when the check did not run
    cpp_ns: float = None         # nanoseconds per case
    blood_ns: float = None
    note: str = ""
    # A measurement with nothing to pass or fail, such as how much two C++ runs differ from each other.
    baseline: bool = False


class Failed(Exception):
    """A check that could not run; the message is the row's note."""


@dataclasses.dataclass
class Ctx:
    work: pathlib.Path
    data: pathlib.Path           # the folder holding mods/pr
    blood: str
    cxx: str = "g++"
    recordings: pathlib.Path = None
    live: bool = False

    def run(self, args, cwd=None, env=None, timeout=900, ok=(0,)):
        """Runs a program; a status outside `ok` raises Failed with the end of what it printed."""
        r = subprocess.run([str(a) for a in args], cwd=cwd, env=env, capture_output=True, text=True,
                           errors="replace", timeout=timeout)
        if r.returncode not in ok:
            tail = (r.stderr or r.stdout).strip().splitlines()[-4:]
            raise Failed(f"{pathlib.Path(str(args[0])).name} ended {r.returncode}: " + " | ".join(tail))
        return r

    def data_env(self):
        return dict(os.environ, BF2_BLOOD_DATA=str(self.data), PATH=f"{pathlib.Path(self.blood).parent}:{os.environ['PATH']}")

    def workspace(self, name, mutations=(), programs=(), without=()):
        """A scratch copy of the Blood workspace under the work folder.

        without: folders under blood/ to leave out.
        mutations: (file under blood/, old text, new text), each old text occurring exactly once, so a
        damage cannot go stale unnoticed. programs: folders in checks/programs copied in as apps/.
        """
        ws = self.work / "ws" / name
        shutil.rmtree(ws, ignore_errors=True)
        ws.mkdir(parents=True)
        source = REPO / "blood"
        for part in ("pkg", "apps"):
            shutil.copytree(source / part, ws / part, ignore=shutil.ignore_patterns(".blood", "__pycache__"))
        shutil.copy(source / "workspace.blood", ws / "workspace.blood")
        for folder in without:
            shutil.rmtree(ws / folder)
        for program in programs:
            shutil.copytree(CHECKS / "programs" / program, ws / "apps" / program)
        for path, old, new in mutations:
            file = ws / path
            text = file.read_text()
            if text.count(old) != 1:
                raise Failed(f"the damage for {path} no longer applies: {old!r} occurs {text.count(old)} times")
            file.write_text(text.replace(old, new))
        return ws

    def blood_build(self, ws, entry, out):
        self.run([self.blood, "build", entry, "-o", out], cwd=ws)
        return out

    def cxx_compile(self, sources, flags, out, includes=(), link=(), jobs_nice=True):
        """One C++ program from a few files, one at a time and at low priority, so a game beside it keeps its frames."""
        out = pathlib.Path(out)
        objects = []
        obj_dir = out.parent / (out.name + ".o")
        obj_dir.mkdir(parents=True, exist_ok=True)
        nice = ["nice", "-n", "15"] if jobs_nice else []
        for index, source in enumerate(sources):
            obj = obj_dir / f"{index}-{pathlib.Path(source).stem}.o"
            self.run([*nice, self.cxx, *flags, *[f"-I{i}" for i in includes], "-c", source, "-o", obj], cwd=REPO)
            objects.append(obj)
        self.run([*nice, self.cxx, "-no-pie", *objects, *link, "-o", out])
        return out


def mounted_files(data):
    """Lower-cased mounted path -> (archive, entry) for mods/pr, as its .con files mount them.

    The first archive mounted wins, which is the order FileManager.cpp searches in.
    """
    mod = pathlib.Path(data) / "mods/pr"
    files = {}
    for con in ("clientarchives.con", "serverarchives.con"):
        for line in (mod / con).read_text(errors="replace").splitlines():
            words = line.split()
            if len(words) != 3 or words[0].lower() != "filemanager.mountarchive":
                continue
            archive = mod / words[1]
            if not archive.is_file():
                continue
            with zipfile.ZipFile(archive) as z:
                for entry in z.namelist():
                    files.setdefault(f"{words[2]}/{entry}".lower(), (archive, entry))
    return files


def unpack(files, paths, dest):
    """Writes each mounted path, lower-cased, under dest and returns those no archive holds."""
    missing, wanted = [], {}
    for path in paths:
        key = path.lower()
        if key not in files:
            missing.append(path)
        elif not (pathlib.Path(dest) / key).exists():
            archive, entry = files[key]
            wanted.setdefault(archive, []).append((key, entry))
    # Each archive is opened once: reading its directory again for every file takes minutes.
    for archive, entries in wanted.items():
        with zipfile.ZipFile(archive) as z:
            for key, entry in entries:
                out = pathlib.Path(dest) / key
                out.parent.mkdir(parents=True, exist_ok=True)
                out.write_bytes(z.read(entry))
    return missing
