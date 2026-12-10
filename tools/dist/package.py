#!/usr/bin/env python3
"""Assemble the Windows release zip from the kit (see build_kit.py).

  python tools/dist/package.py --kit dist/kit --out dist [--gpl-sources]

Output:
  dist/PicaPauRecomp-v<version>-windows-x64.zip   the release players download
  dist/PicaPauRecomp-v<version>-toolchain-sources.zip   (--gpl-sources) the exact
      MSYS2 source packages of the bundled GPL/LGPL toolchain and DLLs
  dist/SHA256SUMS.txt

The packager refuses to produce a zip that holds the ROM, a file of the ROM's
size, a file with a Mega Drive cartridge header, or code generated from it.
"""
import argparse
import hashlib
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import urllib.request
import zipfile
import zlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
GEN_NAME = re.compile(r"^picapau(_part\d\d\.c|_dispatch\.c|_decls\.h|_layout\.c|_cycles\.c|_code\.txt)(\.o|\.obj)?$", re.I)
ROM_EXT = {".md", ".bin", ".gen", ".smd", ".sms", ".32x"}


def log(m):
    print(f"[package] {m}", flush=True)


def find_csc():
    windir = os.environ.get("WINDIR", r"C:\Windows")
    for fw in ("Framework64", "Framework"):
        p = pathlib.Path(windir) / "Microsoft.NET" / fw / "v4.0.30319" / "csc.exe"
        if p.exists():
            return p
    sys.exit("csc.exe (.NET Framework 4) not found")


def barrier(stage, cart):
    """Refuse anything that is or comes from the ROM."""
    bad = []
    rom_size = int(cart["size"])
    rom_crc = int(cart["crc32"], 16)
    rom_sha = cart["sha256"].lower()
    for f in stage.rglob("*"):
        if not f.is_file():
            continue
        rel = f.relative_to(stage).as_posix()
        size = f.stat().st_size
        if GEN_NAME.search(f.name) or "/generated/" in "/" + rel:
            bad.append(f"{rel}: looks like code generated from the ROM")
        if size == rom_size:
            bad.append(f"{rel}: has the ROM's exact size")
        if f.suffix.lower() in ROM_EXT and size >= 128 * 1024:
            bad.append(f"{rel}: ROM-like file")
        data = f.read_bytes()
        if len(data) >= 0x200 and data[0x100:0x104] == b"SEGA":
            bad.append(f"{rel}: has a Mega Drive cartridge header")
        if (zlib.crc32(data) & 0xFFFFFFFF) == rom_crc or hashlib.sha256(data).hexdigest() == rom_sha:
            bad.append(f"{rel}: is the ROM")
        if f.suffix.lower() in (".zip", ".7z", ".rar"):
            bad.append(f"{rel}: nested archive (not allowed)")
    if bad:
        sys.exit("REFUSING TO PACKAGE:\n  " + "\n  ".join(bad))
    log("barrier: no ROM, ROM-sized file, cartridge image or generated code")


