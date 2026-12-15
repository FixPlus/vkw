"""Prove the owned-code warning gate rejects missing returns and definite uninitialized use."""
import argparse
import re
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--toolchain", help="optional cross-toolchain file; never executes target binaries")
parser.add_argument("--generator", default="Ninja", help="native generator, e.g. Visual Studio 17 2022")
args = parser.parse_args()
repo = Path(__file__).resolve().parents[2]
variant = "windows" if args.toolchain else ("msvc" if "Visual Studio" in args.generator else "linux")
root = repo / "build/ci" / ("warnings-" + variant)
root.mkdir(parents=True, exist_ok=True)
(root / "bad.cpp").write_text("int main() { return 0; }\n")
(root / "CMakeLists.txt").write_text("""
cmake_minimum_required(VERSION 3.25)
project(vkw_warning_control LANGUAGES CXX)
include("${VKW_WARNINGS_HELPER}")
add_executable(warning_control bad.cpp)
vkw_project_warnings(warning_control)
""")
configure = ["cmake", "-S", str(root), "-B", str(root / "build"), "-G", args.generator,
    "-DVKW_ENABLE_WARNINGS=ON", "-DVKW_WARNINGS_HELPER=" + str(repo / "nix/tests/api/Warnings.cmake")]
if "Visual Studio" in args.generator:
    configure += ["-A", "x64"]
if args.toolchain:
    configure.append("-DCMAKE_TOOLCHAIN_FILE=" + args.toolchain)
with (root / "configure.log").open("w") as log:
    subprocess.run(configure, stdout=log, stderr=subprocess.STDOUT, check=True)
cases = [
    ("missing-return", "int missing_return(bool value) { if (value) return 1; }\nint main() { return missing_return(false); }\n",
     r"error:.*(?:non-void|control reaches|no return)|error C4715"),
    ("uninitialized", "int main() { int value; return value; }\n",
     r"error:.*(?:is used uninitialized|is uninitialized)|error C4700"),
]
for label, source, diagnostic in cases:
    (root / "bad.cpp").write_text(source)
    result = subprocess.run(["cmake", "--build", str(root / "build"), "--config", "Release", "--clean-first"],
                            capture_output=True, text=True)
    output = result.stdout + result.stderr
    (root / (label + ".log")).write_text(output)
    if result.returncode == 0 or not re.search(diagnostic, output):
        raise RuntimeError(label + " warning did not fail compilation: " + output)
    print("PASS: " + label + " warning is a compile error; no target binary executed")
