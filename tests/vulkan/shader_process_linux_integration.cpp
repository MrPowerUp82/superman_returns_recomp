#include "platform/shader_process.h"
#include <iostream>
#include <thread>

using namespace std::chrono_literals;
using superman_returns::graphics::vulkan::LinuxShaderProcess;

int main(int argc, char** argv) {
  if (argc == 3 && std::string_view(argv[1]) == "--check-argument") {
    return std::string_view(argv[2]) == "Metrô 日本 \"literal\" \\" ? 0 : 1;
  }
  if (argc == 2 && std::string_view(argv[1]) == "--wait") {
    std::this_thread::sleep_for(10s);
    return 0;
  }

  const auto executable = std::filesystem::absolute(argv[0]);
  const auto run = LinuxShaderProcess();
  std::string error;
  std::vector<std::filesystem::path> args{executable, "--check-argument", "Metrô 日本 \"literal\" \\"};
  if (!run(args, 5s, {}, error)) {
    std::cerr << "Argument round trip: " << error << '\n';
    return 1;
  }
  args.back() = "wrong argument";
  if (run(args, 5s, {}, error) || error != "Shader compiler exited with code 1") {
    std::cerr << "Exit status: " << error << '\n';
    return 1;
  }
  args = {executable, "--wait"};
  if (run(args, 80ms, {}, error) || error != "Shader compiler timeout") {
    std::cerr << "Timeout: " << error << '\n';
    return 1;
  }
  std::stop_source cancel;
  std::jthread stop([&] {
    std::this_thread::sleep_for(80ms);
    cancel.request_stop();
  });
  if (run(args, 5s, cancel.get_token(), error) || error != "Shader compiler cancelled") {
    std::cerr << "Cancellation: " << error << '\n';
    return 1;
  }
}
