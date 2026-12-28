#!/usr/bin/env python3
"""Build-time benchmark for this project (Windows, pioarduino hybrid build).

Two kinds of run:
  full  the whole chain: reinstall of the Arduino framework packages from the
        PlatformIO download cache, ESP-IDF compiled from source (about 2 000
        files), then the application (about 190 files). Triggered by deleting
        the project's sdkconfig.defaults, whose first line carries the hash
        pioarduino compares with custom_sdkconfig.
  app   only the application: .pio/build/<env> deleted, ESP-IDF kept.

Every output line of `pio run` gets a time stamp; the run is cut into phases at
the platform's own marker lines. A sampler records the total CPU load each
second (GetSystemTimes) and, if BOINC is installed, whether it computes.

Usage (from the project root, system Python, no extra modules):
  python tools/build_bench.py --label "7700 stock" --full 2 --app 3

The object cache (build_cache_dir in platformio.ini) is switched off for these
runs with S3_BUILD_CACHE=off (see tools/gzip_webui.py): with it every run after
the first would take its objects from the cache and measure the disk, not the
CPU. S3_RESCAN=1 has SCons search every file's headers again, as before its
header cache was switched on. Pass --cache to measure with both caches.
The include order of tools/include_order.py (since 17 Dec 2026) stays as the build
has it; S3_INCLUDE_ORDER=off in the environment measures with the full search path,
as the runs before that day did. Each result records which.

Results: a table on stdout; in .pio/build_bench/ the log of each run with time
stamps, its CPU load per second (.cpu.csv) and one JSON line per run.
Afterwards the framework packages hold the configuration of --env again, as
after any build of that environment.
"""

import argparse
import ctypes
import datetime
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import threading
import time
import winreg
from ctypes import wintypes
from pathlib import Path

PROJECT = Path(__file__).resolve().parent.parent
PIO = Path.home() / ".platformio" / "penv" / "Scripts" / "pio.exe"
BOINC_CMD = Path(r"C:\Program Files\BOINC\boinccmd.exe")
BOINC_DATA = Path(r"C:\ProgramData\BOINC")
OUT_DIR = PROJECT / ".pio" / "build_bench"

# Marker lines printed by pioarduino 61.04.00 / PlatformIO 6.
M_REINSTALL = "*** Reinstall Arduino framework ***"
M_IDF = "*** Compile Arduino IDF libs for"
M_COPIED = "*** Copied compiled"
M_APP = "*** Starting Arduino compile"
M_CACHE_OFF = "build cache: off"
R_COMPILING = re.compile(r"^(Compiling |Retrieved `)")     # built, or taken from the cache
R_RETRIEVED = re.compile(r"^Retrieved `")
R_LINKING = re.compile(r"^(Linking .*firmware\.elf|Retrieved `.*firmware\.elf')")
R_TOOK = re.compile(r"\[SUCCESS\] Took ([\d.]+) seconds")
R_DOWNLOAD = re.compile(r"^Downloading")
R_UNPACKED = re.compile(r"^Unpacking .*100%")
M_INSTALLED = "has been installed"


# ---------------------------------------------------------------- system info

def cpu_name():
    try:
        k = winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE,
                           r"HARDWARE\DESCRIPTION\System\CentralProcessor\0")
        return winreg.QueryValueEx(k, "ProcessorNameString")[0].strip()
    except OSError:
        return platform.processor()


def ram_gb():
    kb = ctypes.c_ulonglong(0)
    ctypes.windll.kernel32.GetPhysicallyInstalledSystemMemory(ctypes.byref(kb))
    return round(kb.value / 2**20)


def power_plan():
    try:
        out = subprocess.run(["powercfg", "/getactivescheme"], capture_output=True,
                             text=True, encoding="oem", errors="replace").stdout
        m = re.search(r"\(([^)]*)\)\s*$", out.strip())
        return m.group(1) if m else out.strip()
    except OSError:
        return "?"


def git_state():
    def git(*a):
        return subprocess.run(["git", *a], cwd=PROJECT, capture_output=True,
                              text=True).stdout.strip()
    dirty = bool(git("status", "--porcelain", "--", "src", "include", "lib",
                     "platformio.ini", "partitions_custom.csv", "web"))
    return git("rev-parse", "--short", "HEAD") + ("+" if dirty else "")


def busy_processes():
    out = subprocess.run(["tasklist", "/fo", "csv", "/nh"], capture_output=True,
                         text=True, errors="replace").stdout
    names = [l.split('","')[0].strip('"').lower() for l in out.splitlines() if l]
    watch = ("pio.exe", "xtensa-esp32s3-elf-g++.exe", "xtensa-esp32s3-elf-gcc.exe",
             "cc1plus.exe", "cc1.exe", "ninja.exe")
    return sorted({n for n in names if n in watch})


def boinc_executing():
    """Number of BOINC tasks computing now; None if BOINC is not there."""
    if not BOINC_CMD.exists():
        return None
    try:
        out = subprocess.run([str(BOINC_CMD), "--get_tasks"], cwd=BOINC_DATA,
                             capture_output=True, text=True, timeout=10).stdout
    except (OSError, subprocess.TimeoutExpired):
        return None
    return out.count("active_task_state: EXECUTING")


