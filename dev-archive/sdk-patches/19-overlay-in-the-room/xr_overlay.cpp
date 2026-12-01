// Patch 19 (2026-12-01): the game program's own picture hung in the room. See xr_overlay.h.
//
// Threads: rex_xr_overlay runs on the game program's threads and only copies into a locked slot; OverlayFrame runs on
// the GPU thread (SubmitPair) and does all OpenXR and D3D12 work. The copy into the swapchain image is recorded on a
// command list of our own and executed on the session's queue before the image is released, which is what
// XR_KHR_D3D12_enable asks for.

#include "rex/graphics/d3d12/xr_output.h"

#include <cstring>
#include <mutex>
#include <vector>

#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D12
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>

#include "xr_overlay.h"

namespace rex::graphics::d3d12::xr {
namespace {

constexpr uint32_t kMaxSide = 2048;

struct Overlay {
  // ---- given by the game program (under mu) ----
  std::mutex mu;
  std::vector<uint8_t> px;
  uint32_t w = 0, h = 0;
  uint64_t version = 0;
  float pose[7] = {0, 0, -1, 0, 0, 0, 1};
  float size[2] = {0.3f, 0.3f};
  bool visible = false;

  // ---- the GPU thread's own ----
  bool failed = false;
  XrSwapchain chain = XR_NULL_HANDLE;
  uint32_t cw = 0, ch = 0;
  std::vector<XrSwapchainImageD3D12KHR> images;
  uint64_t uploaded = 0;
  bool have_image = false;
  std::vector<uint8_t> staging;   // the pixels being uploaded, copied out of the lock
  ID3D12Resource* upload = nullptr;
  uint64_t upload_size = 0;
  ID3D12CommandAllocator* alloc = nullptr;
  ID3D12GraphicsCommandList* list = nullptr;
  ID3D12Fence* fence = nullptr;
  HANDLE event = nullptr;
  uint64_t fence_value = 0;
  uint64_t uploads = 0, shown_frames = 0;
  XrCompositionLayerQuad layer = {XR_TYPE_COMPOSITION_LAYER_QUAD};
};

Overlay& O() {
  static Overlay v;
  return v;
}

bool Off(XrOutput& o, Overlay& v, const char* what, long code) {
  o.Log("[XR] overlay OFF for this run: %s (%ld)", what, code);
  v.failed = true;
  return false;
}

bool IsBgra(int64_t f) {
  return f == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB || f == DXGI_FORMAT_B8G8R8A8_UNORM || f == DXGI_FORMAT_B8G8R8A8_TYPELESS;
}

bool MakeChain(XrOutput& o, Overlay& v, const OverlayFns& f, XrSession session, int64_t format, uint32_t w,
               uint32_t h) {
  if (v.chain != XR_NULL_HANDLE) f.destroy(v.chain);
  v.chain = XR_NULL_HANDLE;
  v.images.clear();
  v.have_image = false;
  XrSwapchainCreateInfo ci = {XR_TYPE_SWAPCHAIN_CREATE_INFO};
  ci.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT |
                  XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
  ci.format = format;
  ci.sampleCount = 1;
  ci.width = w;
  ci.height = h;
  ci.faceCount = 1;
  ci.arraySize = 1;
  ci.mipCount = 1;
  const XrResult r = f.create(session, &ci, &v.chain);
  if (XR_FAILED(r)) return Off(o, v, "xrCreateSwapchain", long(r));
  uint32_t n = 0;
  f.enumerate(v.chain, 0, &n, nullptr);
  v.images.assign(n, {XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR});
  f.enumerate(v.chain, n, &n, reinterpret_cast<XrSwapchainImageBaseHeader*>(v.images.data()));
  if (n == 0) return Off(o, v, "the overlay swapchain has no images", 0);
  v.cw = w;
  v.ch = h;
  o.Log("[XR] overlay swapchain %ux%u, %u images, format %lld", w, h, n, (long long)format);
  return true;
}

bool MakeD3D(XrOutput& o, Overlay& v, ID3D12Device* device) {
  if (v.list) return true;
  HRESULT hr = device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&v.alloc));
  if (FAILED(hr)) return Off(o, v, "CreateCommandAllocator", hr);
  hr = device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, v.alloc, nullptr, IID_PPV_ARGS(&v.list));
  if (FAILED(hr)) return Off(o, v, "CreateCommandList", hr);
  v.list->Close();
  hr = device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&v.fence));
  if (FAILED(hr)) return Off(o, v, "CreateFence", hr);
  v.event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  if (!v.event) return Off(o, v, "CreateEvent", long(GetLastError()));
  return true;
}

