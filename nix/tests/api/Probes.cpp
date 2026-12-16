#define STRINGIFY(value) 91
#include <array>
#include <vkw/CommandRecorder.hpp>
#include <vkw/Queue.hpp>
#include <vkw/StagingBuffer.hpp>
#include <vkw/StagingImage.hpp>
#include <vkw/UniformBuffer.hpp>

static_assert(STRINGIFY(application_macro) == 91);
#undef STRINGIFY
#ifdef VKW_LAYER_MAP_ENTRY
#error Public headers leaked a private layer-map macro
#endif

template <VkShaderStageFlagBits Stage>
concept HasTypedShader = requires { typename vkw::Shader<Stage>; };
static_assert(HasTypedShader<VK_SHADER_STAGE_VERTEX_BIT> &&
              HasTypedShader<VK_SHADER_STAGE_FRAGMENT_BIT> &&
              HasTypedShader<VK_SHADER_STAGE_COMPUTE_BIT>);
static_assert(!HasTypedShader<VK_SHADER_STAGE_GEOMETRY_BIT> &&
              !HasTypedShader<VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT>);
template <typename Stage>
concept GraphicsAcceptsShader =
    requires(vkw::GraphicsPipelineCreateInfo &builder, const Stage &shader) {
      builder.addShader(shader);
    };
static_assert(GraphicsAcceptsShader<vkw::VertexShader> &&
              GraphicsAcceptsShader<vkw::FragmentShader>);
static_assert(!GraphicsAcceptsShader<vkw::ComputeShader>);
template <typename T>
concept BufferPayload = requires { typename vkw::Buffer<T>; };
static_assert(BufferPayload<uint32_t>);
static_assert(!BufferPayload<std::string>);
static_assert(!std::is_copy_constructible_v<vkw::CompiledInstanceCreateInfo>);
static_assert(!std::is_move_constructible_v<vkw::CompiledInstanceCreateInfo>);
static_assert(!noexcept(vkw::LogicError("allocation may fail")));
static_assert(noexcept(std::declval<vkw::GraphicsPipelineCreateInfo &>()
                           .addDynamicState(VK_DYNAMIC_STATE_VIEWPORT)) ==
              vkw::ExceptionsDisabled);

static_assert(std::is_convertible_v<const vkw::StagingImage &, VkImage>);
VkImage stagingImageHandle(const vkw::StagingImage &image) {
  return static_cast<VkImage>(image);
}

struct Vertex : vkw::AttributeBase<vkw::VertexAttributeType::VEC2F> {
  float xy[2];
};
static_assert(vkw::AttributeArray<Vertex>);
struct WrongBinding {
  using Attributes = Vertex;
  static constexpr int binding = 0;
  static constexpr int value = 0;
};
static_assert(vkw::BindingPointDescriptionLike<vkw::per_vertex<Vertex>>);
static_assert(!vkw::BindingPointDescriptionLike<WrongBinding>);
static_assert(vkw::forward_range_of<
              std::array<
                  std::reference_wrapper<const vkw::SecondaryCommandBuffer>, 1>,
              const vkw::SecondaryCommandBuffer>);

