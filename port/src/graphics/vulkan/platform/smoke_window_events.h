#pragma once
#include "context.h"

namespace superman_returns::graphics::vulkan {
struct WindowEvents {
  VkExtent2D extent;
  bool close_requested;
};
}  // namespace superman_returns::graphics::vulkan
