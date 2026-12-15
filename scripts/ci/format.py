"""Pinned incremental clang-format gate; see docs/code-quality.md."""
import argparse
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
VERSION = "21.1.8"
BASELINE = ROOT / "scripts/ci/format-baseline.txt"


def formatted(path, source):
    # Normalize only formatter input; restore the file's existing convention.
    eol = b"\r\n" if b"\r\n" in source else b"\n"
    result = subprocess.run(
        ["clang-format", "--style=file", "--assume-filename=" + str(path)],
        input=source.replace(b"\r\n", b"\n"), capture_output=True, check=True,
    ).stdout.replace(b"\r\n", b"\n")
    return result.replace(b"\n", eol)


def check(paths, apply=False):
    failures = []
    for path in paths:
        source = path.read_bytes()
        result = formatted(path, source)
        if result != source:
            if apply:
                path.write_bytes(result)
                print("Formatted " + path.relative_to(ROOT).as_posix())
            else:
                failures.append(path)
                print("Needs clang-format: " + path.relative_to(ROOT).as_posix())
    return bool(failures)


def inventory():
    files = []
    for line in BASELINE.read_text().splitlines():
        if not line or line.startswith("#"):
            continue
        path = (ROOT / line).resolve()
        if (not path.is_relative_to(ROOT) or path.suffix not in {".c", ".cpp", ".h", ".hpp"}
                or path.parts[len(ROOT.parts)] in {"external", "build", ".git"}
                or "fixtures" in path.parts):
            raise ValueError("Not an owned formatting input: " + line)
        if not path.is_file():
            raise FileNotFoundError(path)
        files.append(path)
    return files


def self_test():
    controls = ROOT / "build/format-controls"
    controls.mkdir(parents=True, exist_ok=True)
    for label, eol in [("lf", b"\n"), ("crlf", b"\r\n")]:
        path = controls / (label + ".cpp")
        path.write_bytes(b"int f( ){return 3;}" + eol)
        rejected = subprocess.run(
            [sys.executable, str(Path(__file__)), "--control-file", str(path)],
            capture_output=True, text=True,
        )
        if rejected.returncode != 1 or "Needs clang-format" not in rejected.stdout:
            raise RuntimeError("Formatting violation was accepted: " + rejected.stdout + rejected.stderr)
        print("PASS: CLI rejected " + label + " violation with exit code 1")
        check([path], apply=True)
        if check([path]) or not path.read_bytes().endswith(eol):
            raise RuntimeError("Formatting apply/check or newline preservation failed")
        if eol == b"\r\n" and b"\n" in path.read_bytes().replace(eol, b""):
            raise RuntimeError("CRLF file was normalized to LF")
    print("PASS: deliberate violations rejected; LF/CRLF apply and check agree")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--check", action="store_true", help="check baseline (default)")
    mode.add_argument("--apply", action="store_true", help="format baseline in place")
    mode.add_argument("--self-test", action="store_true", help="run negative controls under build/")
    parser.add_argument("--changed", metavar="BASE", help="only baseline files changed since this Git revision")
    parser.add_argument("--control-file", help=argparse.SUPPRESS)
    args = parser.parse_args()
    version = subprocess.check_output(["clang-format", "--version"], text=True).strip()
    if version != "clang-format version " + VERSION:
        parser.error("Expected clang-format " + VERSION + "; use the pinned nix develop shell")
    print(version)
    if args.control_file:
        control = Path(args.control_file).resolve()
        if not control.is_relative_to(ROOT / "build/format-controls"):
            parser.error("Control files must be under build/format-controls")
        return int(check([control]))
    if args.self_test:
        self_test()
        return 0
    paths = inventory()
    if args.changed:
        changed = subprocess.check_output(
            ["git", "diff", "--name-only", args.changed, "--"], cwd=ROOT, text=True
        ).splitlines()
        selected = set(changed)
        paths = [p for p in paths if p.relative_to(ROOT).as_posix() in selected]
    failed = check(paths, args.apply)
    print(str(len(paths)) + " owned files " + ("formatted" if args.apply else "checked"))
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
