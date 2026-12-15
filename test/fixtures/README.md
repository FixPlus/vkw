# Embedded shader fixtures

Canonical sources are the .spvasm files. Regenerate and validate with the pinned
SPIRV-Tools in `nix develop`:

```
nix develop --command python3 scripts/regenerate_shaders.py
nix develop --command python3 scripts/regenerate_shaders.py --check
```

The assembler targets Vulkan 1.0 / SPIR-V 1.0. Generated Shaders.hpp is checked in
and embedded into tests/examples, so no fixture deployment, working directory,
runtime compiler, network access or developer SDK path is required. Linux Nix
checks reject stale/invalid fixtures; Windows bundles contain the same bytes.

compute.spvasm transforms each uint32_t storage-buffer element as
`value * factor + bias`, using specialization IDs 0/1 (defaults 3/7), local size
1. Dispatch exactly one workgroup per input element. Arithmetic is modulo 2^32.

vertex.spvasm passes vec3 positions to the Position built-in; fragment.spvasm
outputs a 16-byte push-constant color. The render workflow uses an 8x8 RGBA8
UNORM target and D32 depth. Red at z=0.25 occludes a later green triangle at
z=0.75. Tests sample interior (4,3) and clear background (0,0), away from edges,
with exact byte values. Optimal images are copied into an explicitly tightly
packed buffer; no linear-image row-pitch assumption is made. Both legacy render
passes and enabled Vulkan 1.3 dynamic rendering are tested on pinned SwiftShader.
