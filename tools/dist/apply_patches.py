#!/usr/bin/env python3
"""Apply the project's patches to its submodules (idempotent).

patches/<submodule>/*.patch are applied in name order with `git apply`.
A patch that is already applied (its reverse applies cleanly) is skipped,
so this is safe to run before every build, locally and in CI.
"""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]


def git_apply(repo, patch, *extra):
    return subprocess.run(["git", "-C", str(repo), "apply", *extra, str(patch)],
                          capture_output=True, text=True)


def main():
    patches = ROOT / "patches"
    failed = False
    for sub in sorted(p for p in patches.iterdir() if p.is_dir()):
        repo = ROOT / sub.name
        if not (repo / ".git").exists():
            print(f"[patches] {sub.name}: submodule missing (run git submodule update --init --recursive)")
            failed = True
            continue
        for patch in sorted(sub.glob("*.patch")):
            if git_apply(repo, patch, "--reverse", "--check").returncode == 0:
                print(f"[patches] {sub.name}/{patch.name}: already applied")
                continue
            r = git_apply(repo, patch)
            if r.returncode:   # e.g. a checkout with CRLF line endings
                r = git_apply(repo, patch, "--ignore-whitespace")
            if r.returncode:
                print(f"[patches] {sub.name}/{patch.name}: FAILED\n{r.stderr}")
                failed = True
            else:
                print(f"[patches] {sub.name}/{patch.name}: applied")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
