#!/usr/bin/env python3
"""Zwei Instanzen auf einem Rechner: hosten, beitreten (über einen Umweg mit Verzögerung), starten.

Braucht einen Bau mit -DPSX_DEBUG_TOOLS=ON und Xvfb (Bildschirme :93 bis :95). Alles liegt in <Bau>/nt, nichts im HOME des Nutzers.

  netztest.py start <Bau> <Disc.cue> [Speicherstand-Ordner]
  netztest.py pad a|b <taste[+taste]> [Sekunden]
  netztest.py blick a|b "<mx my rx ry lx ly>"   Maus je Tick und Sticks dieses Teilnehmers (moderne Steuerung)
  netztest.py bild a|b <datei.png>
  netztest.py status
  netztest.py ende

NETZ_DIREKT=1 überspringt Startmenü und Raum (zwei Instanzen, Spieler 2 und 4 hat b).
NETZ_WHO=abc startet drei Instanzen. Bedient wird mit den Test-Gamepads, a hostet.
"""
import heapq
import json
import os
import select
import shutil
import signal
import socket
import subprocess
import sys
import time
from pathlib import Path

PORTS = {"a": 4481, "b": 4482, "c": 4483}
WHO = os.environ.get("NETZ_WHO", "ab")                  # the first hosts
PROXY = 47777
DELAY = float(os.environ.get("NETZ_DELAY", "0.04"))     # one way
# SDL's button numbers of the virtual test pads
SDL = {"kreuz": 0, "kreis": 1, "viereck": 2, "dreieck": 3, "select": 4, "start": 6,
       "l1": 9, "r1": 10, "hoch": 11, "runter": 12, "links": 13, "rechts": 14}


def work():
    return Path(os.environ["NETZ_DIR"]) if "NETZ_DIR" in os.environ else Path(__file__).resolve().parent.parent / "build/nt"


def send(who, cmd, **params):
    with socket.create_connection(("127.0.0.1", PORTS[who]), timeout=30) as s:
        s.sendall((json.dumps({"id": 1, "cmd": cmd, **params}) + "\n").encode())
        data = b""
        while not data.endswith(b"\n"):
            chunk = s.recv(65536)
            if not chunk:
                break
            data += chunk
    return json.loads(data)


def pad(who, names, seconds=0.25):
    word = 0
    for name in filter(None, names.split("+")):
        word |= 1 << SDL[name]
    file = work() / who / "pads"
    file.write_text(f"1 {word}\n")
    time.sleep(seconds)
    file.write_text("1 0\n")
    time.sleep(0.35)


def proxy():
    """Passes datagrams on to the host, each one late."""
    front = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    front.bind(("127.0.0.1", PROXY))
    up, back, due, n = {}, {}, [], 0
    while True:
        wait = max(0, due[0][0] - time.monotonic()) if due else 1
        for s in select.select([front, *back], [], [], wait)[0]:
            try:
                data, addr = s.recvfrom(65536)
            except OSError:
                continue
            if s is front:
                if addr not in up:
                    up[addr] = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                    up[addr].bind(("127.0.0.1", 0))
                    back[up[addr]] = addr
                out, to = up[addr], ("127.0.0.1", 7777)
            else:
                out, to = front, back[s]
            n += 1
            heapq.heappush(due, (time.monotonic() + DELAY, n, out, data, to))
        while due and due[0][0] <= time.monotonic():
            _, _, out, data, to = heapq.heappop(due)
            out.sendto(data, to)


def start(build, cue, saves=None):
    build, cue = Path(build).resolve(), Path(cue).resolve()
    w = work()
    shutil.rmtree(w, ignore_errors=True)
    pids = [subprocess.Popen([sys.executable, __file__, "proxy"], start_new_session=True).pid]
    for who in WHO:
        d = w / who
        (d / "home").mkdir(parents=True)
        (d / "tmp").mkdir()
        (d / "saves").mkdir()
        for entry in build.iterdir():
            n = entry.name
            if n in ("Frontschweine_Recompiled", "game.toml", "game_options.toml", "keybinds.ini"):
                shutil.copy(entry, d / n)
            elif n in ("mods", "cache", "overlay_toolchain") and (n != "cache" or who == "a"):
                shutil.copytree(entry, d / n, symlinks=True)
            elif n in ("assets", "bios"):
                (d / n).symlink_to(entry)
        if saves and who == "a":
            for f in Path(saves).glob("card*.mcd"):
                shutil.copy(f, d / "saves" / f.name)
        (d / "disc.cfg").write_text(str(cue) + "\n")
        (d / "menu.ini").write_text(f"address=127.0.0.1:{PROXY}\n")
        (d / "pads").write_text("1 0\n")
        env = dict(os.environ, HOME=str(d / "home"), XDG_DATA_HOME=str(d / "home/share"), XDG_CONFIG_HOME=str(d / "home/config"),
                   XDG_CACHE_HOME=str(d / "home/cache"), TMPDIR=str(d / "tmp"), PSX_TEST_PADS=str(d / "pads"), HM_TEST_LOOK=str(d / "look"),
                   PSX_DEBUG_SERVER="1",
                   SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x1209/0x4850", SDL_AUDIO_DRIVER="dummy", SDL_VIDEO_DRIVER="x11", LP_NUM_THREADS="4")
        env.pop("WAYLAND_DISPLAY", None)
        log = open(d / "log", "w")
        screen = f":{93 + 'abc'.index(who)}"
        pids.append(subprocess.Popen(["Xvfb", screen, "-screen", "0", "854x480x24", "-nolisten", "tcp"], stdout=subprocess.DEVNULL,
                                     stderr=subprocess.DEVNULL, start_new_session=True).pid)
        time.sleep(1)
        env["DISPLAY"] = screen
        env.pop("XAUTHORITY", None)
        net = []
        if os.environ.get("NETZ_DIREKT"):
            slot = WHO.index(who)
            env.update(PSX_NET_SLOTS=str(len(WHO)), PSX_NET_MODE="delay", HM_NET_OWNERS="0,1,0,1")
            net = ["--no-launcher", "--net-slot", str(slot), "--net-session-id", "7", "--net-bind", f"127.0.0.1:{7777 + slot}"]
            if slot:
                net += ["--net-peer", f"127.0.0.1:{PROXY}"]
        pids.append(subprocess.Popen([str(d / "Frontschweine_Recompiled"), "--debug-port", str(PORTS[who]), "--memcard-dir", str(d / "saves"), *net],
                                     cwd=d, env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True).pid)
    (w / "pids").write_text(" ".join(map(str, pids)))


def stop():
    for pid in (work() / "pids").read_text().split():
        try:
            os.killpg(int(pid), signal.SIGTERM)
        except ProcessLookupError:
            pass


def main():
    cmd, args = sys.argv[1], sys.argv[2:]
    if cmd == "proxy":
        proxy()
    elif cmd == "start":
        start(*args)
    elif cmd == "pad":
        pad(args[0], args[1], float(args[2]) if len(args) > 2 else 0.25)
    elif cmd == "blick":
        (work() / args[0] / "look").write_text(args[1] + "\n")
    elif cmd == "bild":
        print(send(args[0], "screenshot_hires", path=str(Path(args[1]).resolve())))
    elif cmd == "status":
        for who in WHO:
            try:
                print(who, send(who, "netplay_status"))
            except OSError as e:
                print(who, e)
    elif cmd == "ende":
        stop()


if __name__ == "__main__":
    main()
