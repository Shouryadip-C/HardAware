#!/usr/bin/env python3
"""UI test runner.

    scripts/ui_check.py [--hardaware PATH] [--models DIR] [files or dirs...]

For each .hw file it runs `<hardaware> check FILE`, collects the
`FILE:LINE:COL: error[CODE]` / `warning[CODE]` headlines from stderr and
compares the (line, code) set with the `//~ ERROR CODE` / `//~^ WARN CODE`
annotations. Files without annotations must exit 0.
"""
import argparse, pathlib, re, subprocess, sys

HEAD = re.compile(r"^(?P<file>.+?):(?P<line>\d+):(?P<col>\d+): (?:error|warning)\[(?P<code>[EW]\d{3})\]")
ANN = re.compile(r"//~(?P<up>\^*)\s*(?:ERROR|WARN)\s+(?P<code>[EW]\d{3})")

def expected(text):
    out = set()
    for i, line in enumerate(text.splitlines(), 1):
        for m in ANN.finditer(line):
            out.add((i - len(m["up"]), m["code"]))
    return out

def main():
    root = pathlib.Path(__file__).resolve().parent.parent
    ap = argparse.ArgumentParser()
    ap.add_argument("--hardaware", default=str(root / "target/debug/hardaware"))
    ap.add_argument("--models", default=str(root / "models"))
    ap.add_argument("paths", nargs="*", default=[str(root / "tests/ui")])
    a = ap.parse_args()
    files = []
    for p in map(pathlib.Path, a.paths):
        files += sorted(p.glob("*.hw")) if p.is_dir() else [p]
    bad = 0
    for f in files:
        want = expected(f.read_text())
        r = subprocess.run([a.hardaware, "check", str(f), "--models", a.models], capture_output=True, text=True)
        got = {(int(m["line"]), m["code"]) for l in r.stderr.splitlines() if (m := HEAD.match(l))}
        errors_expected = any(c.startswith("E") for _, c in want)
        ok = got == want and ((r.returncode != 0) == errors_expected)
        if not ok:
            bad += 1
            print(f"FAIL {f.name}: want {sorted(want)} got {sorted(got)} exit {r.returncode}")
            print("     " + r.stderr.replace("\n", "\n     ")[:1500])
    print(f"ui: {len(files) - bad} passed, {bad} failed")
    sys.exit(1 if bad else 0)

if __name__ == "__main__":
    main()
