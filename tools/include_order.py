#!/usr/bin/env python3
"""Shortens the compiler's search for headers: ESP-IDF include directories this firmware
never uses go to the end of the search path (-idirafter), behind the compiler's own headers.

    extra_scripts = pre:tools/include_order.py   in platformio.ini: before every build
    python tools/include_order.py --update       from the project folder: renews the list

Why. Every compile command of the Arduino build gets about 450 -I directories, nearly all
from the Arduino libs package (framework-arduinoespressif32-libs/<mcu>/include/...). For
each #include <...> GCC tries them in order until the file turns up, and a header of the
toolchain such as <string.h> or <vector> - 43 % of all inclusions - only after all of them.
Every miss is a failed file open in the Windows kernel, about 16 million per application
build, and Windows manages only about 0.8-1 million a second system-wide, however many
cores there are: on a Ryzen 9 9950X 32 compilers ran at once and the CPU was 24 % busy
(17 Dec 2026). Only about 150 of the 475 directories ever deliver a header to this
firmware. With just those, the 192 application files compiled in 22.3 s instead of 54.6 s,
and the objects were the same byte for byte.

What moves. A directory of the libs package that is not in tools/include_dirs_used.txt
and none of whose files exists under the same name in any other directory of the search
path or among the compiler's own headers. A file from there can be found in that one place
only, so moving the directory cannot change which file an #include finds, whether the list
is up to date or not. The list only decides the speed: a header from a moved directory is
still found, after the long search. Everything else keeps its place and its order. Should
a compile command ever carry other search options (-isystem, -iquote, -include ...), that
command keeps its path as it is. Headers found behind -idirafter count as system headers:
their warnings are not shown, and -MMD leaves them out of its .d files (SCons does not read
those; its own header scanner uses CPPPATH, which is not changed). They are not made
extern "C" in C++ (checked with this toolchain).

The include flags are not part of SCons' build signature ($( ... $) in _CPPINCFLAGS), so
switching this on or off rebuilds nothing, and objects from the build cache stay valid.
S3_INCLUDE_ORDER=off in the environment builds with the full path as before.

--update builds the compile database (pio run -t compiledb, with the full path; into a
temporary folder, the project gets no compile_commands.json), runs every command once with
-M to list the headers it uses and writes the directories of the libs package that deliver
at least one. Run it after an update of the platform, or when a new library or ESP-IDF
header comes in; until then such headers only cost speed. --env picks the environment
(default rgb800c; give it more than once for the union of several).

Only the Python standard library is used.
"""
import collections
import os
import re
import subprocess
import sys

LIST = os.path.join("tools", "include_dirs_used.txt")
LIBS = re.compile(r"^(.*?/framework-arduinoespressif32-libs/[^/]+/include)(?:/(.+))?$", re.I)
OTHER_SEARCH = re.compile(r"(^|\s)(-isystem|-idirafter|-iquote|-iprefix|-iwithprefix|-include|"
                          r"-imacros|-nostdinc|--sysroot|-I-)")


def norm(path, base):
    """Absolute, normalised, with forward slashes."""
    path = str(path).replace("\\", "/")
    if not re.match(r"^([A-Za-z]:)?/", path):
        path = base.replace("\\", "/") + "/" + path
    return os.path.normpath(path).replace("\\", "/")


def libs_key(path):
    """'esp_libc/platform_include' for a directory of the libs package, else None."""
    m = LIBS.match(path)
    if not m:
        return None
    return (m.group(2) or ".").lower()


def read_list(project):
    try:
        with open(os.path.join(project, LIST), encoding="utf8") as f:
            return {l.strip().lower() for l in f if l.strip() and not l.startswith("#")}
    except OSError:
        return None


def system_dirs(compiler, env_vars):
    """The compiler's own include directories, as 'g++ -v' lists them."""
    out = subprocess.run([compiler, "-xc++", "-E", "-v", "-"], input=b"", capture_output=True,
                         env=env_vars, check=True).stderr.decode("utf8", "replace")
    if "End of search list." not in out:
        raise RuntimeError("no search list from " + compiler)
    part = out.split("#include <...> search starts here:")[-1].split("End of search list.")[0]
    return [l.strip() for l in part.splitlines() if l.strip()]


