"""Prepare pinned SPIRV-Reflect with guards for valid empty reflection ranges.

The 88e7d79 submodule calls memcpy with null pointers for empty access lists and
unnamed descriptors. Keep the submodule pristine and apply these two reviewed
guards to the build copy on every platform, including sanitizer/default builds.
"""
import argparse
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("source", type=Path)
parser.add_argument("output", type=Path)
args = parser.parse_args()
original = args.source.read_bytes()
eol = "\r\n" if b"\r\n" in original else "\n"
text = original.decode().replace("\r\n", "\n")
patches = [
    ("unnamed descriptor", "      memcpy(name, p_descriptor->name, descriptor_name_length);",
     "      if (descriptor_name_length > 0) {\n        memcpy(name, p_descriptor->name, descriptor_name_length);\n      }"),
    ("empty access list", "    memcpy(&used_variables[used_variable_count],\n           p_parser->functions[j].accessed_ptrs,\n           p_parser->functions[j].accessed_ptr_count * sizeof(*used_variables));",
     "    if (p_parser->functions[j].accessed_ptr_count > 0) {\n      memcpy(&used_variables[used_variable_count],\n             p_parser->functions[j].accessed_ptrs,\n             p_parser->functions[j].accessed_ptr_count * sizeof(*used_variables));\n    }"),
]
for label, before, after in patches:
    if text.count(before) != 1:
        raise RuntimeError("Review SPIRV-Reflect " + label + " guard for the changed upstream source")
    text = text.replace(before, after)
result = ("/* Build copy: two empty-range guards from scripts/prepare_spirv_reflect.py. */\n" + text).replace("\n", eol).encode()
args.output.parent.mkdir(parents=True, exist_ok=True)
if not args.output.exists() or args.output.read_bytes() != result:
    args.output.write_bytes(result)
