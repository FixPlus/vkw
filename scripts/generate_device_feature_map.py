"""Generate the bounded core/1.1-aggregate/1.3 typed feature selections."""
import argparse
from pathlib import Path
import xml.etree.ElementTree as ET

RECORDS = (("VkPhysicalDeviceFeatures", "VKW_DUMP_FEATURES"),
           ("VkPhysicalDeviceVulkan11Features", "VKW_DUMP_VULKAN11_FEATURES"),
           ("VkPhysicalDeviceVulkan13Features", "VKW_DUMP_VULKAN13_FEATURES"))


def vulkan(element):
    return "vulkan" in element.get("api", "vulkan").split(",")


def generate(root):
    types = {t.get("name"): t for t in root.findall("./types/type") if vulkan(t)}
    if RECORDS[0][0] not in types:
        raise ValueError("Missing VkPhysicalDeviceFeatures registry record")
    lines = []
    for record, guard in RECORDS:
        lines.append("#ifdef " + guard)
        node = types.get(record)
        if node is not None:
            for member in node.findall("member"):
                if vulkan(member) and member.findtext("type") == "VkBool32":
                    name = member.findtext("name")
                    if not name:
                        raise ValueError("Unnamed VkBool32 feature in " + record)
                    lines.append("VKW_FEATURE_ENTRY(" + name + ")")
        lines.append("#endif")
    return "\n".join(lines) + "\n"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-path", type=Path, default=Path("."), help="directory containing vk.xml")
    args = parser.parse_args()
    print(generate(ET.parse(args.path / "vk.xml").getroot()), end="")
