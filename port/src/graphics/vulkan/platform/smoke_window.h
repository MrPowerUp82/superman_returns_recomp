#pragma once
#ifdef _WIN32
#include "win32_surface.h"
#else
#include "xcb_surface.h"
#endif

namespace superman_returns::graphics::vulkan {
#ifdef _WIN32
using SmokeWindow = Win32Window;
inline constexpr auto kSmokeWindowSurfaceExtension = VK_KHR_WIN32_SURFACE_EXTENSION_NAME;
#else
using SmokeWindow = XcbWindow;
inline constexpr auto kSmokeWindowSurfaceExtension = VK_KHR_XCB_SURFACE_EXTENSION_NAME;
#endif
}  // namespace superman_returns::graphics::vulkan