class Order:
    """Turns the -I flags of one command into -I + -idirafter; remembers every answer."""

    def __init__(self, project, used, sysdirs):
        self.project = project
        self.used = used
        self.sysdirs = [norm(d, project) for d in sysdirs]
        self.names = {}         # directory -> its files, relative to it, lower case
        self.done = {}          # flags -> new flags
        self.reported = False

    def files(self, d):
        n = self.names.get(d)
        if n is None:
            n = set()
            for dp, _, fn in os.walk(d):
                rel = os.path.relpath(dp, d).replace("\\", "/")
                for f in fn:
                    n.add((f if rel == "." else rel + "/" + f).lower())
            self.names[d] = n
        return n

    def __call__(self, items):
        key = tuple(str(x) for x in items)
        r = self.done.get(key)
        if r is None:
            r = self.done[key] = self.reorder(key)
        return r

    def reorder(self, items):
        dirs = {x: norm(x[2:], self.project) for x in items if x.startswith("-I")}
        cand = [d for d in dict.fromkeys(dirs.values())
                if libs_key(d) is not None and libs_key(d) not in self.used]
        if not cand:
            return list(items)
        count = collections.Counter()
        for d in set(dirs.values()) | set(self.sysdirs):
            count.update(self.files(d))
        movable = {d for d in cand if all(count[n] == 1 for n in self.files(d))}
        if not movable:
            return list(items)
        kept = [x for x in items if dirs.get(x) not in movable]
        moved = ["-idirafter" + x[2:] for x in items if dirs.get(x) in movable]
        if not self.reported:
            self.reported = True
            print("include order: %d of %d directories behind the compiler's own headers "
                  "(tools/include_order.py)" % (len(moved), len(dirs)))
        if kept and kept[-1] == "$)":
            return kept[:-1] + moved + ["$)"]
        return kept + moved


def install(env, project, used):
    """Replaces SCons' _CPPINCFLAGS; every environment cloned later inherits it."""
    state = {}
    plain = {}      # id(env) -> True if its flags carry other search options

    def include_flags(prefix, items, suffix, env_, f=lambda x: x, target=None, source=None):
        out = env_["_concat"](prefix, items, suffix, env_, f, target, source,
                              affect_signature=False)
        if not out:
            return out
        try:
            order = state.get("order")
            if order is None:
                compiler = env_.WhereIs(env_.subst("$CXX"))
                if not compiler:
                    print("include order: as given, compiler %s not found" % env_.subst("$CXX"))
                    order = False
                else:
                    order = Order(project, used, system_dirs(compiler, env_["ENV"]))
                state["order"] = order
            if order is False:
                return out
            k = id(env_)
            if k not in plain:
                plain[k] = bool(OTHER_SEARCH.search(
                    env_.subst("$CCFLAGS $CFLAGS $CXXFLAGS $ASFLAGS $ASPPFLAGS")))
            return out if plain[k] else order(out)
        except Exception as e:  # never break a build over a speed-up
            if not state.get("failed"):
                state["failed"] = True
                print("include order: as given (%s: %s)" % (type(e).__name__, e))
            return out

    env.Replace(_s3_include_flags=include_flags,
                _CPPINCFLAGS="${_s3_include_flags(INCPREFIX, CPPPATH, INCSUFFIX, __env__, "
                             "RDirs, TARGET, SOURCE)}")


# ---------------------------------------------------------------- --update

