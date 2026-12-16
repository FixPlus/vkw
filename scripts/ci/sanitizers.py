"""Run the supported native Linux sanitizer gate and detection controls."""
import argparse
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--build-dir", default="build/ci/sanitizers")
args = parser.parse_args()
if sys.platform != "linux":
    parser.error("Run this gate in native Linux (NixOS WSL is supported)")
BUILD = (ROOT / args.build_dir).resolve()
if not BUILD.is_relative_to(ROOT / "build"):
    parser.error("Sanitizer outputs must be under build/")
LOGS = BUILD / "logs"
LOGS.mkdir(parents=True, exist_ok=True)
ENV = dict(os.environ, ASAN_OPTIONS="detect_stack_use_after_return=1:detect_leaks=1",
           UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1")


def run(label, command, env=ENV):
    path = LOGS / (label + ".log")
    with path.open("w") as log:
        result = subprocess.run(command, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT)
    if result.returncode:
        raise RuntimeError(label + " failed; " + str(path) + "\n" + path.read_text(errors="replace")[-16000:])
    print("PASS: " + label, flush=True)


run("configure", ["cmake", "-S", str(ROOT), "-B", str(BUILD), "-G", "Ninja",
    "-DCMAKE_BUILD_TYPE=Debug", "-DVKW_ENABLE_SANITIZERS=ON", "-DVKW_TEST_VALIDATION=ON",
    "-DVKW_ENABLE_REFERENCE_GUARD=ON", "-DVKW_ENABLE_EXCEPTIONS=ON",
    "-DVKW_ENABLE_API_CHECKS=OFF", "-DVKW_ENABLE_EXAMPLE_BUILD=ON",
    "-DVKW_ENABLE_XLIB=OFF", "-DVKW_ENABLE_XCB=OFF"])
run("build", ["cmake", "--build", str(BUILD), "--parallel", "4"])
run("unit", ["ctest", "--test-dir", str(BUILD), "--output-on-failure", "--no-tests=error"])
example_env = dict(ENV, VK_DRIVER_FILES=os.environ["VKW_TEST_SWIFTSHADER_ICD"])
for example in ["hello_world", "compute", "offscreen_render"]:
    command = [str(BUILD / "test/examples" / example)]
    if example == "offscreen_render":
        command.append(str(BUILD / "offscreen.ppm"))
    run("example-" + example, command, example_env)

prefix = BUILD / "package"
consumer = BUILD / "consumer"
run("install", ["cmake", "--install", str(BUILD), "--prefix", str(prefix)])
configs = list(prefix.rglob("vkwConfig.cmake"))
if len(configs) != 1:
    raise RuntimeError("Expected one installed vkw config under " + str(prefix))
config_dir = configs[0].parent
run("consumer-configure", ["cmake", "-S", str(ROOT / "nix/tests"), "-B", str(consumer), "-G", "Ninja",
    "-DCMAKE_BUILD_TYPE=Debug", "-Dvkw_DIR:PATH=" + str(config_dir),
    "-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF", "-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF",
    "-DVKW_ENABLE_SANITIZERS=ON", "-DVKW_EXPECT_REFERENCE_GUARD=ON"])
consumer_cache = (consumer / "CMakeCache.txt").read_text()
selected = [line.split("=", 1)[1] for line in consumer_cache.splitlines() if line.startswith("vkw_DIR:")]
if len(selected) != 1 or Path(selected[0]).resolve() != config_dir.resolve():
    raise RuntimeError("Consumer selected a different package instead of the sanitizer install")
run("consumer-build", ["cmake", "--build", str(consumer), "--target", "consumer", "--parallel", "4"])
run("consumer-test", ["ctest", "--test-dir", str(consumer), "--output-on-failure", "--no-tests=error"])
export = (config_dir / "vkwTargets.cmake").read_text()
if "-fsanitize" in export or "-fno-sanitize" in export:
    raise RuntimeError("Instrumentation leaked into exported consumer requirements")

probes = BUILD / "probes"
probes.mkdir(exist_ok=True)
(probes / "CMakeLists.txt").write_text("""
cmake_minimum_required(VERSION 3.25)
project(vkw_sanitizer_controls LANGUAGES CXX)
include("${VKW_SANITIZER_HELPER}")
foreach(name heap scope undefined leak)
    add_executable(${name} ${name}.cpp)
    target_compile_options(${name} PRIVATE -O0)
    vkw_project_sanitizers(${name})
endforeach()
""")
fixtures = {
    "heap": ("int main() { auto *p = new int[2]; delete[] p; return p[0]; }\n", "heap-use-after-free"),
    "scope": ("int main() { int *p; { int value = 42; p = &value; } return *p; }\n", "stack-use-after-scope"),
    "undefined": ("#include <limits>\nint main() { volatile unsigned count = std::numeric_limits<unsigned>::digits; return 1u << count; }\n", "runtime error: shift exponent"),
    "leak": ("#include <cstdlib>\n[[gnu::noinline]] void lose() { void *volatile p = std::malloc(127); (void)p; p = nullptr; }\nint main() { lose(); }\n", "LeakSanitizer: detected memory leaks"),
}
for name, (source, _) in fixtures.items():
    (probes / (name + ".cpp")).write_text(source)
run("controls-configure", ["cmake", "-S", str(probes), "-B", str(probes / "build"), "-G", "Ninja",
    "-DCMAKE_BUILD_TYPE=Debug", "-DVKW_ENABLE_SANITIZERS=ON",
    "-DVKW_SANITIZER_HELPER=" + str(ROOT / "nix/tests/api/Sanitizers.cmake")])
run("controls-build", ["cmake", "--build", str(probes / "build"), "--parallel", "4"])
for name, (_, diagnostic) in fixtures.items():
    result = subprocess.run([str(probes / "build" / name)], env=ENV, capture_output=True, text=True)
    output = result.stdout + result.stderr
    (LOGS / ("control-" + name + ".log")).write_text(output)
    if result.returncode == 0 or diagnostic not in output:
        raise RuntimeError(name + " detection control failed: " + output)
    print("PASS: detected " + name, flush=True)
print("PASS: runtime, unit/workflow, example and installed-consumer sanitizer gate; four detection controls")
