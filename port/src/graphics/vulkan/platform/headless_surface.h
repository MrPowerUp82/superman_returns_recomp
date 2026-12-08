#pragma once
#include "context.h"

namespace superman_returns::graphics::vulkan {
inline VkSurfaceKHR CreateHeadlessSurface(Context& context, Error& error) {
  const auto create = reinterpret_cast<PFN_vkCreateHeadlessSurfaceEXT>(
      context.Proc()(context.instance, "vkCreateHeadlessSurfaceEXT"));
  if (!create) {
    error = {"Headless surface", VK_ERROR_EXTENSION_NOT_PRESENT,
             "vkCreateHeadlessSurfaceEXT unavailable"};
    return VK_NULL_HANDLE;
  }
  VkHeadlessSurfaceCreateInfoEXT info{VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT};
  VkSurfaceKHR surface = VK_NULL_HANDLE;
  if (!Check(create(context.instance, &info, nullptr, &surface),
             "Create headless surface", error)) return VK_NULL_HANDLE;
  return surface;
}
}  // namespace superman_returns::graphics::vulkan
