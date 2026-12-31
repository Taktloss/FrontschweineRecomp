#!/usr/bin/env python3
"""Steuert ein laufendes Spiel über den Debug-Server (PSX_DEBUG_TOOLS=ON).

  spiel.py frame
  spiel.py bild <datei.png>
  spiel.py taste <name[+name]> [bilder]
"""
import json
import socket
import sys

PORT = 4477
BITS = {"select": 0, "start": 3, "hoch": 4, "rechts": 5, "runter": 6, "links": 7,
        "l2": 8, "r2": 9, "l1": 10, "r1": 11, "dreieck": 12, "kreis": 13,
        "kreuz": 14, "viereck": 15}


def send(cmd, **params):
    with socket.create_connection(("127.0.0.1", PORT), timeout=20) as s:
        s.sendall((json.dumps({"id": 1, "cmd": cmd, **params}) + "\n").encode())
        data = b""
        while not data.endswith(b"\n"):
            chunk = s.recv(65536)
            if not chunk:
                break
            data += chunk
    return json.loads(data)


def main():
    cmd, args = sys.argv[1], sys.argv[2:]
    if cmd == "bild":
        print(send("screenshot_hires", path=args[0]))
    elif cmd == "taste":
        word = 0xFFFF
        for name in args[0].split("+"):
            word &= ~(1 << BITS[name])
        print(send("press", buttons=word, frames=int(args[1]) if len(args) > 1 else 6))
    else:
        print(send(cmd))


if __name__ == "__main__":
    main()
