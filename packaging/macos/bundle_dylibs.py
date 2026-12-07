#!/usr/bin/env python3
"""Make Y-Player.app self-contained: copy every non-system dylib it loads into Contents/Frameworks.

    python3 packaging/macos/bundle_dylibs.py fix   Y-Player.app   # copy, rewrite, prune
    python3 packaging/macos/bundle_dylibs.py check Y-Player.app   # verify only (exit 1 on a problem)

Runs after macdeployqt (which brings in the Qt frameworks and libmpv's closure) and does what it does
not guarantee: starting from the executable and every plugin in Contents/PlugIns, each load command
(@rpath, @loader_path, @executable_path or an absolute path) must resolve to a file inside the bundle
or to the system (/usr/lib, /System). Anything else is copied from the host (Homebrew), its install
name set to @rpath/<name>, and the referrer rewritten. LC_RPATHs that point outside the bundle (host
paths, relative escapes) are dropped and every Mach-O gets the one rpath that reaches
Contents/Frameworks. Frameworks and dylibs nothing reaches are removed.
Edits invalidate code signatures: sign the bundle afterwards (make-dmg.sh does).
"""

from __future__ import annotations

import os
import shutil
import subprocess
import sys
from pathlib import Path

SYSTEM_PREFIXES = ("/usr/lib/", "/System/")
LOAD_CMDS = {"LC_LOAD_DYLIB", "LC_LOAD_WEAK_DYLIB", "LC_REEXPORT_DYLIB", "LC_LOAD_UPWARD_DYLIB"}
MACHO_MAGICS = {
    b"\xfe\xed\xfa\xce", b"\xce\xfa\xed\xfe", b"\xfe\xed\xfa\xcf", b"\xcf\xfa\xed\xfe",
    b"\xca\xfe\xba\xbe", b"\xbe\xba\xfe\xca",
}
FORBIDDEN = ("/opt/homebrew", "/usr/local", "/opt/local")


def host_search_dirs() -> list[Path]:
    dirs: list[Path] = []
    for env in ("YP_QT_LIB_DIR",):
        if os.environ.get(env):
            dirs.append(Path(os.environ[env]))
    for prefix in (Path("/opt/homebrew"), Path("/usr/local")):
        dirs.append(prefix / "lib")
        opt = prefix / "opt"
        if opt.is_dir():
            dirs.extend(sorted(p / "lib" for p in opt.iterdir() if (p / "lib").is_dir()))
    return dirs


def run(cmd: list[str]) -> str:
    return subprocess.run(cmd, check=True, capture_output=True, text=True).stdout


def is_macho(path: Path) -> bool:
    if path.is_symlink() or not path.is_file():
        return False
    with path.open("rb") as f:
        return f.read(4) in MACHO_MAGICS


class MachO:
    """Load commands of one Mach-O file (first architecture otool prints; the app is single-arch)."""

    def __init__(self, path: Path) -> None:
        self.path = path
        self.id: str | None = None
        self.deps: list[str] = []
        self.rpaths: list[str] = []
        cmd = None
        for raw in run(["otool", "-l", str(path)]).splitlines():
            line = raw.strip()
            if line.startswith("cmd "):
                cmd = line.split()[1]
            elif line.startswith("name ") and cmd in LOAD_CMDS | {"LC_ID_DYLIB"}:
                value = line[5:].rsplit(" (offset", 1)[0]
                if cmd == "LC_ID_DYLIB":
                    self.id = value
                elif value not in self.deps:
                    self.deps.append(value)
            elif line.startswith("path ") and cmd == "LC_RPATH":
                value = line[5:].rsplit(" (offset", 1)[0]
                if value not in self.rpaths:
                    self.rpaths.append(value)


