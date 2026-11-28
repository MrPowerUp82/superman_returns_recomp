// Game side of texture mods: options and the instance both backends use.
#include "texture_mods.h"
#include "texture_mods_runtime.h"

#include <rex/cvar.h>
#include <rex/logging.h>

#include <atomic>
#include <algorithm>
#include <array>
#include <fstream>

#include "../../costume_override_policy.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

REXCVAR_DEFINE_STRING(sr_texture_dump_dir, "", "Superman Returns",
                      "Write each distinct texture once as <key>.png plus index.csv into this folder")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);
REXCVAR_DEFINE_STRING(sr_texture_replace_dir, "textures", "Superman Returns",
                      "Folder of replacement textures named <key>.png (relative to the executable)")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);
REXCVAR_DEFINE_STRING(sr_texture_tag, "", "Superman Returns",
                      "Paint textures with a solid color and their key written on them, to find which "
                      "texture is which: all, or comma-separated key prefixes (empty = off)")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);
REXCVAR_DEFINE_BOOL(sr_texture_replace, true, "Superman Returns",
                    "Use replacement textures and costume skins")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);
// Read here and by costume_override.cpp, which forces the costume.
REXCVAR_DEFINE_STRING(sr_costume, "default", "Superman Returns",
                      "Costume to wear: default (the game's choice), 0 Superman Returns, 1 Pod Suit, "
                      "2 Golden Age Superman; no unlock is saved")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

