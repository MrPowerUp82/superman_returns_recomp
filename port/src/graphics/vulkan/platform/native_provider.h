#pragma once
#include "../../guest/render_packet.h"
#include "../../shaders/vulkan_shader_service.h"
#include "../frame_generation.h"
#include <rex/ui/graphics_provider.h>
namespace superman_returns::graphics::vulkan {
using NativePacketSink = std::function<bool(guest::RenderPacket&&, std::string&)>;
using InstallNativePacketSink = std::function<bool(NativePacketSink, std::function<void()>)>;
struct NativeProviderConfig {
  shaders::VulkanShaderConfig shaders;
  std::filesystem::path driver_cache;
  std::string gpu_uuid;
  bool validation=false,vsync=true,global_resources=false;
  FrameGenerationConfig frame_generation;
  InstallNativePacketSink install_packet_sink;
};
std::unique_ptr<rex::ui::GraphicsProvider> CreateNativeVulkanProvider(NativeProviderConfig);
}
