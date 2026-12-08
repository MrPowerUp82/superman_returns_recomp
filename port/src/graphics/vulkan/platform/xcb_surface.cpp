#include "xcb_surface.h"
#include "xcb_surface_factory.h"
#include <chrono>
#include <cstdlib>
#include <memory>
#include <string_view>
#include <thread>

namespace superman_returns::graphics::vulkan {
namespace {
xcb_atom_t InternAtom(xcb_connection_t* connection, std::string_view name) {
  auto cookie = xcb_intern_atom(connection, 0, name.size(), name.data());
  std::unique_ptr<xcb_intern_atom_reply_t, decltype(&std::free)> reply(
      xcb_intern_atom_reply(connection, cookie, nullptr), std::free);
  return reply ? reply->atom : xcb_atom_t(XCB_ATOM_NONE);
}
}  // namespace

XcbWindow::~XcbWindow() {
  if (connection_) xcb_disconnect(connection_);
}

bool XcbWindow::Open(uint32_t width, uint32_t height, Error& error, bool visible) {
  int screen_index = 0;
  connection_ = xcb_connect(nullptr, &screen_index);
  if (!connection_ || xcb_connection_has_error(connection_)) {
    error = {"XCB window", VK_ERROR_INITIALIZATION_FAILED,
             "Cannot connect to the X11 display"};
    return false;
  }

  auto screen = xcb_setup_roots_iterator(xcb_get_setup(connection_));
  while (screen_index-- > 0 && screen.rem) xcb_screen_next(&screen);
  if (!screen.rem) {
    error = {"XCB window", VK_ERROR_INITIALIZATION_FAILED,
             "Display screen unavailable"};
    return false;
  }

  window_ = xcb_generate_id(connection_);
  const uint32_t events = XCB_EVENT_MASK_STRUCTURE_NOTIFY;
  auto create = xcb_create_window_checked(
      connection_, XCB_COPY_FROM_PARENT, window_, screen.data->root, 0, 0,
      width, height, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT, screen.data->root_visual,
      XCB_CW_EVENT_MASK, &events);
  std::unique_ptr<xcb_generic_error_t, decltype(&std::free)> create_error(
      xcb_request_check(connection_, create), std::free);
  if (create_error) {
    error = {"XCB window", VK_ERROR_INITIALIZATION_FAILED,
             "Create window failed with X11 error " +
                 std::to_string(create_error->error_code)};
    return false;
  }

  wm_protocols_ = InternAtom(connection_, "WM_PROTOCOLS");
  wm_delete_window_ = InternAtom(connection_, "WM_DELETE_WINDOW");
  if (wm_protocols_ && wm_delete_window_) {
    xcb_change_property(connection_, XCB_PROP_MODE_REPLACE, window_, wm_protocols_,
                        XCB_ATOM_ATOM, 32, 1, &wm_delete_window_);
  }
  constexpr std::string_view title = "SR Recomp Vulkan smoke test";
  xcb_change_property(connection_, XCB_PROP_MODE_REPLACE, window_, XCB_ATOM_WM_NAME,
                      XCB_ATOM_STRING, 8, title.size(), title.data());
  extent_ = {width, height};
  if (visible) Restore();
  return true;
}

VkSurfaceKHR XcbWindow::CreateSurface(Context& context, Error& error) {
  return CreateXcbSurface(context, connection_, window_, error);
}

WindowEvents XcbWindow::PumpEvents() {
  while (auto* event = xcb_poll_for_event(connection_)) {
    switch (event->response_type & 0x7f) {
      case XCB_CONFIGURE_NOTIFY: {
        const auto* size = reinterpret_cast<xcb_configure_notify_event_t*>(event);
        extent_ = {size->width, size->height};
        break;
      }
      case XCB_MAP_NOTIFY:
        mapped_ = true;
        break;
      case XCB_UNMAP_NOTIFY:
        mapped_ = false;
        break;
      case XCB_DESTROY_NOTIFY:
        closed_ = true;
        break;
      case XCB_CLIENT_MESSAGE: {
        const auto* message = reinterpret_cast<xcb_client_message_event_t*>(event);
        if (message->format == 32 && message->type == wm_protocols_ &&
            message->data.data32[0] == wm_delete_window_) closed_ = true;
        break;
      }
    }
    std::free(event);
  }
  return {mapped_ ? extent_ : VkExtent2D{},
          closed_ || xcb_connection_has_error(connection_) != 0};
}

void XcbWindow::Resize(uint32_t width, uint32_t height) {
  const uint32_t extent[] = {width, height};
  xcb_configure_window(connection_, window_,
                       XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT, extent);
  xcb_flush(connection_);
}

void XcbWindow::Minimize() {
  xcb_unmap_window(connection_, window_);
  xcb_flush(connection_);
}

void XcbWindow::Restore() {
  xcb_map_window(connection_, window_);
  xcb_flush(connection_);
}

void XcbWindow::WaitEvents() {
  // Wake for the scripted restore even when the display has no pending events.
  std::this_thread::sleep_for(std::chrono::milliseconds(16));
}
}  // namespace superman_returns::graphics::vulkan
