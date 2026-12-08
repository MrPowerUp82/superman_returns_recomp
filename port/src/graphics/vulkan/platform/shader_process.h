#pragma once
#include "../../shaders/vulkan_shader_service.h"
namespace superman_returns::graphics::vulkan {
#ifdef _WIN32
shaders::ShaderProcess WindowsShaderProcess();
#elif defined(__linux__)
shaders::ShaderProcess LinuxShaderProcess();
#endif
}
