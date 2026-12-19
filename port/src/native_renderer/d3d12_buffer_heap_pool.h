#pragma once
#include "buffer_heap_layout.h"
#include <d3d12.h>
#include <wrl/client.h>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <vector>
#include <utility>

namespace superman_returns::native {
// Many small guest buffers sharing a handful of large upload-heap pages,
// each written directly via a persistently-mapped CPU pointer - no GPU-side
// copy, no resource state transitions (upload-heap resources must stay in
// D3D12_RESOURCE_STATE_GENERIC_READ for their whole lifetime, which is
// exactly what every reader of a buffer needs anyway).
//
// This replaces an earlier design (one placed/committed ID3D12Resource per
// guest buffer, even when sharing a heap) that turned out not to help: on
// this platform, GetResourceAllocationInfo's reported size for a buffer
// resource is the same regardless of alignment hints or placement strategy
// - measured 5-18x overhead per resource, confirmed unaffected by
// requesting D3D12_SMALL_RESOURCE_PLACEMENT_ALIGNMENT.
// The only remaining lever is fewer, larger resources: one ID3D12Resource
// per 16MB page instead of one per buffer, with individual buffers as
// byte-range *views* into it.
//
// Each page's free list (offset -> size, sorted, coalesced on Free) is
// tried before ever growing a page's cursor or committing a new one - same
// shape as the heap-placement free list this replaces. Free() only records
// a range as reclaimable; the caller must not call it until a GPU fence
// confirms nothing still references that range, same contract as every
// other fence-gated retirement path in this renderer (Renderer::Retire,
// RetireTexture) - reusing the bytes before that would let a new write
// race a still-in-flight read of the old content.
class D3D12BufferHeapPool {
 public:
  static constexpr uint64_t kPageBytes = 16u << 20;
  static constexpr uint64_t kAlignment = 16;  // generous; no driver-level
      // per-resource overhead to chase anymore, just keep element access
      // naturally aligned.

  // Identifies a suballocation so the caller can return it later via
  // Free(). page == kNotPooled means "not from this pool" (a dedicated
  // resource from AllocateOrDedicated's fallback path) - Free() on that
  // is a safe no-op.
  static constexpr uint32_t kNotPooled = UINT32_MAX;
  struct Allocation {
    uint32_t page = kNotPooled;
    uint64_t offset = 0;
    uint64_t size = 0;
  };

  // On success: out_resource is a ComPtr to whichever page's shared
  // resource backs this allocation (safe to store a copy of - the pool
  // keeps the page alive for the renderer's lifetime), out_cpu is a
  // pointer directly into that page's persistently-mapped memory at the
  // allocation's offset (write guest content here directly, no upload
  // ring, no CopyBufferRegion), out_gpu is the matching GPU virtual
  // address for building buffer views.
  template <typename Device>
  HRESULT Allocate(Device* device, uint64_t bytes,
                    Microsoft::WRL::ComPtr<ID3D12Resource>& out_resource,
                    uint8_t*& out_cpu, D3D12_GPU_VIRTUAL_ADDRESS& out_gpu,
                    Allocation& allocation) {
    allocation = Allocation{};
    out_cpu = nullptr;
    out_gpu = 0;
    if (failed_ || !bytes || bytes > kPageBytes) return E_NOTIMPL;

    for (uint32_t p = 0; p < pages_.size(); ++p) {
      if (TryPlaceInFreeList(pages_[p], p, bytes, out_resource, out_cpu, out_gpu, allocation))
        return S_OK;
    }
    if (!pages_.empty()) {
      Page& page = pages_.back();
      if (auto range = PlanBufferHeapAllocation(page.cursor, kPageBytes, bytes, kAlignment)) {
        page.cursor = range->end;
        out_resource = page.resource;
        out_cpu = page.mapped + range->offset;
        out_gpu = page.gpu_base + range->offset;
        allocation = {uint32_t(pages_.size() - 1), range->offset, bytes};
        ++placed_;
        return S_OK;
      }
    }
    Page page;
    const HRESULT hr = CreateMappedPage(device, kPageBytes, page);
    if (FAILED(hr)) { failed_ = true; failure_ = hr; return hr; }
    page.cursor = bytes;
    out_resource = page.resource;
    out_cpu = page.mapped;
    out_gpu = page.gpu_base;
    allocation = {uint32_t(pages_.size()), 0, bytes};
    pages_.push_back(std::move(page));
    ++placed_;
    return S_OK;
  }

