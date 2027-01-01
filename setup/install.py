#!/usr/bin/env python3
"""Checks the player's disc and builds the game from it. Runs inside the setup AppImage, standard library only.

  install.py check DISC              -> "OK<tab>cue" or "NEIN<tab>why"
  install.py run APPDIR DIR CUE      -> "P<tab>stage<tab>fraction<tab>detail", "E<tab>why", "F"
"""

import hashlib
import os
import re
import shutil
import signal
import stat
import subprocess
import sys
import time
import urllib.request
import zipfile
from pathlib import Path

SERIAL = "SLES-02767"
TRACK1_SIZE = 391706784
TRACK1_MD5 = "a833706e9f28020cc665b9f1d5148f74"
GAME_CUE = "Frontschweine (Germany).cue"
EXE = "Frontschweine_Recompiled"

# The compiler, CMake, Ninja, Python and an old glibc to build against, all in one (the framework's pack).
PACK_VERSION = "1.0.14"
PACK_URL = ("https://github.com/RetroPortingToolKit/RetroPorting-Toolchains/releases/download/"
            f"v{PACK_VERSION}/cmake-clang-v1-linux-x64.zip")
PACK_SHA256 = "597c8d343a3cf02ba6f6b2ae7cf6fe2fef125dde8feff62a144e8dd3da3d484e"
PACK_SIZE = 833435449


class Problem(Exception):
    pass


# ---- the disc

def cue_files(cue):
    text = cue.read_text(encoding="utf-8", errors="replace")
    return [cue.parent / m.group(1) for m in re.finditer(r'^\s*FILE\s+"?(.+?)"?\s+BINARY\s*$', text, re.M)]


def serial_of(track):
    """The number of the game, from SYSTEM.CNF of the data track (raw sectors of 2352 bytes)."""
    with open(track, "rb") as f:
        def sector(n):
            f.seek(n * 2352 + 24)
            return f.read(2048)

        pvd = sector(16)
        if pvd[1:6] != b"CD001":
            return None
        lba = int.from_bytes(pvd[158:162], "little")
        for n in range(4):
            data, at = sector(lba + n), 0
            while at < len(data) and data[at]:
                name = data[at + 33:at + 33 + data[at + 32]]
                if name.upper().startswith(b"SYSTEM.CNF"):
                    cnf = sector(int.from_bytes(data[at + 2:at + 6], "little")).decode("ascii", "replace")
                    m = re.search(r"([A-Z]{4})[_-](\d{3})\.?(\d{2})", cnf)
                    return f"{m[1]}-{m[2]}{m[3]}" if m else None
                at += data[at]
    return None


def check_disc(path):
    path = Path(path)
    kind = path.suffix.lower()
    if kind == ".iso":
        raise Problem("Eine .iso reicht nicht: Ihr fehlen die Musikspuren und die Rohdaten zum Bauen. "
                      "Bitte die Disc als .cue mit .bin-Dateien auslesen.")
    if kind == ".bin":
        for cue in sorted(path.parent.glob("*.[cC][uU][eE]")):
            if path.name in [f.name for f in cue_files(cue)]:
                path = cue
                break
        else:
            raise Problem("Zu dieser .bin fehlt die .cue im selben Ordner.")
    elif kind != ".cue":
        raise Problem("Bitte die .cue der Disc wählen (.chd und .img gehen nicht).")
    tracks = cue_files(path)
    missing = [t.name for t in tracks if not t.is_file()]
    if missing:
        raise Problem("Neben der .cue fehlt: " + ", ".join(missing))
    if not tracks:
        raise Problem("In der .cue steht keine Datei.")
    serial = serial_of(tracks[0])
    if serial != SERIAL:
        raise Problem(f"Das ist {serial or 'keine PlayStation-Disc'}, gebraucht wird die deutsche Fassung {SERIAL}.")
    if len(tracks) != 3:
        raise Problem(f"Die .cue braucht 3 Spuren als eigene Dateien, hier sind es {len(tracks)}.")
    if tracks[0].stat().st_size != TRACK1_SIZE or md5(tracks[0]) != TRACK1_MD5:
        raise Problem("Die Nummer stimmt, aber die Daten weichen ab (beschädigtes oder verändertes Abbild).")
    return path