def update(project, envs):
    import json
    import shlex
    import tempfile
    import time
    from concurrent.futures import ThreadPoolExecutor

    scripts = "Scripts" if os.name == "nt" else "bin"
    pio = os.path.join(os.path.expanduser("~"), ".platformio", "penv", scripts,
                       "pio.exe" if os.name == "nt" else "pio")
    headers, libdirs, nfiles, failed = set(), set(), 0, 0
    with tempfile.TemporaryDirectory(prefix="include_order_") as tmp:
        for e in envs:
            db = os.path.join(tmp, e + ".json")
            child = dict(os.environ, S3_INCLUDE_ORDER="off", S3_COMPILEDB_PATH=db, PYTHONUTF8="1")
            print("compile database of %s ..." % e, flush=True)
            r = subprocess.run([pio, "run", "-e", e, "-t", "compiledb"], cwd=project, env=child,
                               capture_output=True, text=True, errors="replace")
            if r.returncode or not os.path.isfile(db):
                print(r.stdout[-3000:], r.stderr[-3000:])
                sys.exit("pio run -t compiledb failed for %s" % e)
            with open(db, encoding="utf8") as f:
                entries = json.load(f)
            # the database writes Windows paths with backslashes and quoted defines as \"
            argv = [shlex.split(x["command"].replace('\\"', "\x01").replace("\\", "/")
                                .replace("\x01", '\\"')) for x in entries]
            bins = {os.path.dirname(a[0]) for a in argv if "/" in a[0]}
            jobs = []
            for i, (x, a) in enumerate(zip(entries, argv)):
                if "/" not in a[0]:
                    found = [os.path.join(b, a[0] + ".exe") for b in bins
                             if os.path.isfile(os.path.join(b, a[0] + ".exe"))]
                    a[0] = found[0] if found else a[0]
                if "-o" in a:
                    j = a.index("-o")
                    del a[j:j + 2]
                a = [y for y in a if y not in ("-c", "-MMD")]
                base = x.get("directory") or project
                libdirs.update(norm(y[2:], base) for y in a if y.startswith("-I") and LIBS.match(norm(y[2:], base)))
                dep = os.path.join(tmp, "%s_%d.d" % (e, i))
                rsp = os.path.join(tmp, "%s_%d.rsp" % (e, i))
                with open(rsp, "w", encoding="utf8") as f:
                    for y in a[1:] + ["-M", "-MF", dep]:
                        f.write('"' + y.replace("\\", "\\\\").replace('"', '\\"') + '"\n')
                jobs.append(([a[0], "@" + rsp], base, dep))
            print("listing the headers of %d files ..." % len(jobs), flush=True)
            t = time.perf_counter()

            def run(job):
                cmd, cwd, dep = job
                try:
                    p = subprocess.run(cmd, cwd=cwd, capture_output=True)
                except OSError as err:
                    return 1, cwd, dep, str(err).encode()
                return p.returncode, cwd, dep, p.stderr[-300:]

            with ThreadPoolExecutor(8) as ex:   # 8 at once were faster than 32 (17 Dec 2026)
                for rc, cwd, dep, err in ex.map(run, jobs):
                    nfiles += 1
                    if rc or not os.path.isfile(dep):
                        failed += 1
                        print("  failed:", err.decode("utf8", "replace").strip()[-200:])
                        continue
                    with open(dep, encoding="utf8", errors="replace") as f:
                        txt = f.read().replace("\\\n", " ").replace("\\ ", "\x01")
                    body = txt.split(": ", 1)[1] if ": " in txt else txt
                    headers.update(norm(h.replace("\x01", " "), cwd).lower() for h in body.split())
            print("  %.1f s" % (time.perf_counter() - t))
    libset = {d.lower() for d in libdirs}
    used = set()
    for h in headers:
        p = h
        while True:
            p = p.rsplit("/", 1)[0] if "/" in p else ""
            if not p or p.endswith(":"):
                break
            if p in libset:
                used.add(libs_key(p))
    keys = sorted(k for k in used if k)
    path = os.path.join(project, LIST)
    with open(path, "w", encoding="utf8", newline="\n") as f:
        f.write("# Directories of the Arduino libs package (framework-arduinoespressif32-libs/<mcu>/\n"
                "# include/...) that deliver at least one header to this firmware. Written by\n"
                "# python tools/include_order.py --update on %s: environment %s, %d files,\n"
                "# %d headers, %d of %d directories. See tools/include_order.py.\n"
                % (time.strftime("%d %b %Y"), ", ".join(envs), nfiles, len(headers), len(keys),
                   len(libset)))
        f.write("\n".join(keys) + "\n")
    print("%s: %d of %d directories of the libs package deliver a header (%d files, %d headers%s)"
          % (LIST, len(keys), len(libset), nfiles, len(headers),
             ", %d failed" % failed if failed else ""))
    if failed:
        sys.exit(1)


try:
    Import("env")  # noqa: F821
    project = env.subst("$PROJECT_DIR")  # noqa: F821
    if os.environ.get("S3_COMPILEDB_PATH"):
        env.Replace(COMPILATIONDB_PATH=os.environ["S3_COMPILEDB_PATH"])  # noqa: F821
    if os.environ.get("S3_INCLUDE_ORDER", "").lower() == "off":
        print("include order: as given (S3_INCLUDE_ORDER=off)")
    else:
        used = read_list(project)
        if used is None:
            print("include order: as given, %s is missing" % LIST)
        else:
            install(env, project, used)  # noqa: F821
except NameError:
    # Run by hand.
    if __name__ == "__main__":
        import argparse
        ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
        ap.add_argument("--update", action="store_true", help="renew " + LIST)
        ap.add_argument("--env", action="append", help="environment (default rgb800c)")
        a = ap.parse_args()
        if not a.update:
            ap.print_help()
            sys.exit(0)
        here = os.path.dirname(os.path.abspath(__file__))
        update(os.path.dirname(here), a.env or ["rgb800c"])