# ---------------------------------------------------------------- sampler

class FILETIME(ctypes.Structure):
    _fields_ = [("lo", wintypes.DWORD), ("hi", wintypes.DWORD)]


def system_times():
    idle, kern, user = FILETIME(), FILETIME(), FILETIME()
    ctypes.windll.kernel32.GetSystemTimes(ctypes.byref(idle), ctypes.byref(kern),
                                          ctypes.byref(user))
    v = lambda f: (f.hi << 32) | f.lo
    return v(idle), v(kern), v(user)


class Sampler(threading.Thread):
    """Total CPU load once a second, BOINC state every 10 s."""

    def __init__(self, t0):
        super().__init__(daemon=True)
        self.t0 = t0
        self.cpu = []        # (t, percent)
        self.boinc = []      # (t, executing tasks)
        self.stop = threading.Event()

    def run(self):
        last = system_times()
        n = 0
        while not self.stop.wait(1.0):
            now = system_times()
            di, dk, du = (now[i] - last[i] for i in range(3))
            last = now
            total = dk + du          # kernel time includes idle time
            if total:
                self.cpu.append((time.perf_counter() - self.t0, 100.0 * (1 - di / total)))
            if n % 10 == 0:
                b = boinc_executing()
                if b is not None:
                    self.boinc.append((time.perf_counter() - self.t0, b))
            n += 1


# ---------------------------------------------------------------- one run

def prepare(kind, env):
    build = PROJECT / ".pio" / "build" / env
    if build.exists():
        shutil.rmtree(build)
    if kind == "full":
        sdk = PROJECT / "sdkconfig.defaults"
        if sdk.exists():
            sdk.unlink()


def run_pio(env, log_path, cache):
    """Runs `pio run -e env`; returns [(t, line)], exit code, t_end."""
    cmd = [str(PIO), "run", "-e", env]
    child_env = dict(os.environ, PYTHONUNBUFFERED="1", PYTHONUTF8="1")
    child_env.pop("S3_BUILD_CACHE", None)
    child_env.pop("S3_RESCAN", None)
    if not cache:
        child_env["S3_BUILD_CACHE"] = "off"
        child_env["S3_RESCAN"] = "1"
    lines = []
    t0 = time.perf_counter()
    sampler = Sampler(t0)
    sampler.start()
    with open(log_path, "w", encoding="utf-8") as log:
        p = subprocess.Popen(cmd, cwd=PROJECT, env=child_env, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT)
        for raw in p.stdout:
            t = time.perf_counter() - t0
            line = raw.decode("utf-8", "replace").rstrip("\r\n")
            lines.append((t, line))
            log.write(f"{t:9.3f}  {line}\n")
        rc = p.wait()
    t_end = time.perf_counter() - t0
    sampler.stop.set()
    sampler.join()
    return lines, rc, t_end, sampler


def first(lines, pred, after=0.0):
    for t, l in lines:
        if t >= after and pred(l):
            return t
    return None


def last(lines, pred):
    hit = None
    for t, l in lines:
        if pred(l):
            hit = t
    return hit


def phases(kind, lines, t_end):
    """[(name, start, end, compiled files)] cut at the marker lines."""
    def count(a, b):
        return sum(1 for t, l in lines if a <= t < b and R_COMPILING.match(l))

    took = first(lines, lambda l: R_TOOK.search(l) is not None)
    link = last(lines, lambda l: R_LINKING.match(l) is not None)
    if kind == "full":
        t_re = first(lines, lambda l: M_REINSTALL in l)
        t_idf = first(lines, lambda l: M_IDF in l)
        t_cp = first(lines, lambda l: M_COPIED in l)
        t_app = first(lines, lambda l: M_APP in l)
        if None in (t_re, t_idf, t_cp, t_app, link, took):
            return None
        # The libs package is the last one unpacked before the ESP-IDF compile.
        # PlatformIO unpacks into <cache_dir>/tmp and then copies the tree into
        # the packages folder, file by file.
        t_unp = last([x for x in lines if x[0] < t_idf], lambda l: R_UNPACKED.match(l))
        t_inst = first(lines, lambda l: M_INSTALLED in l, after=t_unp or t_idf)
        t_cc = first(lines, lambda l: R_COMPILING.match(l) is not None, after=t_idf)
        if None in (t_unp, t_inst, t_cc):
            return None
        cuts = [("start-up", 0.0, t_re),
                ("delete + unpack pkgs", t_re, t_unp),
                ("copy pkgs into place", t_unp, t_inst),
                ("configure ESP-IDF", t_inst, t_cc),
                ("compile ESP-IDF", t_cc, t_cp),
                ("compile application", t_cp, link),
                ("link, image", link, took),
                ("finish", took, t_end)]
    else:
        t_c = first(lines, lambda l: R_COMPILING.match(l) is not None)
        if None in (t_c, link, took):
            return None
        cuts = [("start-up", 0.0, t_c), ("compile application", t_c, link),
                ("link, image", link, took), ("finish", took, t_end)]
    return [(n, a, b, count(a, b)) for n, a, b in cuts]


