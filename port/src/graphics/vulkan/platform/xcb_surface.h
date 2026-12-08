#pragma once
#include "smoke_window_events.h"
#include <xcb/xcb.h>

namespace superman_returns::graphics::vulkan {
class XcbWindow {
 public:
  XcbWindow() = default;
  ~XcbWindow();
  XcbWindow(const XcbWindow&) = delete;
  XcbWindow& operator=(const XcbWindow&) = delete;

  bool Open(uint32_t width, uint32_t height, Error& error, bool visible = true);
  VkSurfaceKHR CreateSurface(Context& context, Error& error);
  WindowEvents PumpEvents();
  void Resize(uint32_t width, uint32_t height);
  void Minimize();
  void Restore();
  void WaitEvents();

 private:
  xcb_connection_t* connection_ = nullptr;
  xcb_window_t window_ = XCB_WINDOW_NONE;
  xcb_atom_t wm_protocols_ = XCB_ATOM_NONE;
  xcb_atom_t wm_delete_window_ = XCB_ATOM_NONE;
  VkExtent2D extent_{};
  bool mapped_ = false;
  bool closed_ = false;
};
}  // namespace superman_returns::graphics::vulkan