// Concrete definitions force template bodies to compile; this object target is
// deliberately never executed, including during Windows cross-compilation.
void bufferAndImageApis(vkw::Device &device, vkw::DeviceAllocator &allocator) {
  vkw::AllocationCreateInfo allocation{.usage = VMA_MEMORY_USAGE_AUTO};
  vkw::Buffer<unsigned> buffer(allocator, 16, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                               allocation);
  (void)buffer.mapped();
  auto statistics = allocator.getDetailedAllocationStatistics();
  (void)statistics.total.allocationBytes;
  (void)statistics.memoryTypes.size();
  vkw::StagingBuffer<unsigned> staging(allocator, 16);
  vkw::UniformBuffer<unsigned> uniform(allocator, allocation);
  vkw::StorageBuffer<unsigned> storage(allocator, allocation);
  vkw::VertexBuffer<Vertex> vertices(allocator, 3, allocation);
  vkw::IndexBuffer<VK_INDEX_TYPE_UINT16> indices(allocator, 3, allocation);
  vkw::Image<vkw::COLOR, vkw::I2D> image(
      allocator, allocation, VK_FORMAT_R8G8B8A8_UNORM, 16, 16, 1, 1, 1,
      VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT);
  vkw::ImageView<vkw::COLOR, vkw::V2D> view(device, image, image.format());
  vkw::Image<vkw::DEPTH, vkw::I2D> depth(
      allocator, allocation, VK_FORMAT_D32_SFLOAT, 16, 16, 1, 1, 1,
      VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT);
  vkw::ImageView<vkw::DEPTH, vkw::V2D> depthView(device, depth, depth.format());
}
void pipelineApis(vkw::Device &device, vkw::PipelineLayout &layout,
                  const vkw::VertexShader &vertex,
                  const vkw::ComputeShader &compute) {
  std::span<const vkw::DescriptorSetLayout> layouts;
  vkw::PipelineLayout rangeLayout(device, layouts);
  VkPushConstantRange push{VK_SHADER_STAGE_COMPUTE_BIT, 0, 4};
  vkw::PipelineLayoutInfo configuration(layouts, {&push, 1});
  vkw::PipelineLayout configured(device, configuration);
  vkw::PipelineLayout empty(device, vkw::PipelineLayoutInfo{});
  vkw::VertexInputStateCreateInfo<vkw::per_vertex<Vertex>> input;
  vkw::RenderingFormatInfo formats;
  vkw::GraphicsPipelineCreateInfo graphics(formats, layout);
  graphics.addVertexInputState(input).addShader(vertex);
  (void)static_cast<VkGraphicsPipelineCreateInfo>(graphics);
  vkw::SpecializationConstants constants;
  constants.addConstant(unsigned{5}, 0);
  vkw::ComputePipelineCreateInfo info(layout, compute, constants);
  vkw::ComputePipeline pipeline(device, info);
}
void descriptorAndCommandApis(vkw::PrimaryCommandBuffer &primary,
                              vkw::SecondaryCommandBuffer &secondary,
                              vkw::PipelineLayout &layout,
                              vkw::DescriptorSet &set, vkw::Queue &queue,
                              vkw::Fence &fence) {
  set.setDynamicOffset(1, 16);
  set.setDynamicOffset(4, 64, 1);
  vkw::DescriptorRecorder recorder(primary);
  std::array sets{std::ref(set)};
  recorder.bindDescriptorSets(layout, VK_PIPELINE_BIND_POINT_COMPUTE, sets, 0);
  recorder.bindDescriptorSet(layout, VK_PIPELINE_BIND_POINT_COMPUTE, set, 0);
  recorder.pushConstant(layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, unsigned{1});
  std::array commands{std::cref(secondary)};
  recorder.executeCommands(commands);
  vkw::DescriptorWrite write(0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER);
  write.addBuffer(VK_NULL_HANDLE, 0, 64);
  set.write(write);
  vkw::SubmitInfo submission;
  submission.addCommands(primary);
  std::array submissions{submission};
  queue.submit(submissions, fence);
}

void enabledNativeSurfaces(const vkw::Instance &instance) {
#ifdef VK_USE_PLATFORM_XLIB_KHR
  vkw::Surface xlib(instance, static_cast<Display *>(nullptr), Window{});
#endif
#ifdef VK_USE_PLATFORM_XCB_KHR
  vkw::Surface xcb(instance, static_cast<xcb_connection_t *>(nullptr),
                   xcb_window_t{});
#endif
#ifdef VK_USE_PLATFORM_WIN32_KHR
  vkw::Surface win32(instance, HINSTANCE{}, HWND{});
#endif
}

void presentationApis(vkw::SwapChain &chain, vkw::Semaphore &semaphore) {
  std::array chains{std::ref(chain)};
  std::array waits{std::ref(semaphore)};
  vkw::PresentInfo single(chain);
  vkw::PresentInfo withSemaphore(chain, semaphore);
  vkw::PresentInfo withWaits(chain, waits);
  vkw::PresentInfo ranges(chains, waits);
  std::span<const vkw::SwapChain> chainSpan(&chain, 1);
  std::span<const vkw::Semaphore> semaphoreSpan(&semaphore, 1);
  vkw::PresentInfo spans(chainSpan, semaphoreSpan);
  auto copy = ranges;
  auto moved = std::move(copy);
  single = moved;
  ranges = std::move(single);
  ranges.updateImages();
  (void)static_cast<VkPresentInfoKHR>(ranges);
}