void WaitIdle(Overlay& v) {
  if (v.fence && v.fence->GetCompletedValue() < v.fence_value) {
    v.fence->SetEventOnCompletion(v.fence_value, v.event);
    WaitForSingleObject(v.event, 1000);
  }
}

bool Upload(XrOutput& o, Overlay& v, const OverlayFns& f, ID3D12Device* device, ID3D12CommandQueue* queue,
            int64_t format, uint32_t w, uint32_t h) {
  if (!MakeD3D(o, v, device)) return false;
  WaitIdle(v);   // the allocator and the upload buffer are free again
  uint32_t index = 0;
  XrSwapchainImageAcquireInfo ai = {XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
  XrResult r = f.acquire(v.chain, &ai, &index);
  if (XR_FAILED(r)) return Off(o, v, "xrAcquireSwapchainImage", long(r));
  XrSwapchainImageWaitInfo wi = {XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
  wi.timeout = XR_INFINITE_DURATION;
  r = f.wait(v.chain, &wi);
  XrSwapchainImageReleaseInfo ri = {XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
  if (XR_FAILED(r)) {
    f.release(v.chain, &ri);
    return Off(o, v, "xrWaitSwapchainImage", long(r));
  }
  ID3D12Resource* dst = v.images[index].texture;
  const D3D12_RESOURCE_DESC desc = dst->GetDesc();
  D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp = {};
  UINT rows = 0;
  UINT64 row_bytes = 0, total = 0;
  device->GetCopyableFootprints(&desc, 0, 1, 0, &fp, &rows, &row_bytes, &total);
  if (!v.upload || v.upload_size < total) {
    if (v.upload) v.upload->Release();
    v.upload = nullptr;
    D3D12_HEAP_PROPERTIES hp = {D3D12_HEAP_TYPE_UPLOAD};
    D3D12_RESOURCE_DESC bd = {};
    bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    bd.Width = total;
    bd.Height = 1;
    bd.DepthOrArraySize = 1;
    bd.MipLevels = 1;
    bd.SampleDesc.Count = 1;
    bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    const HRESULT hr = device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd,
                                                       D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                       IID_PPV_ARGS(&v.upload));
    if (FAILED(hr)) {
      f.release(v.chain, &ri);
      return Off(o, v, "the upload buffer", hr);
    }
    v.upload_size = total;
  }
  uint8_t* mapped = nullptr;
  const D3D12_RANGE none = {0, 0};
  if (FAILED(v.upload->Map(0, &none, reinterpret_cast<void**>(&mapped)))) {
    f.release(v.chain, &ri);
    return Off(o, v, "Map", 0);
  }
  const bool bgra = IsBgra(format);
  for (uint32_t y = 0; y < h && y < rows; ++y) {
    const uint8_t* s = v.staging.data() + size_t(y) * w * 4;
    uint8_t* d = mapped + fp.Offset + size_t(y) * fp.Footprint.RowPitch;
    if (!bgra) {
      std::memcpy(d, s, size_t(w) * 4);
    } else {
      for (uint32_t x = 0; x < w; ++x) {
        d[4 * x + 0] = s[4 * x + 2];
        d[4 * x + 1] = s[4 * x + 1];
        d[4 * x + 2] = s[4 * x + 0];
        d[4 * x + 3] = s[4 * x + 3];
      }
    }
  }
  v.upload->Unmap(0, nullptr);

  v.alloc->Reset();
  v.list->Reset(v.alloc, nullptr);
  D3D12_RESOURCE_BARRIER b = {};
  b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
  b.Transition.pResource = dst;
  b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
  b.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
  b.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
  v.list->ResourceBarrier(1, &b);
  D3D12_TEXTURE_COPY_LOCATION to = {};
  to.pResource = dst;
  to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  to.SubresourceIndex = 0;
  D3D12_TEXTURE_COPY_LOCATION from = {};
  from.pResource = v.upload;
  from.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  from.PlacedFootprint = fp;
  v.list->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
  b.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
  b.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
  v.list->ResourceBarrier(1, &b);
  v.list->Close();
  ID3D12CommandList* lists[] = {v.list};
  queue->ExecuteCommandLists(1, lists);
  queue->Signal(v.fence, ++v.fence_value);
  f.release(v.chain, &ri);
  v.have_image = true;
  if (++v.uploads <= 3 || (v.uploads % 500) == 0)
    o.Log("[XR] overlay picture %llu uploaded (%ux%u)", (unsigned long long)v.uploads, w, h);
  return true;
}

}  // namespace

const XrCompositionLayerBaseHeader* OverlayFrame(XrOutput& o, const OverlayFns& f, XrSession session, XrSpace space,
                                                 ID3D12Device* device, ID3D12CommandQueue* queue, int64_t format) {
  Overlay& v = O();
  if (v.failed || !f.create || !f.acquire) return nullptr;
  bool visible = false, fresh = false;
  uint32_t w = 0, h = 0;
  float pose[7], size[2];
  {
    std::lock_guard<std::mutex> lock(v.mu);
    visible = v.visible && v.w > 0;
    if (visible && v.version != v.uploaded) {
      v.staging = v.px;
      fresh = true;
      v.uploaded = v.version;
    }
    w = v.w;
    h = v.h;
    std::memcpy(pose, v.pose, sizeof(pose));
    std::memcpy(size, v.size, sizeof(size));
  }
  if (!visible) return nullptr;
  if (fresh) {
    if ((v.cw != w || v.ch != h || v.chain == XR_NULL_HANDLE) && !MakeChain(o, v, f, session, format, w, h))
      return nullptr;
    if (!Upload(o, v, f, device, queue, format, w, h)) return nullptr;
  }
  if (!v.have_image) return nullptr;
  XrCompositionLayerQuad& q = v.layer;
  q = {XR_TYPE_COMPOSITION_LAYER_QUAD};
  q.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
  q.space = space;
  q.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
  q.subImage.swapchain = v.chain;
  q.subImage.imageRect = {{0, 0}, {int32_t(v.cw), int32_t(v.ch)}};
  q.subImage.imageArrayIndex = 0;
  q.pose.position = {pose[0], pose[1], pose[2]};
  q.pose.orientation = {pose[3], pose[4], pose[5], pose[6]};
  q.size = {size[0], size[1]};
  ++v.shown_frames;
  return reinterpret_cast<const XrCompositionLayerBaseHeader*>(&q);
}

}  // namespace rex::graphics::d3d12::xr

extern "C" __declspec(dllexport) int rex_xr_overlay(const uint8_t* rgba, uint32_t w, uint32_t h, const float pose[7],
                                                    float width_m, float height_m, int visible) {
  using rex::graphics::d3d12::xr::kMaxSide;
  auto& v = rex::graphics::d3d12::xr::O();
  if (rgba && (w == 0 || h == 0 || w > kMaxSide || h > kMaxSide)) return 0;
  std::lock_guard<std::mutex> lock(v.mu);
  if (rgba) {
    v.px.assign(rgba, rgba + size_t(w) * h * 4);
    v.w = w;
    v.h = h;
    ++v.version;
  }
  if (pose) std::memcpy(v.pose, pose, sizeof(v.pose));
  if (width_m > 0.0f && height_m > 0.0f) {
    v.size[0] = width_m;
    v.size[1] = height_m;
  }
  v.visible = visible != 0;
  return v.failed ? 0 : 1;
}
