#include "../../workflows/Context.hpp"
#include "../../workflows/Render.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>

int main(int argc, char **argv) try {
  vkw::workflows::Context context;
  auto pixels = vkw::workflows::render(*context.device, context.family, true);
  auto interior = (3 * vkw::workflows::renderWidth + 4) * 4;
  if (pixels[interior] != 255 || pixels[interior + 1] != 0 || pixels[interior + 2] != 0 ||
      pixels[0] != 0 || pixels[1] != 0 || pixels[2] != 0)
    throw std::runtime_error("Offscreen color/depth output mismatch");
  std::filesystem::path path = argc > 1 ? argv[1] : "build/offscreen.ppm";
  if (!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path());
  std::ofstream output(path, std::ios::binary);
  output << "P6\n" << vkw::workflows::renderWidth << ' ' << vkw::workflows::renderHeight << "\n255\n";
  for (size_t i = 0; i < pixels.size(); i += 4)
    output.write(reinterpret_cast<const char *>(pixels.data() + i), 3);
  output.close();
  if (!output) throw std::runtime_error("Cannot write output image");
  std::cout << "Verified depth occlusion and wrote " << path.string() << '\n';
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