def copy(src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dst)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--kit", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--gpl-sources", action="store_true")
    a = ap.parse_args()
    kit = pathlib.Path(a.kit).resolve()
    out = pathlib.Path(a.out).resolve()
    meta = json.loads((kit / "kit.json").read_text(encoding="utf-8"))
    ver = meta["version"]
    name = f"PicaPauRecomp-v{ver}-windows-x64"
    stage = out / name
    if stage.exists():
        shutil.rmtree(stage)
    stage.mkdir(parents=True)

    # Launcher
    # Version record (Properties > Details) and manifest: csc writes the
    # VERSIONINFO resource from these assembly attributes.
    nums = ".".join((ver.split("-")[0].split(".") + ["0", "0", "0"])[:4])
    info = out / "PicaPauLauncher.AssemblyInfo.cs"
    info.write_text(
        "using System.Reflection;\n"
        '[assembly: AssemblyTitle("PicaPauRecomp setup launcher")]\n'
        '[assembly: AssemblyDescription("Builds the native PC version of Ferias Frustradas do Pica-Pau from your own ROM, then starts it")]\n'
        '[assembly: AssemblyCompany("PicaPauRecomp project")]\n'
        '[assembly: AssemblyProduct("PicaPauRecomp")]\n'
        '[assembly: AssemblyCopyright("Open source; see LICENSE.txt. No game data included.")]\n'
        f'[assembly: AssemblyVersion("{nums}")]\n'
        f'[assembly: AssemblyFileVersion("{nums}")]\n'
        f'[assembly: AssemblyInformationalVersion("{ver}")]\n', encoding="utf-8")
    run = [str(find_csc()), "-nologo", "-target:winexe", "-optimize",
           f"-out:{stage / 'PicaPauRecomp.exe'}", "-r:System.Web.Extensions.dll",
           f"-win32manifest:{ROOT / 'tools/dist/launcher/PicaPauLauncher.manifest'}",
           str(ROOT / "tools/dist/launcher/PicaPauLauncher.cs"), str(info)]
    ico = ROOT / "tools/dist/launcher/icon.ico"
    if ico.exists():
        run.insert(4, f"-win32icon:{ico}")
    run = [x.replace("/", chr(92)) if i else x for i, x in enumerate(run)]   # csc wants Windows paths
    log(" ".join(run))
    subprocess.run(run, check=True)

    # Kit (licences go to the top-level licenses/ folder instead)
    shutil.copytree(kit, stage / "kit", ignore=shutil.ignore_patterns("licenses"))
    copy(ROOT / "recomplauncher.json", stage / "recomplauncher.json")
    for doc in ("README.md", "README.pt-BR.md", "LICENSE", "THIRD-PARTY-NOTICES.md"):
        if (ROOT / doc).exists():
            copy(ROOT / doc, stage / (doc + ".txt" if doc == "LICENSE" else doc))

    lic = stage / "licenses"
    shutil.copytree(kit / "licenses", lic, dirs_exist_ok=True)
    eng = ROOT / "segagenesisrecomp"
    for src, dst in [
        (eng / "LICENSE.md", "segagenesisrecomp/LICENSE.md"),
        (eng / "LICENSE-recompiler", "segagenesisrecomp/LICENSE-recompiler"),
        (eng / "THIRD-PARTY-LICENSES.md", "segagenesisrecomp/THIRD-PARTY-LICENSES.md"),
        (eng / "runner/external/ymfm/LICENSE", "ymfm/LICENSE"),
        (eng / "runner/external/superzazu/LICENSE", "superzazu-z80/LICENSE"),
        (eng / "runner/external/clowncommon/LICENCE.txt", "clowncommon/LICENCE.txt"),
        (eng / "runner/external/minicoro/LICENSE", "minicoro/LICENSE"),
        (eng / "external/recomp-net/LICENSE", "recomp-net/LICENSE"),
        (eng / "external/shared-cores/recomp-persistence-core/third_party/zlib/LICENSE", "zlib/LICENSE"),
        (ROOT / "recomp-ui/LICENSE", "recomp-ui/LICENSE"),
        (ROOT / "recomp-ui/assets/common/fonts/NOTICE.md", "recomp-ui/fonts-NOTICE.md"),
        (ROOT / "recomp-ui/assets/common/img/NOTICE.md", "recomp-ui/images-NOTICE.md"),
    ]:
        if src.exists():
            copy(src, lic / dst)
        else:
            log(f"note: licence file not found: {src}")
    # Third-party licences recomp-ui keeps next to its vendored code
    for p in (ROOT / "recomp-ui").rglob("*"):
        if p.is_file() and re.match(r"(LICEN[CS]E|COPYING)(\..*)?$", p.name, re.I) and "third_party" in p.as_posix():
            copy(p, lic / "recomp-ui" / p.relative_to(ROOT / "recomp-ui"))

    (stage / "portable.txt.example").write_text(
        "Rename this file to portable.txt to keep the built game, settings and saves\n"
        "in a 'data' folder here instead of %LOCALAPPDATA%\\PicaPauRecomp.\n", encoding="utf-8")

    barrier(stage, meta["cartridge"])

    zpath = out / f"{name}.zip"
    if zpath.exists():
        zpath.unlink()
    with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for f in sorted(stage.rglob("*")):
            if f.is_file():
                z.write(f, f"{name}/{f.relative_to(stage).as_posix()}")
    assets = [zpath]
    log(f"{zpath.name}: {zpath.stat().st_size / 1e6:.1f} MB")

    if a.gpl_sources:
        rows = (kit / "licenses/msys2/packages.tsv").read_text(encoding="utf-8").splitlines()[1:]
        spath = out / f"PicaPauRecomp-v{ver}-toolchain-sources.zip"
        base_url = "https://repo.msys2.org/mingw/sources/"
        with urllib.request.urlopen(base_url, timeout=120) as r:
            index = set(re.findall(r'href="([^"]+\.src\.tar\.zst)"', r.read().decode("utf-8", "replace")))
        split_of = {"libstdc++": "gcc", "libgcc": "gcc", "libwinpthread": "winpthreads",
                    "gettext-runtime": "gettext"}

        def source_url(pkg, v, url):
            """Split packages (libgcc, libwinpthread...) come from another source package."""
            name = url.rsplit("/", 1)[1]
            if name in index:
                return url
            short = pkg.replace("mingw-w64-x86_64-", "")
            for base in (split_of.get(short), short + "-git"):
                if base and f"mingw-w64-{base}-{v}.src.tar.zst" in index:
                    return base_url + f"mingw-w64-{base}-{v}.src.tar.zst"
            sys.exit(f"source package not found for {pkg} {v}")

        with zipfile.ZipFile(spath, "w", zipfile.ZIP_STORED) as z:
            seen = set()
            for row in rows:
                pkg, v, licence, url = row.split("\t")
                if not re.search(r"GPL|LGPL", licence):
                    continue
                url = source_url(pkg, v, url)
                if url in seen:
                    continue
                seen.add(url)
                log(f"downloading {url}")
                with urllib.request.urlopen(url, timeout=600) as r:
                    z.writestr(url.rsplit("/", 1)[1], r.read())
        assets.append(spath)

    sums = []
    for p in assets:
        h = hashlib.sha256(p.read_bytes()).hexdigest()
        sums.append(f"{h}  {p.name}")
    (out / "SHA256SUMS.txt").write_text("\n".join(sums) + "\n", encoding="utf-8")
    log("done")


if __name__ == "__main__":
    main()
