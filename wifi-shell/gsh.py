"""gsh.py — PC client for gshd (network shell on the Goggles 3), a second path next to adb.

    python gsh.py run "uptime; getprop ro.build.id"
    python gsh.py push LOCAL_FILE /data/local/tmp/x/file
    python gsh.py pull /data/local/tmp/x/file LOCAL_FILE
Host: --host IP (default: .goggles_ip (next to gsh.py)), --port 5556.
Exit code of `run` = the command's exit code. Protocol: first line SH / PUT path / GET path.
"""
import argparse, socket, sys
from pathlib import Path

IPFILE = Path(__file__).with_name(".goggles_ip")
MARK = "__GSH_RC__"


def conn(host, port, timeout):
    s = socket.create_connection((host, port), timeout=timeout)
    s.settimeout(timeout)
    return s


def recv_all(s):
    out = bytearray()
    while True:
        b = s.recv(65536)
        if not b:
            return bytes(out)
        out += b


def run(host, port, cmd, timeout):
    s = conn(host, port, timeout)
    s.sendall(f"SH\n{cmd}\necho {MARK}$?\nexit\n".encode())
    s.shutdown(socket.SHUT_WR)
    data = recv_all(s).decode("utf-8", "replace")
    s.close()
    rc = 0
    if MARK in data:
        data, tail = data.rsplit(MARK, 1)
        try:
            rc = int(tail.strip().split()[0])
        except (ValueError, IndexError):
            rc = 0
    sys.stdout.write(data)
    return rc


def push(host, port, local, remote, timeout):
    payload = Path(local).read_bytes()
    s = conn(host, port, timeout)
    s.sendall(f"PUT {remote}\n".encode() + payload)
    s.shutdown(socket.SHUT_WR)
    try:
        reply = recv_all(s).decode("utf-8", "replace").strip()
    except ConnectionResetError:
        reply = "ERR connection reset by goggles"
    s.close()
    ok = reply == f"OK {len(payload)}"
    print(f"pushed {len(payload)} bytes -> {remote}: {reply}")
    return 0 if ok else 1


def pull(host, port, remote, local, timeout):
    s = conn(host, port, timeout)
    s.sendall(f"GET {remote}\n".encode())
    s.shutdown(socket.SHUT_WR)
    data = recv_all(s)
    s.close()
    Path(local).write_bytes(data)
    print(f"pulled {len(data)} bytes -> {local}")
    return 0


def unmangle(p):
    """Git Bash rewrites args like /data/x into C:/Program Files/Git/data/x (MSYS path
    conversion) unless MSYS_NO_PATHCONV=1. Undo that for goggles-side paths."""
    for pre in ("C:/Program Files/Git/", "C:\\Program Files\\Git\\"):
        if p.startswith(pre):
            return "/" + p[len(pre):].replace("\\", "/")
    return p


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default=IPFILE.read_text().strip() if IPFILE.exists() else None)
    ap.add_argument("--port", type=int, default=5556)
    ap.add_argument("--timeout", type=float, default=30)
    ap.add_argument("op", choices=["run", "push", "pull"])
    ap.add_argument("args", nargs="+")
    a = ap.parse_args()
    if not a.host:
        sys.exit("no host: pass --host or write the goggles' IP to " + str(IPFILE))
    if a.op == "run":
        sys.exit(run(a.host, a.port, " ".join(a.args), a.timeout))
    if a.op == "push":
        sys.exit(push(a.host, a.port, a.args[0], unmangle(a.args[1]), a.timeout))
    sys.exit(pull(a.host, a.port, unmangle(a.args[0]), a.args[1], a.timeout))
