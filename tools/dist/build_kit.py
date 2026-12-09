#!/usr/bin/env python3
"""Build the ROM-free "kit" that players use to build the game locally.

The kit holds everything needed to turn a player's own ROM into the game
without Python, CMake or a system compiler:

  build/      engine + game adapter objects and static libraries (release
              profile, compiled here from source; no ROM involved)
  src/        the few engine headers the generated code includes
  recompiler/ GenesisRecomp.exe and the game's recompiler inputs (*.toml)
  mingw64/    a minimal MinGW-w64 GCC (compile + link only) with its DLLs
  runtime/    files that go next to the built game (DLLs, launcher assets)
  kit.json    exact commands, with placeholders, for generate/compile/link

Nothing generated from the ROM is created or copied here: the ROM path given
to CMake does not exist, the generation rule never runs, and the objects of
generated sources are left out (the player's machine compiles them).

Usage (MSYS2 MinGW64 shell or with its bin on PATH):
  python tools/dist/build_kit.py --build-dir build/kit --out dist/kit
"""
import argparse
import concurrent.futures
import glob
import json
import os
import pathlib
import re
import shlex
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
GEN_MARKERS = ("generated/", "generation-stage/", "_generation.stamp", "genesisrecomp_generate_")


def log(msg):
    print(f"[kit] {msg}", flush=True)


def run(cmd, **kw):
    log(" ".join(str(c) for c in cmd) if isinstance(cmd, (list, tuple)) else cmd)
    return subprocess.run(cmd, check=True, **kw)


# --------------------------------------------------------------------------
# build.ninja parsing (enough for CMake's Ninja generator output)
def ninja_unescape(s):
    out, i = [], 0
    while i < len(s):
        c = s[i]
        if c == "$" and i + 1 < len(s):
            n = s[i + 1]
            if n in " :$":
                out.append(n)
                i += 2
                continue
        out.append(c)
        i += 1
    return "".join(out)


def split_ninja_paths(s):
    """Split a ninja path list on unescaped spaces."""
    parts, cur, i = [], [], 0
    while i < len(s):
        c = s[i]
        if c == "$" and i + 1 < len(s) and s[i + 1] in " :$":
            cur.append(s[i + 1])
            i += 2
            continue
        if c == " ":
            if cur:
                parts.append("".join(cur))
                cur = []
        else:
            cur.append(c)
        i += 1
    if cur:
        parts.append("".join(cur))
    return parts


def parse_ninja(path):
    text = pathlib.Path(path).read_text(encoding="utf-8", errors="replace")
    text = re.sub(r"\$\r?\n\s*", "", text)          # line continuations
    builds, cur = [], None
    for line in text.splitlines():
        if line.startswith("build "):
            head = line[6:]
            # split outputs / rule+inputs on the first unescaped ':'
            j = 0
            while True:
                j = head.index(":", j)
                if head[j - 1] != "$":
                    break
                j += 1
            outs = split_ninja_paths(head[:j])
            rest = head[j + 1:].strip()
            order = []
            if " || " in rest:
                rest, o = rest.split(" || ", 1)
                order = split_ninja_paths(o)
            implicit = []
            if " | " in rest:
                rest, imp = rest.split(" | ", 1)
                implicit = split_ninja_paths(imp)
            toks = split_ninja_paths(rest)
            cur = {"outs": outs, "rule": toks[0] if toks else "", "ins": toks[1:],
                   "implicit": implicit, "order": order, "vars": {}}
            builds.append(cur)
        elif cur is not None and line.startswith("  ") and "=" in line:
            k, v = line.strip().split("=", 1)
            cur["vars"][k.strip()] = v.strip()
        elif not line.startswith(" "):
            cur = None
    return builds


def is_gen(p):
    q = p.replace("\\", "/")
    return any(m in q for m in GEN_MARKERS)


def pacman_files(pkg, mingw):
    """Files of an MSYS2 package, as Windows paths under the MinGW prefix."""
    pacman = shutil.which("pacman") or str(mingw.parent / "usr/bin/pacman.exe")
    try:
        out = subprocess.run([pacman, "-Qql", pkg], capture_output=True, text=True, check=True).stdout
    except (OSError, subprocess.CalledProcessError):
        return []
    res = []
    for line in out.splitlines():
        if line.startswith("/mingw64/") and not line.endswith("/"):
            res.append(mingw / line[len("/mingw64/"):])
    return res