class Bundle:
    def __init__(self, app: Path) -> None:
        self.app = app.resolve()
        self.contents = self.app / "Contents"
        self.frameworks = self.contents / "Frameworks"
        self.plugins = self.contents / "PlugIns"
        self.macos = self.contents / "MacOS"
        plist_exe = run(["/usr/libexec/PlistBuddy", "-c", "Print :CFBundleExecutable",
                         str(self.contents / "Info.plist")]).strip()
        self.exe = self.macos / plist_exe
        self.errors: list[str] = []

    # ---- helpers
    def inside(self, path: Path) -> bool:
        try:
            path.resolve().relative_to(self.app)
            return True
        except ValueError:
            return False

    def roots(self) -> list[Path]:
        found = [self.exe]
        if self.plugins.is_dir():
            found += sorted(p for p in self.plugins.rglob("*") if is_macho(p))
        return found

    def all_machos(self) -> list[Path]:
        return sorted(p for p in self.contents.rglob("*") if is_macho(p))

    def wanted_rpath(self, path: Path) -> str:
        if path == self.exe:
            return "@executable_path/../Frameworks"
        rel = os.path.relpath(self.frameworks, path.parent)
        return "@loader_path" if rel == "." else f"@loader_path/{rel}"

    def expand(self, ref: str, binary: Path, rpaths: list[str]) -> list[Path]:
        """Candidate paths for a load-command string, as dyld would expand it inside the bundle."""
        if ref.startswith("@executable_path/"):
            return [self.macos / ref[len("@executable_path/"):]]
        if ref.startswith("@loader_path/"):
            return [binary.parent / ref[len("@loader_path/"):]]
        if ref.startswith("@rpath/"):
            tail = ref[len("@rpath/"):]
            out = []
            # The referrer's own rpaths, then the main executable's (dyld's rpath stack for the app).
            for rp in rpaths + [self.wanted_rpath(self.exe)]:
                base = self.expand(rp + "/x", binary, []) if rp.startswith("@") else [Path(rp) / "x"]
                out += [b.parent / tail for b in base]
            return out
        return [Path(ref)]

    def rpath_inside(self, rp: str, binary: Path) -> bool:
        """True for an rpath that stays inside the bundle (host paths and relative escapes are not)."""
        if not rp.startswith("@"):
            return False
        return all(self.inside(p.parent) for p in self.expand(rp + "/x", binary, []))

    def resolve_in_bundle(self, ref: str, binary: Path, rpaths: list[str]) -> Path | None:
        for cand in self.expand(ref, binary, rpaths):
            if self.inside(cand) and cand.exists():
                return cand.resolve()
        return None

    def find_on_host(self, ref: str) -> Path | None:
        if ref.startswith("/") and Path(ref).exists():
            return Path(ref)
        tail = ref.split("/", 1)[1] if ref.startswith("@") else ref
        for d in host_search_dirs():
            cand = d / tail
            if cand.exists():
                return cand
        name = Path(ref).name
        for d in host_search_dirs():
            cand = d / name
            if cand.exists():
                return cand
        return None

    # ---- fix
    def copy_in(self, ref: str, src: Path) -> tuple[str, Path]:
        """Copy a dependency into Contents/Frameworks; return (new load-command string, bundled file)."""
        parts = Path(ref).parts
        fw_idx = next((i for i, p in enumerate(parts) if p.endswith(".framework")), None)
        if fw_idx is not None:
            fw_name = parts[fw_idx]
            inner = Path(*parts[fw_idx + 1:])
            src_fw = next(p for p in [src, *src.parents] if p.name == fw_name)
            dest_fw = self.frameworks / fw_name
            if not dest_fw.exists():
                shutil.copytree(src_fw, dest_fw, symlinks=True,
                                ignore=shutil.ignore_patterns("Headers", "*.prl", "*_debug*"))
                for headers in dest_fw.rglob("Headers"):
                    if headers.is_symlink():
                        headers.unlink()
            new_ref = f"@rpath/{fw_name}/{inner}"
            dest = dest_fw / inner
        else:
            dest = self.frameworks / Path(ref).name
            if not dest.exists():
                self.frameworks.mkdir(parents=True, exist_ok=True)
                shutil.copy2(src.resolve(), dest)
            new_ref = f"@rpath/{dest.name}"
        dest = dest.resolve()
        dest.chmod(dest.stat().st_mode | 0o200)
        run(["install_name_tool", "-id", new_ref, str(dest)])
        print(f"  bundled {ref} -> {new_ref}")
        return new_ref, dest

    def fix_one(self, path: Path, queue: list[Path]) -> None:
        path.chmod(path.stat().st_mode | 0o200)
        m = MachO(path)
        args: list[str] = []
        for ref in m.deps:
            if ref.startswith(SYSTEM_PREFIXES):
                continue
            if self.resolve_in_bundle(ref, path, m.rpaths):
                continue
            src = self.find_on_host(ref)
            if src is None:
                self.errors.append(f"{path.relative_to(self.app)}: cannot find {ref} on this machine")
                continue
            new_ref, dest = self.copy_in(ref, src)
            args += ["-change", ref, new_ref]
            queue.append(dest)
        if m.id and not m.id.startswith("@"):
            args += ["-id", f"@rpath/{path.name}"]
        for rp in m.rpaths:
            if not self.rpath_inside(rp, path):
                args += ["-delete_rpath", rp]
        want = self.wanted_rpath(path)
        if want not in m.rpaths:
            args += ["-add_rpath", want]
        if args:
            run(["install_name_tool", *args, str(path)])

    def fix(self) -> None:
        queue = self.all_machos()
        seen: set[Path] = set()
        while queue:
            path = queue.pop().resolve()
            if path in seen:
                continue
            seen.add(path)
            self.fix_one(path, queue)
        self.prune()

    def reachable(self) -> set[Path]:
        todo = self.roots()
        seen: set[Path] = set()
        while todo:
            path = todo.pop().resolve()
            if path in seen:
                continue
            seen.add(path)
            m = MachO(path)
            for ref in m.deps:
                if ref.startswith(SYSTEM_PREFIXES):
                    continue
                hit = self.resolve_in_bundle(ref, path, m.rpaths)
                if hit:
                    todo.append(hit)
        return seen

    def prune(self) -> None:
        if not self.frameworks.is_dir():
            return
        live = self.reachable()
        for entry in sorted(self.frameworks.iterdir()):
            files = [entry] if not entry.is_dir() else [p for p in entry.rglob("*") if is_macho(p)]
            files = [f.resolve() for f in files if is_macho(f)]
            if files and not any(f in live for f in files):
                print(f"  pruned unreachable {entry.name}")
                if entry.is_dir() and not entry.is_symlink():
                    shutil.rmtree(entry)
                else:
                    entry.unlink()

    # ---- check
    def check(self) -> None:
        live = self.reachable()
        for path in self.all_machos():
            m = MachO(path)
            rel = path.relative_to(self.app)
            for value in [*m.deps, *m.rpaths, *([m.id] if m.id else [])]:
                if value.startswith(FORBIDDEN):
                    self.errors.append(f"{rel}: references host path {value}")
            for rp in m.rpaths:
                if not self.rpath_inside(rp, path):
                    self.errors.append(f"{rel}: rpath leaves the bundle: {rp}")
            for ref in m.deps:
                if ref.startswith(SYSTEM_PREFIXES):
                    continue
                if ref.startswith("/"):
                    self.errors.append(f"{rel}: absolute non-system dependency {ref}")
                elif self.resolve_in_bundle(ref, path, m.rpaths) is None:
                    self.errors.append(f"{rel}: unresolved {ref}")
            if path.resolve() not in live:
                self.errors.append(f"{rel}: not reachable from the executable or a plugin")
        print(f"checked {len(self.all_machos())} Mach-O files, {len(live)} reachable")


def main() -> int:
    if len(sys.argv) != 3 or sys.argv[1] not in ("fix", "check"):
        print("\n".join(__doc__.strip().splitlines()[2:4]), file=sys.stderr)
        return 2
    bundle = Bundle(Path(sys.argv[2]))
    if sys.argv[1] == "fix":
        bundle.fix()
    bundle.check()
    for err in bundle.errors:
        print(f"error: {err}", file=sys.stderr)
    return 1 if bundle.errors else 0


if __name__ == "__main__":
    sys.exit(main())