def md5(path):
    h = hashlib.md5()
    with open(path, "rb") as f:
        while block := f.read(1 << 20):
            h.update(block)
    return h.hexdigest()


# ---- the installation

def say(*words):
    print(*words, sep="\t", flush=True)


class Install:
    def __init__(self, app, target, cue):
        self.app, self.dir, self.cue = Path(app), Path(target), Path(cue)
        self.version = (self.app / "stand").read_text().strip()
        self.dir.mkdir(parents=True, exist_ok=True)
        self.log = open(self.dir / "installation.log", "a", encoding="utf-8")
        self.note(f"---- {time.ctime()}  version {self.version}  disc {self.cue}")
        self.tools = self.dir / "werkzeuge"
        self.pack = self.tools / f"cmake-clang-v1-{PACK_VERSION}"
        self.source = self.dir / "quelle"

    def note(self, line):
        print(line, file=self.log, flush=True)

    def progress(self, stage, fraction, detail):
        say("P", stage, f"{min(1.0, fraction):.3f}", detail)

    def space(self):
        need = 2.0 if (self.pack / ".fertig").is_file() else 6.0
        free = shutil.disk_usage(self.dir).free / 1e9
        if free < need:
            raise Problem(f"Zu wenig Platz in {self.dir}: {free:.1f} GB frei, etwa {need:.0f} GB nötig.")

    def toolchain(self):
        if (self.pack / ".fertig").is_file():
            return
        self.tools.mkdir(exist_ok=True)
        local = os.environ.get("FRONTSCHWEINE_TOOLCHAIN_ZIP")
        archive = Path(local) if local else self.download()
        self.progress(1, 0, "Prüfsumme …")
        h = hashlib.sha256()
        with open(archive, "rb") as f:
            while block := f.read(1 << 20):
                h.update(block)
        if h.hexdigest() != PACK_SHA256:
            if not local:
                archive.unlink()
            raise Problem("Die geladenen Werkzeuge sind beschädigt. Bitte noch einmal versuchen.")
        shutil.rmtree(self.pack, ignore_errors=True)
        self.unpack(archive)
        (self.pack / ".fertig").touch()
        if not local:
            archive.unlink()

    def download(self):
        part = self.tools / "toolchain.zip.part"
        for attempt in range(5):
            have = part.stat().st_size if part.is_file() else 0
            if have == PACK_SIZE:
                return part
            try:
                request = urllib.request.Request(PACK_URL, headers={"Range": f"bytes={have}-"} if have else {})
                with urllib.request.urlopen(request, timeout=60) as r:
                    if have and r.status != 206:
                        have = 0
                    with open(part, "ab" if have else "wb") as f:
                        while block := r.read(1 << 20):
                            f.write(block)
                            have += len(block)
                            self.progress(0, have / PACK_SIZE, f"{have / 1e6:.0f} von {PACK_SIZE / 1e6:.0f} MB")
                if have >= PACK_SIZE:
                    return part
            except OSError as e:
                self.note(f"download: {e}")
                time.sleep(3 * (attempt + 1))
        raise Problem("Herunterladen fehlgeschlagen. Bitte die Internetverbindung prüfen und noch einmal versuchen.")

    def unpack(self, archive):
        """zipfile alone loses the rights and the links."""
        with zipfile.ZipFile(archive) as z:
            infos = z.infolist()
            total, done, shown = sum(i.file_size for i in infos) or 1, 0, 0.0
            top = {i.filename.split("/")[0] for i in infos}
            nested = len(top) == 1 and "bin" not in top
            for i in infos:
                name = i.filename.split("/", 1)[1] if nested else i.filename
                if not name or ".." in name.split("/") or name.startswith("/"):
                    continue
                out, mode = self.pack / name, i.external_attr >> 16
                if i.is_dir():
                    out.mkdir(parents=True, exist_ok=True)
                    continue
                out.parent.mkdir(parents=True, exist_ok=True)
                if stat.S_ISLNK(mode):
                    out.symlink_to(z.read(i).decode())
                else:
                    with z.open(i) as src, open(out, "wb") as dst:
                        shutil.copyfileobj(src, dst, 1 << 20)
                    if mode:
                        out.chmod(mode & 0o777 | 0o200)
                done += i.file_size
                if time.monotonic() - shown > 0.5:
                    shown = time.monotonic()
                    self.progress(1, done / total, f"{done / 1e9:.1f} von {total / 1e9:.1f} GB")

    def copy_source(self):
        """The program's sources out of the AppImage. The copy of the disc and what was made from it stay."""
        mark = self.source / ".stand"
        if mark.is_file() and mark.read_text().strip() == self.version:
            return
        if self.source.is_dir():
            for entry in self.source.iterdir():
                if entry.name != "disc":
                    shutil.rmtree(entry) if entry.is_dir() and not entry.is_symlink() else entry.unlink()
        # copy_function: fresh times, the AppImage's are all the same
        shutil.copytree(self.app / "quelle", self.source, dirs_exist_ok=True, symlinks=True, copy_function=shutil.copy)
        mark.write_text(self.version + "\n")

    def environment(self):
        env = {k: v for k, v in os.environ.items()
               if k not in ("CC", "CXX", "CFLAGS", "CXXFLAGS", "LDFLAGS", "LD_LIBRARY_PATH", "PYTHONHOME", "PYTHONPATH",
                            "APPIMAGE", "APPDIR", "PKG_CONFIG_PATH", "CMAKE_PREFIX_PATH")}
        tmp = self.source / ".cache/tmp"
        tmp.mkdir(parents=True, exist_ok=True)
        env.update(RETCOMM_TOOLCHAIN_DIR=str(self.pack), RETCOMM_DATA_HOME=str(self.tools / "retcomm"),
                   TMPDIR=str(tmp), CCACHE_DISABLE="1", PYTHONUNBUFFERED="1", PYTHONDONTWRITEBYTECODE="1",
                   # make: the framework builds its small overlay compiler with it, and not every system has one
                   PATH=f"{self.pack}/bin:{env.get('PATH', '/usr/bin:/bin')}:{self.app}/bin")
        return env

    def run(self, stage, args, phases):
        """One command of the framework's CLI. phases: [(pattern in its output, fraction, words)], in order; a
        ninja counter fills the way to the next one."""
        cmd = [str(self.pack / "python/bin/python3"), "psxrecomp/psxrecomp_cli.py", *args]
        self.note("$ " + " ".join(cmd))
        at, detail, limit, shown, last = 0.0, phases[0][2], phases[0][1], 0.0, []
        p = subprocess.Popen(cmd, cwd=self.source, env=self.environment(), stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, text=True, errors="replace")
        pending = list(phases)
        lo, hi = 0.0, 0.0
        for line in p.stdout:
            line = line.rstrip()
            self.log.write(line + "\n")
            last = (last + [line])[-200:]
            for i, (pattern, fraction, words) in enumerate(pending):
                if re.search(pattern, line):
                    lo, detail = fraction, words
                    hi = pending[i + 1][1] if i + 1 < len(pending) else 1.0
                    at = lo
                    del pending[:i + 1]
                    break
            m = re.match(r"\[(\d+)/(\d+)\]", line)
            if m and int(m[2]) > 100 and hi:
                at = lo + (hi - lo) * int(m[1]) / int(m[2])
            if time.monotonic() - shown > 0.3:
                shown = time.monotonic()
                self.progress(stage, at, detail)
        self.log.flush()
        if p.wait():
            why = next((l for l in reversed(last) if re.search(r"(?i)\berror\b|failed|No space", l)), "")
            why = re.sub(r"\s+", " ", why).strip()[:150]
            raise Problem(f"{args[0]} fehlgeschlagen. {why}")

    def build(self):
        disc = self.source / "disc" / GAME_CUE
        args = ["generate", "--project-root", ".", "--disc", str(self.cue)]
        if self.cue.resolve() != disc.resolve():
            args.append("--force-prepare")
        self.run(2, args, [(r"generate --disc", 0.0, "Disc wird geprüft und kopiert …"),
                           (r"psxrecomp-game|Configuring|The C compiler", 0.15, "Der Rekompilierer wird gebaut …"),
                           (r"Dispatch table|Saved shard|Loading|Analy", 0.45, "Der Spielcode wird übersetzt nach C …"),
                           (r"native code for the disc", 0.7, "Nachgeladene Spielteile …")])
        self.run(3, ["rebuild", "--project-root", ".", "--build-dir", "build", "--no-pgo",
                     # the same result everywhere: nothing of the system's libraries beyond the pack's
                     "--cmake-extra=-DCMAKE_DISABLE_FIND_PACKAGE_Freetype=ON",
                     "--cmake-extra=-DCMAKE_DISABLE_FIND_PACKAGE_OpenSSL=ON"],
                 [(r"cmake Release build|Configuring|The C compiler", 0.0, "Vorbereiten …"),
                  (r"--target psx-runtime", 0.05, "Das Spiel wird übersetzt …"),
                  (r"Staging overlay toolchain", 0.95, "Letzte Werkzeuge …")])

    def finish(self):
        self.progress(4, 0, "Kopieren …")
        build = self.source / "build"
        if not (build / EXE).is_file():
            raise Problem("Das Bauen ergab kein Programm.")
        skip_top = re.compile(r"CMakeFiles|CMakeCache\.txt|_deps|build\.ninja|\.ninja.*|cmake_install\.cmake|psx-runtime_.*|.*\.a|"
                              r"disc\.cfg|bios\.cfg|autosave\.txt|psx_last_run_report\.json|menu-version|recomp-net|retcomm-rbengine")
        for root, _, files in os.walk(build):
            rel = Path(root).relative_to(build)
            if rel.parts and skip_top.fullmatch(rel.parts[0]):
                continue
            (self.dir / rel).mkdir(parents=True, exist_ok=True)
            for f in files:
                if not rel.parts and skip_top.fullmatch(f):
                    continue
                out = self.dir / rel / f
                # the player's own files stay
                mine = f.endswith(".ini") or f == "settings.toml" or (rel.as_posix() == "mods" and f == "state.toml")
                if mine and out.exists():
                    continue
                if out.is_symlink() or out.exists():
                    out.unlink()
                shutil.copy2(Path(root) / f, out, follow_symlinks=False)
        (self.dir / "saves").mkdir(exist_ok=True)
        shutil.copy(self.app / "frontschweine.png", self.dir / "frontschweine.png")
        (self.dir / "stand").write_text(self.version + "\n")
        self.menu_entry()
        shutil.rmtree(build, ignore_errors=True)
        shutil.rmtree(self.source / ".cache", ignore_errors=True)
        self.progress(4, 1, "Fertig.")

    def menu_entry(self):
        appimage = os.environ.get("APPIMAGE")
        if not appimage:
            return
        apps = Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local/share") / "applications"
        try:
            apps.mkdir(parents=True, exist_ok=True)
            (apps / "frontschweine.desktop").write_text(
                "[Desktop Entry]\nType=Application\nName=Frontschweine\n"
                f'Exec="{appimage}"\nIcon={self.dir}/frontschweine.png\nCategories=Game;\n')
        except OSError as e:
            self.note(f"menu entry: {e}")

    def all(self):
        check_disc(self.cue)
        self.space()
        self.toolchain()
        self.progress(2, 0, "Dateien werden bereitgelegt …")
        self.copy_source()
        self.build()
        self.finish()
        say("F")


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "check":
        try:
            say("OK", check_disc(sys.argv[2]))
        except Problem as e:
            say("NEIN", e)
        except OSError as e:
            say("NEIN", f"Nicht lesbar: {e.strerror}")
        return 0
    if len(sys.argv) != 5 or sys.argv[1] != "run":
        print(__doc__, file=sys.stderr)
        return 2

    # one group with all the compilers, so that "cancel" ends them too
    if os.getpgrp() != os.getpid():
        os.setpgrp()

    def stop(*_):
        signal.signal(signal.SIGTERM, signal.SIG_IGN)
        os.killpg(0, signal.SIGTERM)
        sys.exit(1)

    signal.signal(signal.SIGTERM, stop)
    install = None
    try:
        install = Install(*sys.argv[2:])
        install.all()
        return 0
    except Problem as e:
        why = str(e)
    except Exception as e:  # noqa: BLE001 - the player gets a sentence, the log the rest
        import traceback
        if install:
            install.note(traceback.format_exc())
        why = f"{type(e).__name__}: {e}"
    if install:
        install.note("FEHLER: " + why)
    say("E", why.replace("\n", " ").replace("\t", " "))
    return 1


if __name__ == "__main__":
    sys.exit(main())
