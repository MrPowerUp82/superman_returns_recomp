#include "shader_process.h"
#include <algorithm>
#include <cerrno>
#include <csignal>
#include <spawn.h>
#include <sys/wait.h>
#include <system_error>
#include <thread>

extern char** environ;

namespace superman_returns::graphics::vulkan {
namespace {
bool RunShaderProcess(std::span<const std::filesystem::path> args,
                      std::chrono::milliseconds timeout, std::stop_token cancel,
                      std::string& error) {
  if (args.empty() || args.front().empty() || timeout.count() <= 0) {
    error = "Invalid shader process arguments/timeout";
    return false;
  }
  if (cancel.stop_requested()) {
    error = "Shader compiler cancelled";
    return false;
  }

  std::vector<std::string> arguments;
  arguments.reserve(args.size());
  for (const auto& arg : args) arguments.push_back(arg.native());
  std::vector<char*> argv;
  argv.reserve(arguments.size() + 1);
  for (auto& arg : arguments) argv.push_back(arg.data());
  argv.push_back(nullptr);

  // Give the Python driver and its emitter/DXC children a single group so
  // shutdown also stops a compilation that is already in a child process.
  posix_spawnattr_t attributes;
  int result = posix_spawnattr_init(&attributes);
  if (result != 0) {
    error = "Shader compiler spawn setup failed: " + std::system_category().message(result);
    return false;
  }
  result = posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETPGROUP);
  if (result == 0) result = posix_spawnattr_setpgroup(&attributes, 0);
  pid_t child = -1;
  if (result == 0) {
    result = posix_spawn(&child, argv.front(), nullptr, &attributes, argv.data(), environ);
  }
  posix_spawnattr_destroy(&attributes);
  if (result != 0) {
    error = "Shader compiler launch failed: " + std::system_category().message(result);
    return false;
  }

  const auto deadline = std::chrono::steady_clock::now() + timeout;
  while (true) {
    int status = 0;
    const auto waited = waitpid(child, &status, WNOHANG);
    if (waited == child) {
      if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
        error.clear();
        return true;
      }
      error = WIFEXITED(status)
          ? "Shader compiler exited with code " + std::to_string(WEXITSTATUS(status))
          : "Shader compiler terminated by signal " + std::to_string(WTERMSIG(status));
      return false;
    }
    if (waited < 0 && errno != EINTR) {
      error = "Shader compiler wait failed: " + std::system_category().message(errno);
      return false;
    }
    const auto now = std::chrono::steady_clock::now();
    if (cancel.stop_requested() || now >= deadline) {
      kill(-child, SIGKILL);
      while (waitpid(child, &status, 0) < 0 && errno == EINTR) {}
      error = cancel.stop_requested() ? "Shader compiler cancelled" : "Shader compiler timeout";
      return false;
    }
    std::this_thread::sleep_until(std::min(deadline, now + std::chrono::milliseconds(10)));
  }
}
}  // namespace

shaders::ShaderProcess LinuxShaderProcess() { return RunShaderProcess; }
}  // namespace superman_returns::graphics::vulkan
