// Patch 19 (2026-12-01, The Darkness VR, DRK-021): one picture of the game program's own, hung in the room as an
// OpenXR quad layer on top of the eye pictures (the weapon and power wheels).
//
// The game program draws the picture itself (RGBA, 8 bits each, straight sRGB values, alpha premultiplied) and hands
// it over with rex_xr_overlay() together with where it hangs (a pose in OpenXR local space, the same space as
// rex_xr_sample_head) and its size in metres. The picture is copied into a swapchain of its own only when it changes;
// every frame while it is visible the quad layer goes out after the projection layer, so it is drawn over the world.
//
// Must be included after <openxr/openxr.h> and <openxr/openxr_platform.h> with XR_USE_GRAPHICS_API_D3D12.
#pragma once

#include <cstdint>

#include "rex/graphics/d3d12/xr_output.h"

namespace rex::graphics::d3d12::xr {

struct OverlayFns {
  PFN_xrCreateSwapchain create = nullptr;
  PFN_xrDestroySwapchain destroy = nullptr;
  PFN_xrEnumerateSwapchainImages enumerate = nullptr;
  PFN_xrAcquireSwapchainImage acquire = nullptr;
  PFN_xrWaitSwapchainImage wait = nullptr;
  PFN_xrReleaseSwapchainImage release = nullptr;
};

// Called once per OpenXR frame from SubmitPair (the GPU thread), after the eye pictures are drawn. Returns the quad
// layer to submit after the projection layer, or nullptr when nothing is to be shown. `format` is the eye images'
// swapchain format (the overlay uses the same one). Any failure switches the overlay off for the run, never the eyes.
const XrCompositionLayerBaseHeader* OverlayFrame(XrOutput& o, const OverlayFns& f, XrSession session, XrSpace space,
                                                 ID3D12Device* device, ID3D12CommandQueue* queue, int64_t format);

}  // namespace rex::graphics::d3d12::xr

// For the game program (GetProcAddress on rexgpu-xenos.dll).
//   rgba:   w x h pixels, 4 bytes each (R G B A, sRGB values, alpha premultiplied), rows top to bottom; nullptr keeps
//           the picture already given. w and h at most 2048.
//   pose:   7 floats, position x y z then orientation x y z w, OpenXR local space; the picture faces +Z of this pose
//           (a pose turned like the head faces the head). nullptr keeps the last pose.
//   width_m, height_m: the picture's size in the room, metres (ignored when 0 or less).
//   visible: 1 shows it from the next frame on, 0 hides it.
// Returns 1 when taken, 0 when refused (bad size) or when the SDK has no headset.
extern "C" __declspec(dllexport) int rex_xr_overlay(const uint8_t* rgba, uint32_t w, uint32_t h, const float pose[7],
                                                    float width_m, float height_m, int visible);