  // Tries the pool first; on any failure (including oversized), falls back
  // to a dedicated upload-heap resource sized exactly to `bytes`, same
  // mapped-CPU-pointer shape as a pool page. allocation.page stays
  // kNotPooled for the fallback, so Free() on it is a no-op - the caller
  // just lets the ComPtr's last reference drop once safe, same as any
  // other uniquely-owned resource.
  template <typename Device>
  HRESULT AllocateOrDedicated(Device* device, uint64_t bytes,
                              Microsoft::WRL::ComPtr<ID3D12Resource>& out_resource,
                              uint8_t*& out_cpu, D3D12_GPU_VIRTUAL_ADDRESS& out_gpu,
                              Allocation& allocation) {
    const HRESULT hr = Allocate(device, bytes, out_resource, out_cpu, out_gpu, allocation);
    if (SUCCEEDED(hr)) return hr;
    allocation = Allocation{};
    ++dedicated_fallbacks_;
    Page dedicated;
    const HRESULT chr = CreateMappedPage(device, bytes, dedicated);
    if (FAILED(chr)) return chr;
    out_resource = std::move(dedicated.resource);
    out_cpu = dedicated.mapped;
    out_gpu = dedicated.gpu_base;
    return S_OK;
  }

  // Returns a previously-allocated range to its page's free list,
  // coalescing with adjacent free ranges. See the fence-gating contract
  // in the class comment above.
  void Free(const Allocation& allocation) {
    if (allocation.page == kNotPooled || allocation.page >= pages_.size() || !allocation.size)
      return;
    auto& free_ranges = pages_[allocation.page].free_ranges;
    uint64_t begin = allocation.offset, end = allocation.offset + allocation.size;
    auto before = free_ranges.lower_bound(begin);
    if (before != free_ranges.begin()) {
      auto prev = std::prev(before);
      if (prev->first + prev->second == begin) {
        begin = prev->first;
        free_ranges.erase(prev);
      }
    }
    auto after = free_ranges.find(end);
    if (after != free_ranges.end()) {
      end = after->first + after->second;
      free_ranges.erase(after);
    }
    free_ranges[begin] = end - begin;
    ++freed_;
  }

  size_t pages() const { return pages_.size(); }
  uint64_t placed() const { return placed_; }
  uint64_t freed() const { return freed_; }
  uint64_t dedicated_fallbacks() const { return dedicated_fallbacks_; }
  HRESULT failure() const { return failure_; }

 private:
  struct Page {
    Microsoft::WRL::ComPtr<ID3D12Resource> resource;
    uint8_t* mapped = nullptr;
    D3D12_GPU_VIRTUAL_ADDRESS gpu_base = 0;
    uint64_t cursor = 0;
    // offset -> size, sorted, coalesced on Free - never overlaps.
    std::map<uint64_t, uint64_t> free_ranges;
  };

  template <typename Device>
  static HRESULT CreateMappedPage(Device* device, uint64_t bytes, Page& page) {
    D3D12_HEAP_PROPERTIES heap_props{};
    heap_props.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = bytes;
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    HRESULT hr = device->CreateCommittedResource(&heap_props, D3D12_HEAP_FLAG_NONE, &desc,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&page.resource));
    if (FAILED(hr)) return hr;
    D3D12_RANGE none{0, 0};
    void* mapped = nullptr;
    hr = page.resource->Map(0, &none, &mapped);
    if (FAILED(hr)) { page.resource.Reset(); return hr; }
    page.mapped = static_cast<uint8_t*>(mapped);
    page.gpu_base = page.resource->GetGPUVirtualAddress();
    return S_OK;
  }

  // Returns false if no free range in this page fits (caller should keep
  // searching other pages). Only ever returns true on real success - this
  // pool has nothing left to attempt if a mapped page already exists, so
  // unlike the old placed-resource design there's no per-attempt HRESULT
  // to propagate here.
  bool TryPlaceInFreeList(Page& page, uint32_t page_index, uint64_t bytes,
                          Microsoft::WRL::ComPtr<ID3D12Resource>& out_resource,
                          uint8_t*& out_cpu, D3D12_GPU_VIRTUAL_ADDRESS& out_gpu,
                          Allocation& allocation) {
    for (auto it = page.free_ranges.begin(); it != page.free_ranges.end(); ++it) {
      const uint64_t range_end = it->first + it->second;
      auto range = PlanBufferHeapAllocation(it->first, range_end, bytes, kAlignment);
      if (!range) continue;  // doesn't fit here
      const uint64_t original_offset = it->first;
      page.free_ranges.erase(it);
      if (range->offset > original_offset)
        page.free_ranges[original_offset] = range->offset - original_offset;
      if (range_end > range->end) page.free_ranges[range->end] = range_end - range->end;
      out_resource = page.resource;
      out_cpu = page.mapped + range->offset;
      out_gpu = page.gpu_base + range->offset;
      allocation = {page_index, range->offset, bytes};
      ++placed_;
      return true;
    }
    return false;
  }

  std::vector<Page> pages_;
  bool failed_ = false;
  HRESULT failure_ = S_OK;
  uint64_t placed_ = 0, freed_ = 0, dedicated_fallbacks_ = 0;
};
}  // namespace superman_returns::native
