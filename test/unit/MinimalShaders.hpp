#pragma once
#include <vector>
#include <vkw/Shader.hpp>

// SPIR-V 1.0, assembled below in word form to avoid a runtime compiler or
// filesystem dependency. Each module has a single void main entry point.
// These fixtures exercise create-info forwarding only, not shader results.
inline vkw::SPIRVModule minimalShader(VkShaderStageFlagBits stage) {
  unsigned model = stage == VK_SHADER_STAGE_COMPUTE_BIT    ? 5
                   : stage == VK_SHADER_STAGE_FRAGMENT_BIT ? 4
                                                           : 0;
  std::vector<unsigned> words{
      0x07230203, 0x00010000, 0,          6,     0, 0x00020011, 1, 0x0003000e,
      0,          1,          0x0005000f, model, 4, 0x6e69616d, 0};
  if (model == 5)
    words.insert(words.end(), {0x00060010, 4, 17, 1, 1, 1});
  if (model == 4)
    words.insert(words.end(), {0x00030010, 4, 7});
  words.insert(words.end(), {0x00020013, 1, 0x00030021, 2, 1, 0x00050036, 1, 4,
                             0, 2, 0x000200f8, 5, 0x000100fd, 0x00010038});
  return vkw::SPIRVModule(words);
}
