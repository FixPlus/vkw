"""Prove that the API/CTest gates propagate failures through CI's log pipeline."""
import os
from pathlib import Path
import subprocess
import sys

repo = Path.cwd()
root = repo / "build/ci/negative"
(root / "include/vkw").mkdir(parents=True, exist_ok=True)
(root / "include/vkw/DeliberatelyBroken.hpp").write_text(
    "#error VKW_EXPECTED_API_FAILURE\n", encoding="utf-8")
(root / "CMakeLists.txt").write_text("""
cmake_minimum_required(VERSION 3.25)
project(vkw_negative_control LANGUAGES CXX)
find_package(vkw CONFIG REQUIRED)
include("${VKW_PROBE_HELPER}")
vkw_add_api_checks(negative_api vkw::vkwrt "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_include_directories(negative_api PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
enable_testing()
add_test(NAME deliberate-failure COMMAND ${CMAKE_COMMAND} -E false)
""", encoding="utf-8")
with (root / "configure.log").open("w") as log:
    subprocess.run(["cmake", "-S", str(root), "-B", str(root / "build"), "-G", "Ninja",
        "-DCMAKE_PREFIX_PATH=" + sys.argv[1],
        "-DVKW_PROBE_HELPER=" + str(repo / "nix/tests/api/Checks.cmake")],
        stdout=log, stderr=subprocess.STDOUT, check=True)

def expect_failure(command, log_name, diagnostic):
    log = root / log_name
    result = subprocess.run(["bash", "-c",
        'set -euo pipefail; "$@" 2>&1 | tee "$VKW_NEGATIVE_LOG"',
        "gate", *command], env=dict(os.environ, VKW_NEGATIVE_LOG=str(log)),
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if result.returncode == 0 or diagnostic not in log.read_text():
        raise RuntimeError("Gate failed its negative control: " + result.stdout)

expect_failure(["cmake", "--build", str(root / "build"), "--parallel", "2"],
               "api.log", "VKW_EXPECTED_API_FAILURE")
expect_failure(["ctest", "--test-dir", str(root / "build"), "--output-on-failure"],
               "ctest.log", "0% tests passed")
print("Negative controls: API compilation and CTest failures propagated correctly")