namespace superman_returns::graphics::texture_mods {
namespace {
std::atomic<uint32_t> film_suit_decodes{0}, golden_age_decodes{0};
std::atomic<uint64_t> costume_state{0};
std::atomic<bool> hide_cape{false};
std::atomic<bool> costume_archives_mounted{false};
std::filesystem::path ExecutableDir() {
#if defined(_WIN32)
  wchar_t path[MAX_PATH]{};
  const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
  if (length && length < MAX_PATH) return std::filesystem::path(path).parent_path();
#endif
  return std::filesystem::current_path();
}
std::filesystem::path Resolve(const std::string& value) {
  if (value.empty()) return {};
  std::filesystem::path path = std::filesystem::u8path(value);
  return path.is_absolute() ? path : ExecutableDir() / path;
}

std::filesystem::path CostumeDirectory(int slot) {
  const auto root = Resolve(REXCVAR_GET(sr_texture_replace_dir));
  if (root.empty()) return {};
  return root / "Suits" / ("Slot" + std::to_string(slot + 3));
}

std::string CostumeSetting(int slot, std::string_view key) {
  const auto directory = CostumeDirectory(slot);
  if (directory.empty()) return {};
  std::ifstream file(directory / "costume.toml");
  for (std::string line; std::getline(file, line);) {
    const auto separator = line.find('=');
    const auto start = line.find_first_not_of(" \t");
    if (separator == std::string::npos || start == std::string::npos || start >= separator) continue;
    const auto end = line.find_last_not_of(" \t", separator - 1);
    if (line.compare(start, end + 1 - start, key) != 0) continue;
    const auto value = line.find_first_not_of(" \t", separator + 1);
    if (value != std::string::npos) return line.substr(value);
  }
  return {};
}

TextureMods& CostumeMods(int slot) {
  static const auto slots = [] {
    std::array<std::unique_ptr<TextureMods>, 3> result;
    for (int i = 0; i < int(result.size()); ++i) {
      ModConfig config;
      config.replace_dir = CostumeDirectory(i + 1);
      config.costume_slot = true;
      auto mods = std::make_unique<TextureMods>(std::move(config));
      mods->SetWarn([](const std::string& message) { REXLOG_WARN("costumes: {}", message); });
      mods->SetNote([i](const std::string& message) { REXLOG_INFO("costumes: slot {} {}", i + 4, message); });
      result[i] = std::move(mods);
    }
    return result;
  }();
  return *slots[slot - 1];
}
}  // namespace

TextureMods& GlobalTextureMods() {
  static TextureMods* mods = [] {
    const bool replace = REXCVAR_GET(sr_texture_replace);
    ModConfig config;
    config.dump_dir = Resolve(REXCVAR_GET(sr_texture_dump_dir));
    if (replace) config.replace_dir = Resolve(REXCVAR_GET(sr_texture_replace_dir));
    config.replace = replace;
    config.exclude_costume_slots = costume_archives_mounted.load(std::memory_order_acquire);
    config.tag = REXCVAR_GET(sr_texture_tag);
    auto* created = new TextureMods(std::move(config));
    created->SetWarn([](const std::string& message) { REXLOG_WARN("texture mods: {}", message); });
    if (!REXCVAR_GET(sr_texture_tag).empty())
      REXLOG_INFO("texture mods: tag mode on ({}): textures show their key", REXCVAR_GET(sr_texture_tag));
    created->SetNote([](const std::string& message) { REXLOG_INFO("texture mods: {}", message); });
    if (replace) InstallCostumeSkin(*created);
    const auto costume = costume::ParseCostume(REXCVAR_GET(sr_costume));
    if (costume && *costume != 0)
      created->SetObserver([](uint64_t key) {
        if (key == kFilmSuitBodyKey) film_suit_decodes.fetch_add(1, std::memory_order_relaxed);
        if (key == kGoldenAgeBodyKey) golden_age_decodes.fetch_add(1, std::memory_order_relaxed);
      });
    return created;
  }();
  return *mods;
}

uint32_t FilmSuitDecodes() { return film_suit_decodes.load(std::memory_order_relaxed); }
uint32_t GoldenAgeDecodes() { return golden_age_decodes.load(std::memory_order_relaxed); }

bool ApplyTextureMods(guest::LinearTexture& texture) {
  std::optional<uint64_t> key;
  if (costume_archives_mounted.load(std::memory_order_acquire) && REXCVAR_GET(sr_texture_replace) &&
      texture.dimension == 1 && texture.depth == 1 && !texture.levels.empty()) {
    for (int slot = 1; slot <= 3; ++slot) {
      const auto& mods = CostumeMods(slot);
      if (!mods.HasReplacements()) continue;
      if (!key) key = TextureKey(texture);
      if (mods.HasReplacement(*key)) {
        texture.costume_texture = true;
        break;
      }
    }
    const int slot = CustomCostume();
    if (texture.costume_texture && slot > 0 && CostumeMods(slot).HasReplacement(*key) &&
        CostumeMods(slot).Apply(texture, key)) return true;
  }
  return GlobalTextureMods().Apply(texture, key);
}

int CustomCostume() { return int(uint32_t(costume_state.load(std::memory_order_acquire))); }

uint32_t CostumeGeneration() { return uint32_t(costume_state.load(std::memory_order_acquire) >> 32); }

void SetCustomCostume(int slot) {
  if (slot < 0 || slot > 3 || slot == CustomCostume()) return;
  const auto root = Resolve(REXCVAR_GET(sr_texture_replace_dir));
  if (!root.empty()) {
    std::error_code error;
    std::filesystem::create_directories(root / "Suits", error);
    std::ofstream selection(root / "Suits" / "selected-slot.txt", std::ios::trunc);
    if (!(selection << slot << '\n')) REXLOG_WARN("costumes: could not save selected slot");
  }
  hide_cape.store(!CostumeCapeShown(slot), std::memory_order_release);
  const auto generation = uint64_t(CostumeGeneration()) + 1;
  costume_state.store(generation << 32 | uint32_t(slot), std::memory_order_release);
  REXLOG_INFO("costumes: selected custom slot {}", slot);
}

void RestoreCustomCostume() {
  costume_archives_mounted.store(true, std::memory_order_release);
  const auto root = Resolve(REXCVAR_GET(sr_texture_replace_dir));
  if (root.empty()) return;
  std::ifstream selection(root / "Suits" / "selected-slot.txt");
  int slot = 0;
  if (!(selection >> slot)) return;
  selection.close();
  SetCustomCostume(slot);
}

std::string CustomCostumeName(int slot) {
  if (slot < 1 || slot > 3) return {};
  const auto setting = CostumeSetting(slot, "name");
  if (!setting.empty() && setting.front() == '"') {
    const auto closing = setting.find('"', 1);
    if (closing > 1 && closing != std::string::npos) return setting.substr(1, std::min<size_t>(closing - 1, 24));
  }
  return "Custom Suit " + std::to_string(slot + 3);
}

bool CostumeCapeShown(int slot) {
  if (slot < 1 || slot > 3) return true;
  const auto directory = CostumeDirectory(slot);
  if (!directory.empty()) {
    std::ifstream override_file(directory / ".cape-state");
    bool shown = true;
    if (override_file >> shown) return shown;
  }
  return !CostumeSetting(slot, "cape").starts_with("false");
}

void SetCostumeCapeShown(int slot, bool shown) {
  if (slot < 1 || slot > 3) return;
  const auto directory = CostumeDirectory(slot);
  if (directory.empty()) return;
  std::error_code error;
  std::filesystem::create_directories(directory, error);
  std::ofstream value(directory / ".cape-state", std::ios::trunc);
  if (!(value << shown << '\n')) return;
  if (slot == CustomCostume()) hide_cape.store(!shown, std::memory_order_release);
}

bool HideCostumeCape(uint64_t vertex_shader) {
  return vertex_shader == 0xA5232A3184AA617Cull && hide_cape.load(std::memory_order_acquire);
}

}  // namespace superman_returns::graphics::texture_mods
