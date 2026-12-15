#include "../../workflows/Context.hpp"
#include "../../workflows/Compute.hpp"
#include <iostream>

int main() try {
  vkw::workflows::Context context;
  std::vector<uint32_t> input(64);
  for (uint32_t i = 0; i < input.size(); ++i) input[i] = i * i + 17;
  auto result = vkw::workflows::compute(*context.device, context.family, input, std::pair{5u, 11u});
  for (size_t i = 0; i < input.size(); ++i)
    if (result[i] != input[i] * 5 + 11) throw std::runtime_error("Compute output mismatch");
  std::cout << "Verified " << result.size() << " elements on "
            << context.device->physicalDevice().properties().deviceName << ":";
  for (size_t i = 0; i < 8; ++i) std::cout << ' ' << result[i];
  std::cout << '\n';
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
