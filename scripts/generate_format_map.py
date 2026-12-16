"""Generate format classifications needed by the single-plane staging interface."""
import argparse
from pathlib import Path
import xml.etree.ElementTree as ET

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("-path", type=Path, default=Path("."))
args = parser.parse_args()
formats = ET.parse(args.path / "vk.xml").getroot().find("formats")
if formats is None:
    raise RuntimeError("Vulkan registry contains no format records")
names = {f.get("name") for f in formats if len(f.findall("plane")) > 1
         and "vulkan" in f.get("api", "vulkan").split(",")}
for name in sorted(names):
    print("VKW_MULTIPLANE_FORMAT(" + name + ")")
