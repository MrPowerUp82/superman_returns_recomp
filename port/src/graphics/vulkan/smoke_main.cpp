#include "frame_loop.h"
#include "platform/headless_surface.h"
#include "platform/smoke_window.h"
#include "../presentation_pacing.h"
#include "smoke_options.h"
#include "triangle.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace superman_returns::graphics::vulkan;
namespace {
std::filesystem::path ExecutablePath() {
#ifdef _WIN32
  wchar_t module[32768];
  const auto length = GetModuleFileNameW(nullptr, module, 32768);
  if (!length || length >= 32768) return {};
  return std::filesystem::path(module);
#else
  std::error_code error;
  return std::filesystem::read_symlink("/proc/self/exe", error);
#endif
}

int Run(const SmokeOptions &o,
        const std::function<void(const std::string &)> &log) {
  SmokeWindow window;
  Context context;
  context.logger = log;
  Error e;
  auto fail = [&]() {
    log("ERROR " + e.operation + ": " + e.message);
    return 1;
  };
  const char *extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME,
                              o.headless ? VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME
                                         : kSmokeWindowSurfaceExtension};
  if (!context.CreateInstance(extensions, o.validation, e))
    return fail();
  if (o.list) {
    std::vector<DeviceCandidate> devices;
    if (!context.EnumerateCandidates(VK_NULL_HANDLE, devices, e))
      return fail();
    for (auto &d : devices)
      log("GPU " + d.uuid + " | " + d.name +
          " | API=" + std::to_string(VK_VERSION_MAJOR(d.api_version)) + "." +
          std::to_string(VK_VERSION_MINOR(d.api_version)) +
          " swapchain=" + (d.swapchain ? "yes" : "no"));
    return 0;
  }
  const VkExtent2D initial_extent{1280, o.steam_deck ? 800u : 720u};
  if (!o.headless && !window.Open(initial_extent.width, initial_extent.height, e))
    return fail();
  auto surface = o.headless ? CreateHeadlessSurface(context, e)
                            : window.CreateSurface(context, e);
  if (!surface)
    return fail();
  if (!context.OpenDevice(surface, o.uuid, e))
    return fail();
  const auto executable = ExecutablePath();
  if (executable.empty()) {
    e = {"Executable path", VK_ERROR_INITIALIZATION_FAILED,
         "Unable to resolve shader directory"};
    return fail();
  }
  const auto dir = executable.parent_path() / "shaders";
  std::vector<uint32_t> vs, ps;
  if (!ReadSpirv(dir / "triangle.vert.spv", vs, e) ||
      !ReadSpirv(dir / "triangle.frag.spv", ps, e))
    return fail();
  Swapchain chain;
  Triangle triangle;
  FrameLoop loop;
  VkExtent2D last{};
  superman_returns::graphics::PresentationTiming timing;
  auto rebuild = [&](VkExtent2D extent) {
    if (!loop.Retire(context, e))
      return false;
    triangle.Destroy();
    if (!chain.Recreate(context, extent, true, e))
      return false;
    last = extent;
    if (!chain.handle)
      return true;
    if (o.headless && o.steam_deck &&
        (chain.choice.extent.width != initial_extent.width ||
         chain.choice.extent.height != initial_extent.height)) {
      e = {"Steam Deck smoke test", VK_ERROR_INITIALIZATION_FAILED,
           "The headless swapchain did not use 1280x800"};
      return false;
    }
    log("swapchain extent=" + std::to_string(chain.choice.extent.width) + "x" +
        std::to_string(chain.choice.extent.height));
    return triangle.Initialize(context, chain.render_pass, vs, ps, e) &&
           loop.Initialize(context, chain, e);
  };
  FrameWork work;
  work.paint = [&](VkCommandBuffer command, uint32_t) {
    triangle.Record(command, chain.choice.extent);
  };
  work.presentation = [&](uint64_t begin, uint64_t end, VkResult result) {
    const bool accepted = result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR;
    timing.Record("vulkan-smoke", loop.presented + 1, "real", begin, end, result, accepted);
  };
  auto started = std::chrono::steady_clock::now();
  int phase = 0;
  bool minimized = false;
  auto restore_at = started;
  bool recreate = true;
  while (true) {
    const auto events = o.headless ? WindowEvents{initial_extent, false} : window.PumpEvents();
    if (events.close_requested) {
      if (o.frames && loop.presented < o.frames) {
        e = {"Smoke test", VK_ERROR_INITIALIZATION_FAILED,
             "Window closed before requested frames"};
        return fail();
      }
      break;
    }
    auto now = std::chrono::steady_clock::now();
    if (o.self_test && now - started > std::chrono::seconds(30)) {
      e = {"Smoke test", VK_TIMEOUT, "Self-test timed out"};
      return fail();
    }
    if (o.self_test) {
      if (phase == 0 && loop.presented >= 20) {
        log("self-test phase initial passed");
        window.Resize(960, 540);
        phase = 1;
        continue;
      }
      if (phase == 1 && loop.presented >= 40) {
        log("self-test phase resize-960 passed");
        window.Resize(640, 480);
        phase = 2;
        continue;
      }
      if (phase == 2 && loop.presented >= 60) {
        log("self-test phase resize-640 passed");
        window.Minimize();
        restore_at = now + std::chrono::milliseconds(250);
        phase = 3;
        continue;
      }
      if (phase == 3 && now >= restore_at) {
        if (!minimized) {
          e = {"Self-test minimize", VK_ERROR_INITIALIZATION_FAILED,
               "Zero extent not observed"};
          return fail();
        }
        window.Restore();
        log("self-test phase minimize passed");
        phase = 4;
        continue;
      }
    }
    if (recreate ||
        (!chain.handle && events.extent.width && events.extent.height) ||
        events.extent.width != last.width ||
        events.extent.height != last.height) {
      if (!rebuild(events.extent))
        return fail();
      recreate = false;
    }
    if (!events.extent.width || !events.extent.height) {
      minimized = true;
      window.WaitEvents();
      continue;
    }
    if (o.steam_deck) timing.Wait(30);
    auto outcome = loop.DrawGame(context, chain, work, e);
    if (outcome == FrameOutcome::kFailed)
      return fail();
    if (outcome == FrameOutcome::kRecreate)
      recreate = true;
    if (outcome == FrameOutcome::kSuspended)
      window.WaitEvents();
    if (o.frames && loop.presented >= o.frames) {
      if (o.self_test && phase != 4) {
        e = {"Self-test phases", VK_ERROR_INITIALIZATION_FAILED,
             "Not all phases completed"};
        return fail();
      }
      log("presented=" + std::to_string(loop.presented) +
          " generations=" + std::to_string(chain.generation));
      if (o.self_test)
        log("self-test phase restore/close passed");
      break;
    }
  }
  bool retired = loop.Retire(context, e);
  if (!retired)
    return fail();
  log(context.validation_active
          ? "Validation active"
          : "Validation not active; no validation-layer claim");
  return context.validation_errors.load() ? 1 : 0;
}
int RunCommandLine(std::span<const std::string> args) {
  SmokeOptions options;
  std::string error;
  if (!ParseOptions(args, options, error)) {
    std::cerr << error
              << "\nOptions: --list-gpus --gpu-uuid=<32hex> --frames=N "
                 "--validation --self-test --steam-deck --headless --log-file=<path>\n";
    return 2;
  }
  std::ofstream file;
  if (!options.log_file.empty()) {
    auto path = std::filesystem::path(std::u8string(
        reinterpret_cast<const char8_t *>(options.log_file.data()),
        options.log_file.size()));
    std::error_code ec;
    if (path.has_parent_path())
      std::filesystem::create_directories(path.parent_path(), ec);
    file.open(path);
    if (ec || !file) {
      std::cerr << "Cannot open log\n";
      return 2;
    }
  }
  uint32_t validation_errors = 0;
  auto log = [&](const std::string &s) {
    std::cout << s << std::endl;
    if (file)
      file << s << std::endl;
    if (s.starts_with("validation ERROR:"))
      ++validation_errors;
  };
  int result = 1;
  try {
    result = Run(options, log);
  } catch (const std::exception &e) {
    log(std::string("ERROR exception: ") + e.what());
  }
  log("validation_errors=" + std::to_string(validation_errors) +
      " exit=" + std::to_string(result));
  return validation_errors ? 1 : result;
}

}  // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
  std::vector<std::string> args;
  for (int i = 1; i < argc; ++i) {
    const int count = WideCharToMultiByte(CP_UTF8, 0, argv[i], -1, nullptr, 0,
                                          nullptr, nullptr);
    if (!count) return 2;
    std::string arg(count, '\0');
    WideCharToMultiByte(CP_UTF8, 0, argv[i], -1, arg.data(), count, nullptr, nullptr);
    arg.pop_back();
    args.push_back(std::move(arg));
  }
  return RunCommandLine(args);
}
#else
int main(int argc, char** argv) {
  const std::vector<std::string> args(argv + 1, argv + argc);
  return RunCommandLine(args);
}
#endif
