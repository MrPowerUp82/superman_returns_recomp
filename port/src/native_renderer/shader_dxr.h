#pragma once

#include <cstdint>
#include <cstring>
#include <span>

namespace superman_returns::native {

inline bool DxilUsableOnDevice(std::span<const uint8_t> dxil, bool inline_ray_query) {
  if (inline_ray_query) return true;
  if (dxil.size() < 32 || std::memcmp(dxil.data(), "DXBC", 4) != 0) return false;
  auto word = [&](size_t offset) {
    uint32_t value;
    std::memcpy(&value, dxil.data() + offset, sizeof(value));
    return value;
  };
  const uint32_t count = word(28);
  if (word(24) != dxil.size() || count == 0 || count > (dxil.size() - 32) / 4) return false;
  for (uint32_t index = 0; index < count; ++index) {
    const size_t offset = word(32 + size_t(index) * 4);
    if (offset < 32 + size_t(count) * 4 || offset > dxil.size() - 8) return false;
    const size_t size = word(offset + 4);
    if (size > dxil.size() - offset - 8) return false;
    if (std::memcmp(dxil.data() + offset, "SFI0", 4) == 0) {
      // D3D_SHADER_REQUIRES_RAYTRACING_TIER_1_1 (d3d12shader.h).
      constexpr uint32_t kRaytracingTier11 = 0x00100000;
      if (size != 8 || (word(offset + 8) & kRaytracingTier11)) return false;
    }
  }
  return true;
}

}  // namespace superman_returns::native
