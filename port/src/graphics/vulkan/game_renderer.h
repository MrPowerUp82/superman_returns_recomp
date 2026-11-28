#pragma once
#include "game_pipeline.h"
#include "depth_resolve.h"
#include "state_shadow.h"
#include "constant_bank_cache.h"
#include "global_draw_bindings.h"
#include "../guest/texture_capture.h"
#include "../guest/texture_storage_identity.h"
#include "../../title_benchmark_policy.h"
#include <functional>
#include <atomic>
#include <chrono>
namespace superman_returns::graphics::vulkan {
using ShaderLookup=std::function<shaders::ShaderResult(const guest::ShaderCapture&)>;
using TextureDecoder=std::function<bool(const guest::TextureCapture&,guest::LinearTexture&,std::string&)>;
// alias_violations: draws that found alias work on an already open pass (SR_VULKAN_CHECK_ALIASES=1 only).
struct GameRenderStats {uint64_t draws=0,pending=0,failed=0,clears=0,alias_violations=0,texture_storage_reuses=0;};
// SR_VULKAN_PROFILE=1: CPU time of each recording phase, summed until read.
struct RecordProfile {
  enum Phase {kUploads,kTargets,kTextures,kBindings,kDescriptors,kPipeline,kCommands,kResolves,kClears,kCount};
  std::array<uint64_t,kCount> ns{};uint64_t draws=0,texture_uploads=0,texture_bytes=0,buffer_uploads=0,buffer_bytes=0,texture_storage_reuses=0;
  uint64_t vs_constant_reuses=0,ps_constant_reuses=0;
};
class GameRenderer {
public:
  GameRenderer(Context& c,ShaderLookup shaders,TextureDecoder decoder={},AliasOptions aliases={}):c_(c),shaders_(std::move(shaders)),decoder_(std::move(decoder)),state_(c.f),resources_(c),targets_(c,state_),descriptors_(c),pipelines_(c),depth_resolver_(c),alias_options_(aliases),shadow_(StateFilterEnabled()) {
    // Any barrier on the recording command buffer ends the open render pass.
    state_.before_barrier=[this](VkCommandBuffer command) {if(command && command==recording_.load(std::memory_order_relaxed)) ClosePass();};
  }
  bool Initialize(const std::filesystem::path& driver_cache,Error&,bool global_resources=false);
  // With an upload command buffer (submitted before `command`), uploads are
  // hoisted there and consecutive draws to the same targets share one render
  // pass. Without it each draw records its own pass, as before.
  bool BeginSubmission(VkCommandBuffer,uint64_t serial,Error&,VkCommandBuffer upload=VK_NULL_HANDLE);
  // Ends the open render pass and writes the shared upload barrier.
  void FinishSubmission();
  bool Record(const guest::RenderPacket&,VkCommandBuffer,Error&);
  // Selection alone does not submit or acknowledge a guest presentation.
  std::shared_ptr<TextureResource> SelectFrontbuffer(const guest::SwapPacket&,Error&) const;
  void Retire(uint64_t serial);
  TargetStore& Targets() {return targets_;}
  ImageState& Images() {return state_;}
  ResourceStore& Resources() {return resources_;}
  const GameRenderStats& Stats() const {return stats_;}
  GlobalBindingStats BindingStats() const {return global_?global_->Stats():GlobalBindingStats{};}
  GlobalBindingStats TakeBindingStats() {return global_?global_->TakeStats():GlobalBindingStats{};}
  const GamePipelineStore::Stats& PipelineStats() const {return pipelines_.stats();}
  bool CheckpointCache(Error& e) {return pipelines_.CheckpointCache(e);}
  bool ImportPipelineSeed(std::span<const uint8_t> bytes,Error& e) {return pipelines_.ImportDescriptionSeed(bytes,e);}
  bool PrewarmObserved(shaders::VulkanShaderService& service,Error& e) {return pipelines_.PrewarmObserved(service,e);}
  bool PrewarmUtilities(Error& e) {
    if(depth_ready_)return true;
    depth_ready_=depth_resolver_.Initialize(e,true);return depth_ready_;
  }
  void EnableProfile(bool on) {profiling_=on;if(global_)global_->EnableProfile(on);}
  RecordProfile TakeProfile() {auto p=profile_;profile_={};return p;}
  DescriptorStore::CacheStats TakeDescriptorStats() {return descriptors_.TakeCacheStats();}
  // Diagnostics (SR_VULKAN_DUMP_FRAME): while a dump is active, Record logs
  // every packet and reads back each resolve destination when it is written.
  struct DumpImage {std::string name;std::shared_ptr<BufferResource> buffer;VkFormat format=VK_FORMAT_UNDEFINED;VkExtent3D extent{};uint32_t texel=0;};
  // Title benchmark: skip every draw after the scene filter of each frame and
  // report per frame whether the filter was drawn.
  void EnableUiCut(std::function<void(bool)> report) {ui_cut_report_=std::move(report);}
  std::function<uint32_t()> costume_generation;
  std::function<bool(uint64_t)> hide_costume_cape;
  void BeginDump() {dumping_=true;dump_log_.clear();dump_images_.clear();dump_packet_=0;}
  bool DumpTargets(VkCommandBuffer,Error&);
  bool WriteDump(const std::filesystem::path&,Error&);
private:
  bool Draw(const guest::DrawPacket&,VkCommandBuffer,Error&);
  void ClosePass();
  bool DumpImageNow(VkCommandBuffer,const std::string& name,VkImage,VkFormat,VkExtent3D,VkImageAspectFlags,bool target,Error&);
  bool dumping_=false;uint64_t dump_packet_=0;std::vector<std::string> dump_log_;std::vector<DumpImage> dump_images_;
  bool Upload(const guest::BufferUpdate&,bool indices,uint64_t version,Error&);
  static bool StateFilterEnabled();
  static bool AliasCheckEnabled();
  static bool ConstantBankCacheEnabled();
  bool constant_bank_cache_enabled_=ConstantBankCacheEnabled();
  ConstantBankCache constant_bank_cache_;
  Context& c_;ShaderLookup shaders_;TextureDecoder decoder_;ImageState state_;ResourceStore resources_;TargetStore targets_;DescriptorStore descriptors_;GamePipelineStore pipelines_;
  std::unique_ptr<GlobalDrawBindings> global_;
  VkDescriptorSet bound_global_set_=VK_NULL_HANDLE;
  DepthResolver depth_resolver_;bool depth_ready_=false;
  AliasOptions alias_options_;
  std::map<guest::ResourceId,std::vector<uint8_t>> cpu_buffers_;
  struct ResolvedBinding {std::shared_ptr<TextureResource> image,raw;bool swap=false;uint64_t generation=0;};
  std::map<uint32_t,ResolvedBinding> resolved_latest_;
  // View of a resolved image: rebuilt only when the image or swizzle changes.
  // Resolves update the image in place, so a new generation needs no new view
  // (a new view object per frame defeated the descriptor cache). The view owns
  // its image, so the recorded owner pointer cannot be reused while it lives.
  struct ResolveView {const TextureResource* owner=nullptr;VkComponentMapping mapping{};};
  std::map<guest::ResourceId,ResolveView> resolve_views_;
  // Weak index: bindings/submissions own immutable versions. A new capture
  // cannot overwrite images sampled by earlier queued draws.
  struct TextureStorage {
    std::weak_ptr<TextureResource> image;
    std::weak_ptr<const guest::TextureCapture> capture;
  };
  std::map<std::array<uint32_t,6>,TextureStorage> texture_storage_;
  uint64_t resolve_generation_=0;
  VkCommandBuffer command_=VK_NULL_HANDLE;uint64_t serial_=0;bool dummies_=false;
  superman_returns::benchmark::UiCut ui_cut_;std::function<void(bool)> ui_cut_report_;
  GameRenderStats stats_;
  std::map<uint64_t,std::vector<guest::ResourceId>> transient_buffers_;
  VkExtent2D tiling_{};
  std::shared_ptr<TargetPass> open_pass_;VkPipeline bound_pipeline_=VK_NULL_HANDLE;bool merge_passes_=false;
  // Last value emitted of each redundant command; invalidated wherever bound_pipeline_ is reset.
  StateShadow shadow_;
  // SR_VULKAN_CHECK_ALIASES=1 (read once, at construction): plan aliases on every draw, even on an open pass.
  bool check_aliases_=AliasCheckEnabled();
  std::atomic<VkCommandBuffer> recording_{VK_NULL_HANDLE};
  bool profiling_=false;RecordProfile profile_;
  // Adds the time since the previous lap to a phase, in nanoseconds (a lap per phase per draw would lose ~0.5 us
  // each to truncation); free when profiling is off.
  struct Lap {
    bool on;RecordProfile& p;std::chrono::steady_clock::time_point t;
    Lap(bool enabled,RecordProfile& profile):on(enabled),p(profile),t(enabled?std::chrono::steady_clock::now():std::chrono::steady_clock::time_point{}) {}
    void operator()(RecordProfile::Phase phase) {if(!on) return;auto now=std::chrono::steady_clock::now();p.ns[phase]+=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(now-t).count());t=now;}
  };
};
}