def mean_cpu(samples, a, b):
    v = [p for t, p in samples if a < t <= b + 0.5]
    return sum(v) / len(v) if v else None


# ---------------------------------------------------------------- main

def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--env", default="rgb800c")
    ap.add_argument("--full", type=int, default=2, help="number of full runs")
    ap.add_argument("--app", type=int, default=3, help="number of application-only runs")
    ap.add_argument("--label", default="", help="free text, e.g. CPU and power profile")
    ap.add_argument("--cache", action="store_true",
                    help="leave the object and header caches on (default: off)")
    ap.add_argument("--force", action="store_true",
                    help="run even if a build or BOINC task is active")
    a = ap.parse_args()

    if os.name != "nt":
        sys.exit("Windows only.")
    if not PIO.exists():
        sys.exit(f"{PIO} not found.")
    pkg = os.environ.get("PLATFORMIO_PACKAGES_DIR", "")
    if not pkg:
        sys.exit("PLATFORMIO_PACKAGES_DIR is not set; a build with another packages "
                 "folder would empty .pio/build of every environment.")
    busy = busy_processes()
    boinc = boinc_executing()
    if (busy or boinc) and not a.force:
        sys.exit(f"Not quiet: processes {busy}, BOINC tasks computing: {boinc}. "
                 "Close them or pause BOINC, or pass --force.")

    info = {
        "label": a.label, "env": a.env, "commit": git_state(),
        "cpu": cpu_name(), "threads": os.cpu_count(), "ram_gb": ram_gb(),
        "power_plan": power_plan(), "os": platform.version(), "packages": pkg,
        "build_cache": "on" if a.cache else "off",
        "include_order": "off" if os.environ.get("S3_INCLUDE_ORDER", "").lower() == "off" else "on",
    }
    print(f"{info['cpu']}, {info['threads']} threads, {info['ram_gb']} GB, "
          f"plan '{info['power_plan']}', commit {info['commit']}, env {a.env}, "
          f"build cache {info['build_cache']}, include order {info['include_order']}")
    if a.label:
        print(f"label: {a.label}")

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    results = []
    plan = ["full"] * a.full + ["app"] * a.app
    for i, kind in enumerate(plan, 1):
        prepare(kind, a.env)
        log_path = OUT_DIR / f"{stamp}_{i}_{kind}.log"
        print(f"\n[{i}/{len(plan)}] {kind} run, log {log_path.name} ...", flush=True)
        started = datetime.datetime.now().isoformat(timespec="seconds")
        lines, rc, t_end, smp = run_pio(a.env, log_path, a.cache)
        ph = phases(kind, lines, t_end)
        downloads = sum(1 for _, l in lines if R_DOWNLOAD.match(l))
        retrieved = sum(1 for _, l in lines if R_RETRIEVED.match(l))
        boinc_max = max((b for _, b in smp.boinc), default=None)
        rec = dict(info, kind=kind, run=i, started=started, exit_code=rc,
                   total_s=round(t_end, 1), downloads=downloads, boinc_max=boinc_max,
                   retrieved=retrieved,
                   cpu_mean=round(mean_cpu(smp.cpu, 0, t_end) or 0, 1),
                   phases=[{"name": n, "s": round(b - s, 1), "files": f,
                            "cpu": round(mean_cpu(smp.cpu, s, b) or 0, 1)}
                           for n, s, b, f in (ph or [])])
        results.append(rec)
        with open(OUT_DIR / "results.jsonl", "a", encoding="utf-8") as f:
            f.write(json.dumps(rec) + "\n")
        with open(log_path.with_suffix(".cpu.csv"), "w", encoding="utf-8") as f:
            f.write("t_s,cpu_percent\n")
            f.writelines(f"{t:.1f},{c:.1f}\n" for t, c in smp.cpu)

        state = "ok" if rc == 0 else f"FAILED (exit {rc})"
        print(f"  {state}, total {t_end:.1f} s, mean CPU load {rec['cpu_mean']} %")
        if not a.cache and not any(M_CACHE_OFF in l for _, l in lines):
            print("  note: the build did not confirm 'build cache: off' - cache hits possible")
        if retrieved:
            print(f"  note: {retrieved} files came from the object cache"
                  + ("" if a.cache else " although it should be off - not comparable"))
        if downloads:
            print(f"  note: {downloads} download(s) - network time is included")
        if boinc_max:
            print(f"  note: BOINC computed during the run ({boinc_max} tasks) - not comparable")
        if ph is None:
            print("  phases not found in the output")
        for p in rec["phases"]:
            print(f"  {p['name']:<22} {p['s']:7.1f} s  {p['files']:5d} files  "
                  f"CPU {p['cpu']:5.1f} %")
        if rc != 0:
            break

    print("\nSummary")
    for kind in ("full", "app"):
        t = [r["total_s"] for r in results if r["kind"] == kind and r["exit_code"] == 0]
        if t:
            print(f"  {kind:<5} " + ", ".join(f"{x:.1f}" for x in t) + " s")
    print(f"Results appended to {OUT_DIR / 'results.jsonl'}")


if __name__ == "__main__":
    main()
