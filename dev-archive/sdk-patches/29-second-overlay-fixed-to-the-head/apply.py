"""SDK patch 29 (The Darkness VR, DRK-105): a second picture of the game program's own, fixed to the HEAD.

Patch 19 hangs one picture in the room (the wheels). This adds a second slot that is submitted in OpenXR's VIEW
space, so it sits still in front of the eyes whatever the head does, with no frame of lag: the dark frame that
stands in for the game's own screen effect while the Darkness speaks.

New export (GetProcAddress on rexgpu-xenos.dll), the same arguments as rex_xr_overlay:
    int rex_xr_veil(const uint8_t* rgba, uint32_t w, uint32_t h, const float pose[7],
                    float width_m, float height_m, int visible)
        pose: in VIEW space (x right, y up, -z ahead of the eyes); the picture faces +Z of the pose, so
        position (0, 0, -2) with no turn is a picture 2 m ahead, facing the eyes.
It goes out after the room picture, so it is on top of everything. A picture that does not change costs no upload:
moving, turning and sizing it is only the pose and the size.

Applies to the ReXGlue SDK v0.10.0 tree that already carries patches 04 to 27. Each replacement must match
exactly once; the script stops without writing anything if one does not.
Usage: python apply.py <sdk root> [--undo]     (--undo takes exactly these edits out again)
"""
import io
import os
import sys

root = sys.argv[1].rstrip("/\\")
edits = []


def edit(path, old, new):
    edits.append((path, old, new))


OC = "src/graphics/d3d12/xr_overlay.cpp"
OH = "src/graphics/d3d12/xr_overlay.h"
XO = "src/graphics/d3d12/xr_output.cpp"

# --- two slots instead of one -----------------------------------------------------------------------
edit(OC,
     '''Overlay& O() {
  static Overlay v;
  return v;
}
''',
     '''// Slot 0: the picture in the room (patch 19). Slot 1: the picture fixed to the head (patch 29).
constexpr int kSlots = 2;
Overlay& O(int slot = 0) {
  static Overlay v[kSlots];
  return v[slot];
}
''')
edit(OC,
     '''                                                 ID3D12Device* device, ID3D12CommandQueue* queue, int64_t format) {
  Overlay& v = O();
''',
     '''                                                 ID3D12Device* device, ID3D12CommandQueue* queue, int64_t format,
                                                 int slot) {
  if (slot < 0 || slot >= kSlots) return nullptr;
  Overlay& v = O(slot);
''')
edit(OC,
     '''  v.visible = visible != 0;
  return v.failed ? 0 : 1;
}
''',
     '''  v.visible = visible != 0;
  return v.failed ? 0 : 1;
}

// Patch 29: the same for the picture fixed to the head (slot 1; its pose is in VIEW space).
extern "C" __declspec(dllexport) int rex_xr_veil(const uint8_t* rgba, uint32_t w, uint32_t h, const float pose[7],
                                                 float width_m, float height_m, int visible) {
  using rex::graphics::d3d12::xr::kMaxSide;
  auto& v = rex::graphics::d3d12::xr::O(1);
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
''')
edit(OH,
     '''                                                 ID3D12Device* device, ID3D12CommandQueue* queue, int64_t format);
''',
     '''                                                 ID3D12Device* device, ID3D12CommandQueue* queue, int64_t format,
                                                 int slot = 0);
''')
edit(OH,
     '''extern "C" __declspec(dllexport) int rex_xr_overlay(const uint8_t* rgba, uint32_t w, uint32_t h, const float pose[7],
                                                    float width_m, float height_m, int visible);
''',
     '''extern "C" __declspec(dllexport) int rex_xr_overlay(const uint8_t* rgba, uint32_t w, uint32_t h, const float pose[7],
                                                    float width_m, float height_m, int visible);

// Patch 29 (DRK-105): a second picture, fixed to the head. The same arguments; the pose is in OpenXR VIEW space
// (position 0 0 -2 with no turn = 2 m ahead of the eyes, facing them). Submitted after the room picture.
extern "C" __declspec(dllexport) int rex_xr_veil(const uint8_t* rgba, uint32_t w, uint32_t h, const float pose[7],
                                                 float width_m, float height_m, int visible);
''')

# --- the frame's layer list: room picture, then the head's -------------------------------------------
edit(XO,
     '''  const XrCompositionLayerBaseHeader* layers[2] = {
      reinterpret_cast<XrCompositionLayerBaseHeader*>(&layer), nullptr};
''',
     '''  const XrCompositionLayerBaseHeader* layers[3] = {
      reinterpret_cast<XrCompositionLayerBaseHeader*>(&layer), nullptr, nullptr};
''')
edit(XO,
     '''        layers[1] = q;
        layer_count = 2;
      }
''',
     '''        layers[1] = q;
        layer_count = 2;
      }
      // Patch 29 (2027-01-01, DRK-105): the picture fixed to the head (VIEW space), on top of everything.
      if (const XrCompositionLayerBaseHeader* q =
              xr::OverlayFrame(*this, of, s.session, s.view, device, queue, s.format, 1)) {
        layers[layer_count++] = q;
      }
''')

loaded = {}
undo = "--undo" in sys.argv
if undo:
    edits = [(path, new, old) for path, old, new in reversed(edits)]
for path, old, new in edits:
    full = os.path.join(root, path)
    if full not in loaded:
        with io.open(full, "r", encoding="utf-8", newline="") as f:
            loaded[full] = f.read()
    text = loaded[full]
    crlf = old not in text   # a file may hold both kinds of line ends: the block itself decides
    o, n = (old.replace("\n", "\r\n"), new.replace("\n", "\r\n")) if crlf else (old, new)
    count = text.count(o)
    if count != 1:
        print("STOP: %s: a block was found %d times, wanted once:\n%s" % (path, count, old[:200]))
        sys.exit(1)
    loaded[full] = text.replace(o, n)
for full, text in loaded.items():
    with io.open(full, "w", encoding="utf-8", newline="") as f:
        f.write(text)
    print("edited", full)
print("%d edits in %d files" % (len(edits), len(loaded)))