def package_of(paths, mingw):
    """Map MinGW files to their MSYS2 packages (name -> version)."""
    pacman = shutil.which("pacman") or str(mingw.parent / "usr/bin/pacman.exe")
    msys = ["/mingw64/" + p.relative_to(mingw).as_posix() for p in paths]
    owners = {}
    for i in range(0, len(msys), 200):
        r = subprocess.run([pacman, "-Qo", *msys[i:i + 200]], capture_output=True, text=True)
        for line in r.stdout.splitlines():
            m = re.search(r" is owned by (\S+) (\S+)$", line)
            if m:
                owners[m.group(1)] = m.group(2)
    return owners


# --------------------------------------------------------------------------
def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--build-dir", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--mingw", default=os.environ.get("MINGW_PREFIX_WIN") or "C:/msys64/mingw64")
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--reconfigure", action="store_true")
    a = ap.parse_args()

    mingw = pathlib.Path(a.mingw).resolve()
    bd = pathlib.Path(a.build_dir).resolve()
    out = pathlib.Path(a.out).resolve()
    title = json.loads((ROOT / "title.json").read_text(encoding="utf-8"))
    prog = title["programs"][0]
    target, prefix = prog["target"], prog["prefix"]
    gcc = mingw / "bin" / "gcc.exe"
    gxx = mingw / "bin" / "g++.exe"
    objdump = mingw / "bin" / "objdump.exe"

    run([sys.executable, str(ROOT / "tools/dist/apply_patches.py")])

    # 1. Configure (release profile, no IPO so objects link without LTO, no ROM)
    if a.reconfigure or not (bd / "build.ninja").exists():
        bd.mkdir(parents=True, exist_ok=True)
        run(["cmake", "-S", str(ROOT), "-B", str(bd), "-G", "Ninja",
             "-DCMAKE_BUILD_TYPE=Release", "-DGENESIS_BUILD_PROFILE=release",
             "-DGENESIS_NATIVE_IPO=OFF",
             f"-DCMAKE_C_COMPILER={gcc.as_posix()}", f"-DCMAKE_CXX_COMPILER={gxx.as_posix()}",
             f"-DGENESIS_BUILD_ROM={(bd / 'rom-not-included.bin').as_posix()}",
             f"-DGENESIS_BUILD_ROM_PREFIX={prefix}", f"-DGENESIS_BUILD_TARGETS={target}"])
    if (bd / "rom-not-included.bin").exists():
        sys.exit("refusing: a file exists at the placeholder ROM path")

    builds = parse_ninja(bd / "build.ninja")
    by_out = {}
    for b in builds:
        for o in b["outs"]:
            by_out[o] = b
    link = by_out.get(f"bin/{target}.exe")
    if not link:
        sys.exit("link statement not found")
    objs = link["ins"]
    gen_objs = [o for o in objs if is_gen(o)]
    rt_objs = [o for o in objs if not is_gen(o)]
    log(f"{len(rt_objs)} runtime objects, {len(gen_objs)} generated objects (built by players)")

    # 2. Prerequisites that do not involve generation (headers, libraries, tools)
    def expand(names, seen):
        res = []
        for n in names:
            if n in seen or is_gen(n):
                continue
            seen.add(n)
            b = by_out.get(n)
            if b and b["rule"] == "phony":
                res += expand(b["ins"] + b["implicit"] + b["order"], seen)
            else:
                res.append(n)
        return res

    pre = set()
    seen = set()
    for o in rt_objs:
        b = by_out[o]
        pre.update(expand(b["order"] + b["implicit"], seen))
    libs_rel = [t for t in shlex.split(link["vars"].get("LINK_LIBRARIES", ""), posix=True)
                if t.endswith(".a") and not os.path.isabs(t) and not re.match(r"^[A-Za-z]:", t)]
    pre.update(libs_rel)
    pre.add("GenesisRecomp.exe")
    pre = sorted(p for p in pre if p in by_out and not p.endswith(".obj"))
    run(["ninja", "-C", str(bd), *pre])

    # 3. Runtime objects, compiled with the exact commands CMake wrote
    def compile_one(o):
        cmd = subprocess.run(["ninja", "-C", str(bd), "-t", "commands", "-s", o],
                             capture_output=True, text=True, check=True).stdout.strip()
        r = subprocess.run(cmd, shell=True, cwd=bd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError(f"{o}\n{r.stdout}\n{r.stderr}")
        return o
    todo = [o for o in rt_objs if not (bd / o).exists()]
    log(f"compiling {len(todo)} runtime objects")
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        for _ in ex.map(compile_one, todo):
            pass

    # 4. Trial link without generated code: proves the command line and lists
    #    every library file the real link will read.
    flags = shlex.split(link["vars"].get("FLAGS", ""), posix=True) + \
        shlex.split(link["vars"].get("LINK_FLAGS", ""), posix=True)
    link_libs = shlex.split(link["vars"].get("LINK_PATH", ""), posix=True) + \
        shlex.split(link["vars"].get("LINK_LIBRARIES", ""), posix=True)
    trial = bd / "kit-trial-link.exe"
    rsp = bd / "kit-trial-link.rsp"
    rsp.write_text("\n".join(f'"{x}"' for x in rt_objs + link_libs), encoding="utf-8")
    def trial_link(extra):
        return subprocess.run([str(gxx), *flags, f"@{rsp}", *extra, "-o", str(trial), "-v",
                               "-Wl,--trace"], cwd=bd, capture_output=True, text=True)
    r = trial_link([])
    # The only undefined symbols allowed are the ones the generated code
    # provides; give them throwaway definitions for this trial only.
    missing = sorted(set(re.findall(r"undefined reference to `([^']+)'", r.stderr)))
    if missing:
        stub_c = bd / "kit-trial-stubs.c"
        stub_c.write_text("".join(f"char {m}[4096];\n" for m in missing), encoding="utf-8")
        run([str(gcc), "-c", str(stub_c), "-o", str(bd / "kit-trial-stubs.o")])
        r = trial_link([str(bd / "kit-trial-stubs.o")])
    if r.returncode or not trial.exists():
        sys.exit("trial link failed:\n" + r.stderr[-5000:])
    log(f"trial link ok; {len(missing)} symbols come from generated code: {' '.join(missing)}")
    traced = set()
    for line in (r.stdout + "\n" + r.stderr).splitlines():
        for m in re.finditer(r"([A-Za-z]:[\\/][^\s()\"']+\.(?:a|o|obj|lib))", line):
            traced.add(pathlib.Path(m.group(1)).resolve())

    # 5. Toolchain closure
    tc = out / "mingw64"   # must be named like the prefix: GCC relocates its sysroot to bin/../../mingw64
    files = set()

    def under_mingw(p):
        try:
            return pathlib.Path(p).resolve().relative_to(mingw)
        except ValueError:
            return None

    def prog_name(name):
        p = subprocess.run([str(gcc), f"-print-prog-name={name}"], capture_output=True,
                           text=True, check=True).stdout.strip()
        return pathlib.Path(p).resolve()

    exes = [mingw / "bin/gcc.exe", mingw / "bin/g++.exe", mingw / "bin/as.exe",
            mingw / "bin/ld.exe", prog_name("cc1"), prog_name("collect2")]
    for opt in ("lto-wrapper", "liblto_plugin.dll"):
        p = prog_name(opt) if opt.endswith(".exe") or "." not in opt else None
        if p and p.exists():
            exes.append(p)
    gcc_lib = pathlib.Path(subprocess.run([str(gcc), "-print-libgcc-file-name"],
                                          capture_output=True, text=True, check=True).stdout.strip()).resolve().parent
    if (gcc_lib / "liblto_plugin.dll").exists():
        exes.append(gcc_lib / "liblto_plugin.dll")
    system_dlls = set()

    def dll_closure(pe, acc):
        o = subprocess.run([str(objdump), "-p", str(pe)], capture_output=True, text=True).stdout
        for name in re.findall(r"DLL Name: (\S+)", o):
            cand = mingw / "bin" / name
            if cand.exists():
                if cand not in acc:
                    acc.add(cand)
                    dll_closure(cand, acc)
            else:
                system_dlls.add(name.lower())
        return acc

    tool_dlls = set()
    for e in exes:
        files.add(e)
        dll_closure(e, tool_dlls)
    files |= tool_dlls
    for p in traced:
        if under_mingw(p):
            files.add(p)
    for pat in ("crt*.o", "*.a"):
        for p in gcc_lib.glob(pat):
            files.add(p)
    # headers: C library + GCC builtin headers (generated code uses libc only)
    # Only the C runtime / Windows headers package, not every library's headers.
    hdr = pacman_files("mingw-w64-x86_64-headers", mingw)
    if not hdr:
        sys.exit("pacman is needed to list the mingw-w64 headers package")
    files.update(p for p in hdr if p.suffix == ".h" and p.exists())
    for x in (gcc_lib / "include").rglob("*.h"):
        files.add(x)
    for x in (gcc_lib / "include-fixed").rglob("*.h") if (gcc_lib / "include-fixed").exists() else []:
        files.add(x)
    if out.exists():
        shutil.rmtree(out)
    for f in sorted(files):
        rel = under_mingw(f)
        if rel is None:
            continue
        dst = tc / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(f, dst)
    log(f"toolchain: {len(files)} files")

    # 6. Engine objects and libraries
    for rel in rt_objs + libs_rel:
        dst = out / "build" / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(bd / rel, dst)

    # 7. Headers needed by generated code (engine runner headers) and
    #    build-dir include folders
    gen_stmt = by_out[gen_objs[0]]
    includes = shlex.split(gen_stmt["vars"].get("INCLUDES", ""), posix=True)
    inc_dirs = []
    for t in includes:
        d = t[2:] if t.startswith("-I") else None
        if t.startswith("-isystem"):
            continue
        if d:
            inc_dirs.append(pathlib.Path(d))
    for d in inc_dirs:
        try:
            rel = d.resolve().relative_to(ROOT)
            base = out / "src" / rel
        except ValueError:
            try:
                rel = d.resolve().relative_to(bd)
                base = out / "build" / rel
            except ValueError:
                continue
        if d.exists():
            for h in d.glob("*.h"):
                base.mkdir(parents=True, exist_ok=True)
                shutil.copy2(h, base / h.name)

    # 8. Recompiler and its inputs
    rec = out / "recompiler"
    (rec / "game").mkdir(parents=True, exist_ok=True)
    shutil.copy2(bd / "GenesisRecomp.exe", rec / "GenesisRecomp.exe")
    for d in dll_closure(bd / "GenesisRecomp.exe", set()):
        shutil.copy2(d, rec / d.name)
    gen_opts = (bd / f"{prefix}_generation_options.txt").read_text(encoding="utf-8").splitlines()
    gen_inputs = [l.split("=", 1)[1] for l in gen_opts if l.startswith("input=")]
    for i in gen_inputs:
        shutil.copy2(i, rec / "game" / pathlib.Path(i).name)
    gen_args = [l.split("=", 1)[1] for l in gen_opts if l.startswith("arg=")]
    # replace ROM and output dir with placeholders
    gen_args = ["{ROM}" if i == 0 else ("{STAGE}" if gen_args[i - 1] == "--output-dir" else x)
                for i, x in enumerate(gen_args)]

    # 9. Runtime files beside the game: DLL closure of the trial exe + extras
    rt = out / "runtime"
    rt.mkdir(parents=True, exist_ok=True)
    rt_dlls = dll_closure(trial, set())
    for extra in ("SDL3.dll", "libiconv-2.dll"):     # sdl2-compat loads SDL3 dynamically
        if (mingw / "bin" / extra).exists() and (mingw / "bin/SDL2.dll") in rt_dlls:
            rt_dlls.add(mingw / "bin" / extra)
            rt_dlls |= dll_closure(mingw / "bin" / extra, set())
    for d in sorted(rt_dlls):
        shutil.copy2(d, rt / d.name)
    post = (bd / "CMakeFiles" / f"{target}.dir" / "post-build.bat")
    # assets/docs staged by CMake's post-build: replay its plain copies
    if post.exists():
        for line in post.read_text(encoding="utf-8", errors="replace").splitlines():
            m = re.search(r"cmake\.exe -E copy_if_different (.+?) \|\|", line)
            if not m:
                continue
            toks = shlex.split(m.group(1), posix=True)
            srcs, dst = toks[:-1], pathlib.Path(toks[-1])
            try:
                rel = dst.resolve().relative_to((bd / "bin").resolve())
            except ValueError:
                continue
            for s in srcs:
                s = pathlib.Path(s)
                if s.suffix.lower() == ".dll":
                    continue
                to = rt / rel / s.name if (toks[-1].endswith("/") or s.name != dst.name) else rt / rel
                to.parent.mkdir(parents=True, exist_ok=True)
                if s.exists():
                    shutil.copy2(s, to)
            # remove-then-copy semantics are irrelevant for a fresh stage
    for junk in ("boxart_sonic1.tga",):
        for p in rt.rglob(junk):
            p.unlink()

    # 10. kit.json: commands with placeholders
    def mapp(p):
        pp = pathlib.Path(p)
        if not pp.is_absolute():
            return "{KIT}/build/" + p.replace("\\", "/")
        r = pp.resolve()
        for base, tag in ((mingw, "{KIT}/mingw64/"), (bd, "{KIT}/build/"), (ROOT, "{KIT}/src/")):
            try:
                return tag + r.relative_to(base).as_posix()
            except ValueError:
                pass
        return p

    def map_tok(t):
        for flag in ("-I", "-isystem"):
            if t.startswith(flag) and len(t) > len(flag):
                return flag + mapp(t[len(flag):])
        if t.startswith("-ffile-prefix-map="):
            return None
        if re.match(r"^[A-Za-z]:[\\/]", t) or t.startswith("/"):
            return mapp(t)
        return t

    def toks(var, stmt):
        r = []
        for t in shlex.split(stmt["vars"].get(var, ""), posix=True):
            m = map_tok(t)
            if m is not None:
                r.append(m)
        return r

    isys = []
    raw = shlex.split(gen_stmt["vars"].get("INCLUDES", ""), posix=True)
    for i, t in enumerate(raw):
        if t == "-isystem" and i + 1 < len(raw):
            isys += ["-isystem", mapp(raw[i + 1])]
    compile_args = toks("DEFINES", gen_stmt) + [t for t in toks("INCLUDES", gen_stmt)
                                                 if t != "-isystem" and not t.startswith("{KIT}/mingw64/include/SDL2")] \
        + toks("FLAGS", gen_stmt)
    gen_sources = []
    for o in gen_objs:
        src = by_out[o]["ins"][0]
        gen_sources.append({"source": pathlib.Path(src).name, "object": o.replace("\\", "/")})
    link_objs = []
    for o in objs:
        link_objs.append({"generated": is_gen(o), "path": o.replace("\\", "/")})
    kit = {
        "format": 1,
        "title": title.get("project"),
        "version": title.get("version"),
        "target": target,
        "prefix": prefix,
        "cartridge": prog.get("cartridge", {}),
        "generate": {"program": "{KIT}/recompiler/GenesisRecomp.exe", "cwd": "{KIT}/recompiler/game",
                     "args": gen_args},
        "compile": {"program": "{KIT}/mingw64/bin/gcc.exe",
                    "args": compile_args + ["-w", "-o", "{OBJ}", "-c", "{SRC}"],
                    "sources": gen_sources},
        "link": {"program": "{KIT}/mingw64/bin/g++.exe",
                 "args": [m for m in (map_tok(t) for t in flags) if m is not None],
                 "objects": link_objs,
                 "libraries": [m for m in (map_tok(t) for t in link_libs) if m is not None],
                 "output": f"{target}.exe"},
        "runtime_dir": "{KIT}/runtime",
        "system_dlls": sorted(system_dlls),
    }
    (out / "kit.json").write_text(json.dumps(kit, indent=2), encoding="utf-8")

    # 11. Licences of every redistributed MSYS2 package (toolchain + DLLs)
    shipped = [f for f in files if under_mingw(f)] + sorted(rt_dlls)
    owners = package_of(shipped, mingw)
    lic = out / "licenses" / "msys2"
    lic.mkdir(parents=True, exist_ok=True)
    pacman = shutil.which("pacman") or str(mingw.parent / "usr/bin/pacman.exe")
    rows = ["package\tversion\tlicense\tsource"]
    for pkg, ver in sorted(owners.items()):
        info = subprocess.run([pacman, "-Qi", pkg], capture_output=True, text=True).stdout
        m = re.search(r"^Licenses\s*:\s*(.+)$", info, re.M)
        short = pkg.replace("mingw-w64-x86_64-", "")
        base = re.search(r"^Base\s*:\s*(.+)$", info, re.M)
        base = base.group(1).strip() if base else "mingw-w64-" + short
        src = f"https://repo.msys2.org/mingw/sources/{base}-{ver}.src.tar.zst"
        rows.append(f"{pkg}\t{ver}\t{m.group(1).strip() if m else '?'}\t{src}")
        d = mingw / "share" / "licenses" / short
        if d.is_dir():
            shutil.copytree(d, lic / short, dirs_exist_ok=True)
    (lic / "packages.tsv").write_text("\n".join(rows) + "\n", encoding="utf-8")
    log(f"licences for {len(owners)} MSYS2 packages")
    log(f"kit written to {out}")


if __name__ == "__main__":
    main()
