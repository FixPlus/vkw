"""Prove core and synchronization errors fail independently of data assertions."""
import subprocess
import sys

for name, diagnostic in [("ValidationNegativeControl", "VUID-VkBufferCreateInfo-size-00912"),
                         ("ValidationSyncNegativeControl", "SYNC-HAZARD-READ-AFTER-WRITE")]:
    result = subprocess.run([sys.argv[1], "--gtest_filter=FakeDispatchTest." + name],
                            capture_output=True, text=True, timeout=60)
    output = result.stdout + result.stderr
    print(output)
    if result.returncode == 0 or diagnostic not in output or "Core/synchronization validation errors" not in output:
        raise SystemExit("Validation negative control failed: " + name)
    print("PASS: real layer diagnostic caused a nonzero test result: " + diagnostic)
