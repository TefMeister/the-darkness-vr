# SDK patch 19 (2026-12-01): the overlay quad layer (xr_overlay.cpp) hooked into SubmitPair, and the file in the build.
import shutil, sys
root = r"D:\the-darkness-build\rexglue-sdk"
out = root + r"\src\graphics\d3d12\xr_output.cpp"
cm = root + r"\src\graphics\CMakeLists.txt"

s = open(out, encoding="utf-8").read()
if "OverlayFrame" not in s:
    import os
    if not os.path.exists(out + ".before-patch19"): shutil.copy(out, out + ".before-patch19")
    a = '#include "xr_blit.h"'
    assert a in s
    s = s.replace(a, a + '\n#include "xr_overlay.h"  // patch 19: the game\'s own picture in the room', 1)
    a = """  const XrCompositionLayerBaseHeader* layers[] = {
      reinterpret_cast<XrCompositionLayerBaseHeader*>(&layer)};"""
    assert a in s
    s = s.replace(a, """  const XrCompositionLayerBaseHeader* layers[2] = {
      reinterpret_cast<XrCompositionLayerBaseHeader*>(&layer), nullptr};
  uint32_t layer_count = 1;""", 1)
    a = """    drawn = ok;
    layer.space = s.local;
    layer.viewCount = 2;
    layer.views = views;"""
    assert a in s
    s = s.replace(a, a + """
    // Patch 19 (2026-12-01, DRK-021): the game program's own picture (the wheels), over the eye pictures.
    if (drawn) {
      xr::OverlayFns of;
      of.create = s.xrCreateSwapchain;
      of.destroy = s.xrDestroySwapchain;
      of.enumerate = s.xrEnumerateSwapchainImages;
      of.acquire = s.xrAcquireSwapchainImage;
      of.wait = s.xrWaitSwapchainImage;
      of.release = s.xrReleaseSwapchainImage;
      if (const XrCompositionLayerBaseHeader* q = xr::OverlayFrame(*this, of, s.session, s.local, device, queue, s.format)) {
        layers[1] = q;
        layer_count = 2;
      }
    }""", 1)
    a = "  ei.layerCount = drawn ? 1 : 0;"
    assert a in s
    s = s.replace(a, "  ei.layerCount = drawn ? layer_count : 0;", 1)
    open(out, "w", encoding="utf-8", newline="\r\n").write(s)
    print("xr_output.cpp patched")
else:
    print("xr_output.cpp already has patch 19")

c = open(cm, encoding="utf-8", newline="").read()
if "xr_overlay.cpp" not in c:
    nl = "\r\n" if "\r\n" in c else "\n"
    a = "        d3d12/xr_blit.cpp"
    assert a in c
    c = c.replace(a, a + nl + "        d3d12/xr_overlay.cpp   # patch 19: the game's own picture in the room", 1)
    open(cm, "w", encoding="utf-8", newline="").write(c)
    print("CMakeLists patched")
