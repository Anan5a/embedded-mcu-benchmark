#!/usr/bin/env python3
"""Build, flash and capture MCU benchmark output.

Usage:
    python3 scripts/run_bench.py                     # all envs
    python3 scripts/run_bench.py -e esp32dev-idf ... # selected envs
    python3 scripts/run_bench.py --no-upload -e ...  # build only

Each env's captured output is written to results/raw/<env>.csv.
The firmware prints a BENCH_END marker; the monitor is stopped after it.
"""

from __future__ import annotations

import argparse
import csv
import os
import re
import subprocess
import sys
import time
from pathlib import Path

try:
    import serial
    from serial.tools import list_ports
except ImportError:  # re-exec with PlatformIO's python, which bundles pyserial
    _pio_py = Path.home() / ".platformio" / "venv" / "bin" / "python3"
    if _pio_py.exists() and not os.environ.get("BENCH_PYSERIAL_REEXEC"):
        os.environ["BENCH_PYSERIAL_REEXEC"] = "1"
        os.execv(str(_pio_py), [str(_pio_py), *sys.argv])
    raise

ROOT = Path(__file__).resolve().parents[1]
RAW_DIR = ROOT / "results" / "raw"

RESULT_RE = re.compile(r"^RESULT,([^,]+),([^,]+),([0-9.]+),([^,]+)$")
CFG_RE = re.compile(r"^CFG,([^,]+),(.*)$")


def pio() -> str:
    override = os.environ.get("PIO")
    if override:
        return override
    local = Path.home() / ".platformio" / "venv" / "bin" / "pio"
    return str(local) if local.exists() else "pio"


def all_envs() -> list[str]:
    out = subprocess.run(
        [pio(), "project", "config", "--json-output"],
        cwd=ROOT, capture_output=True, text=True, check=True,
    ).stdout
    import json

    return sorted(
        section.removeprefix("env:")
        for section, _ in json.loads(out)
        if section.startswith("env:")
    )


def run_cmd(cmd: list[str]) -> None:
    subprocess.run(cmd, cwd=ROOT, check=True)


def find_port(explicit: str | None) -> str:
    if explicit:
        return explicit
    ports = [
        p.device for p in list_ports.comports()
        if p.device.startswith(("/dev/ttyACM", "/dev/ttyUSB", "COM"))
    ]
    if not ports:
        raise RuntimeError("no USB serial port found; pass --port")
    return ports[0]


def open_port(port: str, wait: float = 10.0) -> "serial.Serial":
    """Open the port, retrying while USB re-enumerates after reset."""
    deadline = time.time() + wait
    last = None
    while time.time() < deadline:
        try:
            ser = serial.Serial(port, 115200, timeout=0.2, rtscts=False,
                                dsrdtr=False)
            # Deassert DTR/RTS: on ESP32 USB Serial/JTAG these lines select
            # download mode, and holding them would keep the app stopped.
            ser.dtr = False
            ser.rts = False
            return ser
        except (serial.SerialException, OSError) as exc:
            last = exc
            time.sleep(0.3)
    raise RuntimeError(f"cannot open {port}: {last}")


def capture(port: str, timeout: float) -> list[str]:
    lines: list[str] = []
    deadline = time.time() + timeout
    ser = open_port(port)
    try:
        while time.time() < deadline:
            raw = ser.readline()
            if not raw:
                continue
            line = raw.decode("utf-8", errors="replace").replace("\x00", "")
            line = line.rstrip("\r\n")
            lines.append(line)
            if "BENCH_END" in line:
                break
    finally:
        ser.close()
    return lines


def parse(lines: list[str]) -> list[tuple[str, str, str, str, str]]:
    rows: list[tuple[str, str, str, str, str]] = []
    for line in lines:
        m = CFG_RE.match(line)
        if m:
            rows.append(("CFG", m.group(1), "", m.group(2), ""))
            continue
        m = RESULT_RE.match(line)
        if m:
            rows.append(("RESULT", m.group(1), m.group(2), m.group(3),
                         m.group(4)))
    return rows


def save(env: str, rows: list[tuple[str, str, str, str, str]]) -> Path:
    RAW_DIR.mkdir(parents=True, exist_ok=True)
    path = RAW_DIR / f"{env}.csv"
    with path.open("w", encoding="utf-8", newline="") as fh:
        writer = csv.writer(fh)
        writer.writerow(["env", "kind", "name", "metric", "value", "unit"])
        for kind, name, metric, value, unit in rows:
            writer.writerow([env, kind, name, metric, value, unit])
    return path


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("-e", "--env", action="append", dest="envs",
                    help="PlatformIO env (repeatable). Default: all.")
    ap.add_argument("--no-upload", action="store_true",
                    help="build only, do not flash/capture")
    ap.add_argument("--port", help="serial port (default: first USB port)")
    ap.add_argument("--timeout", type=float, default=120.0,
                    help="seconds to wait for BENCH_END (default 120)")
    args = ap.parse_args()

    envs = args.envs or all_envs()
    failures = 0

    for env in envs:
        print(f"==> {env}", flush=True)
        try:
            if args.no_upload:
                run_cmd([pio(), "run", "-e", env])
                continue
            port = find_port(args.port)
            upload = [pio(), "run", "-e", env, "-t", "upload"]
            if args.port:
                upload += ["--upload-port", args.port]
            run_cmd(upload)
            lines = capture(port, args.timeout)
            rows = parse(lines)
            if not any(r[0] == "RESULT" for r in rows):
                print("    no RESULT lines captured", flush=True)
                failures += 1
                continue
            path = save(env, rows)
            print(f"    {sum(1 for r in rows if r[0] == 'RESULT')} results "
                  f"-> {path.relative_to(ROOT)}", flush=True)
        except subprocess.CalledProcessError as exc:
            print(f"    command failed: {exc}", flush=True)
            failures += 1

    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
