#pragma once
#include "context.h"

namespace superman_returns::graphics::vulkan {
inline VkSurfaceKHR CreateXcbSurface(Context& context, xcb_connection_t* connection,
                                    xcb_window_t window, Error& error) {
  const auto create = reinterpret_cast<PFN_vkCreateXcbSurfaceKHR>(
      context.Proc()(context.instance, "vkCreateXcbSurfaceKHR"));
  if (!create) {
    error = {"XCB surface", VK_ERROR_EXTENSION_NOT_PRESENT,
             "vkCreateXcbSurfaceKHR unavailable"};
    return VK_NULL_HANDLE;
  }
  VkXcbSurfaceCreateInfoKHR info{VK_STRUCTURE_TYPE_XCB_SURFACE_CREATE_INFO_KHR};
  info.connection = connection;
  info.window = window;
  VkSurfaceKHR surface = VK_NULL_HANDLE;
  if (!Check(create(context.instance, &info, nullptr, &surface),
             "Create XCB surface", error)) return VK_NULL_HANDLE;
  return surface;
}

}  // namespace superman_returns::graphics::vulkan
