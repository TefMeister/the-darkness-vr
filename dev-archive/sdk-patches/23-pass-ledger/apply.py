"""SDK patch 23 (The Darkness VR, DRK-073 stage 0): the pass ledger.

Applies to the ReXGlue SDK v0.10.0 tree that already carries patches 04 to 22. Each replacement
must match exactly once; the script stops without writing anything if one does not.
New files (copied beside this script in the repo): include/rex/graphics/dk_pass_ledger.h,
tests/dk_pass_ledger_test.cpp.
Usage: python apply.py <sdk root>
"""
import io
import os
import shutil
import sys

root = sys.argv[1].rstrip("/\\")
here = os.path.dirname(os.path.abspath(__file__))
edits = []


def edit(path, old, new):
    edits.append((path, old, new))


# --- the texture cache: say what a bound texture is ------------------------------------------
edit("include/rex/graphics/pipeline/texture/cache.h",
     '''    return (binding->texture && binding->texture->key().scaled_resolve) ||
           (binding->texture_signed && binding->texture_signed->key().scaled_resolve);
  }

 protected:
''',
     '''    return (binding->texture && binding->texture->key().scaled_resolve) ||
           (binding->texture_signed && binding->texture_signed->key().scaled_resolve);
  }
  // DK (SDK patch 23): what the texture bound at a fetch constant is, for the pass ledger.
  // False when nothing valid is bound there.
  bool DkGetActiveTextureInfo(uint32_t fetch_constant_index, uint32_t* guest_address,
                              uint32_t* width, uint32_t* height, uint32_t* format,
                              bool* from_resolve) const {
    const TextureBinding* binding = GetValidTextureBinding(fetch_constant_index);
    if (!binding) {
      return false;
    }
    *guest_address = uint32_t(binding->key.base_page) << 12;
    *width = binding->key.GetWidth();
    *height = binding->key.GetHeight();
    *format = uint32_t(binding->key.format);
    *from_resolve = IsActiveTextureResolutionScaled(fetch_constant_index);
    return true;
  }

 protected:
''')

# --- the command processor's header ------------------------------------------------------------
edit("include/rex/graphics/d3d12/command_processor.h",
     '''#include <rex/graphics/d3d12/deferred_command_list.h>
''',
     '''#include <rex/graphics/d3d12/deferred_command_list.h>
#include <rex/graphics/dk_pass_ledger.h>
''')
edit("include/rex/graphics/d3d12/command_processor.h",
     '''  void DkPassMarkerClose();

 private:
''',
     '''  void DkPassMarkerClose();
  // DK_PASS_LEDGER (SDK patch 23): a frame taken apart into passes and resolves, written to a file.
  // The render target cache reports each resolve here.
  DkPassLedger& dk_ledger() { return dk_ledger_; }
  static uint64_t DkLedgerTicks();

 private:
  void DkLedgerSwap();
''')
edit("include/rex/graphics/d3d12/command_processor.h",
     '''  uint32_t dk_pass_key_[6] = {};
''',
     '''  uint32_t dk_pass_key_[6] = {};
  DkPassLedger dk_ledger_;
  uint32_t dk_ledger_swaps_ = 0;
  char dk_ledger_tag_[64] = {};
''')

# --- the command processor ----------------------------------------------------------------------
edit("src/graphics/d3d12/command_processor.cpp",
     '''void D3D12CommandProcessor::DkPassMarkerClose() {
  if (!dk_pass_open_) {
    return;
  }
  dk_pass_open_ = false;
  PopDebugMarker();
}
''',
     '''void D3D12CommandProcessor::DkPassMarkerClose() {
  if (!dk_pass_open_) {
    return;
  }
  dk_pass_open_ = false;
  if (dk_ledger_.recording()) {
    dk_ledger_.ClosePass(DkLedgerTicks());
  }
  PopDebugMarker();
}

uint64_t D3D12CommandProcessor::DkLedgerTicks() {
  return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
                      std::chrono::steady_clock::now().time_since_epoch())
                      .count());
}

// DK_PASS_LEDGER=<file> (SDK patch 23). Unset: one pointer test per swap, nothing else.
// Set: every 20th swap looks for "<file>.go"; its text is "<frames> <draw lines 0|1> <tag>".
// The file is removed, the next <frames> whole frames are recorded and written to
// "<file>.<tag>.tsv" (or "<file>" without a tag). dk_passes.py arm does the asking and the waiting.
void D3D12CommandProcessor::DkLedgerSwap() {
  static const char* const path = [] {
    const char* e = std::getenv("DK_PASS_LEDGER");
    if (e != nullptr && e[0] != 0) {
      REXGPU_INFO("pass ledger on (DK_PASS_LEDGER={})", e);
      return e;
    }
    return static_cast<const char*>(nullptr);
  }();
  if (path == nullptr) {
    return;
  }
  if (dk_ledger_.armed()) {
    if (!dk_ledger_.Swap(sbs_swap_eye_, sbs_swap_serial_, DkLedgerTicks())) {
      return;
    }
    char note[160];
    std::snprintf(note, sizeof(note), "tag %s\\tdraw scale %ux%u",
                  dk_ledger_tag_[0] ? dk_ledger_tag_ : "-",
                  uint32_t(texture_cache_->draw_resolution_scale_x()),
                  uint32_t(texture_cache_->draw_resolution_scale_y()));
    std::string text = dk_ledger_.ToText(UINT64_C(1000000000), note);
    std::string out = path;
    if (dk_ledger_tag_[0]) {
      out += ".";
      out += dk_ledger_tag_;
      out += ".tsv";
    }
    std::FILE* file = std::fopen(out.c_str(), "wb");
    if (file) {
      std::fwrite(text.data(), 1, text.size(), file);
      std::fclose(file);
      REXGPU_INFO("pass ledger written: {} ({} bytes)", out, text.size());
    } else {
      REXGPU_ERROR("pass ledger: could not write {}", out);
    }
    return;
  }
  if (++dk_ledger_swaps_ % 20 != 0) {
    return;
  }
  std::string go = std::string(path) + ".go";
  std::FILE* file = std::fopen(go.c_str(), "rb");
  if (!file) {
    return;
  }
  char text[128] = {};
  size_t got = std::fread(text, 1, sizeof(text) - 1, file);
  text[got] = 0;
  std::fclose(file);
  std::remove(go.c_str());
  unsigned frames = 4;
  unsigned draw_lines = 0;
  char tag[64] = {};
  std::sscanf(text, "%u %u %63s", &frames, &draw_lines, tag);
  for (char& c : tag) {  // the tag becomes part of a file name
    bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                 c == '-' || c == '_' || c == 0;
    if (!plain) {
      c = '_';
    }
  }
  std::memcpy(dk_ledger_tag_, tag, sizeof(dk_ledger_tag_));
  dk_ledger_.Arm(frames ? frames : 4, draw_lines != 0);
  REXGPU_INFO("pass ledger asked for: {} frames, draw lines {}, tag {}", frames, draw_lines, tag);
}
''')
edit("src/graphics/d3d12/command_processor.cpp",
     '''                                               uint32_t normalized_color_mask) {
  if (!debug_markers_enabled_) {
    return;
  }
''',
     '''                                               uint32_t normalized_color_mask) {
  if (!debug_markers_enabled_ && !dk_ledger_.recording()) {
    return;
  }
''')
edit("src/graphics/d3d12/command_processor.cpp",
     '''  DkPassMarkerClose();
  std::memcpy(dk_pass_key_, key, sizeof(key));
''',
     '''  DkPassMarkerClose();
  std::memcpy(dk_pass_key_, key, sizeof(key));
  if (dk_ledger_.recording()) {
    dk_ledger_.BeginPass(key, uint32_t(rb_surface_info.surface_pitch),
                         UINT32_C(1) << uint32_t(rb_surface_info.msaa_samples),
                         normalized_color_mask == 0, DkLedgerTicks());
  }
''')
edit("src/graphics/d3d12/command_processor.cpp",
     '''  // DK_GPU_MARKERS: the last layout range of the frame ends here.
  DkPassMarkerClose();
  dk_pass_index_ = 0;
''',
     '''  // DK_GPU_MARKERS: the last layout range of the frame ends here.
  DkPassMarkerClose();
  dk_pass_index_ = 0;
  DkLedgerSwap();
''')
edit("src/graphics/d3d12/command_processor.cpp",
     '''  if (debug_markers_enabled_ && is_rasterization_done) {
    DkPassMarkerUpdate(normalized_depth_control, normalized_color_mask);
  }
''',
     '''  if ((debug_markers_enabled_ || dk_ledger_.recording()) && is_rasterization_done) {
    DkPassMarkerUpdate(normalized_depth_control, normalized_color_mask);
  }
''')
edit("src/graphics/d3d12/command_processor.cpp",
     '''  draw_util::Scissor scissor;
  draw_util::GetScissor(regs, scissor);
  scissor.offset[0] *= draw_resolution_scale_x;
''',
     '''  // DK_PASS_LEDGER (SDK patch 23): this draw, for the pass it is in. Only while a frame is recorded.
  if (dk_ledger_.recording() && is_rasterization_done) {
    const uint32_t* dk_constants =
        reinterpret_cast<const uint32_t*>(&regs.values[XE_GPU_REG_SHADER_CONSTANT_000_X]);
    uint64_t dk_vs_const = DkPassLedger::HashConstants(
        vertex_shader->constant_register_map().float_bitmap, dk_constants);
    uint64_t dk_ps_const =
        pixel_shader ? DkPassLedger::HashConstants(
                           pixel_shader->constant_register_map().float_bitmap,
                           dk_constants + 256 * 4)
                     : DkPassLedger::kHashStart;
    uint32_t dk_textures = used_texture_mask;
    uint32_t dk_texture_index;
    while (rex::bit_scan_forward(dk_textures, &dk_texture_index)) {
      dk_textures &= ~(uint32_t(1) << dk_texture_index);
      uint32_t dk_address, dk_width, dk_height, dk_format;
      bool dk_from_resolve;
      if (texture_cache_->DkGetActiveTextureInfo(dk_texture_index, &dk_address, &dk_width,
                                                 &dk_height, &dk_format, &dk_from_resolve)) {
        dk_ledger_.Texture(dk_address, dk_width, dk_height, dk_format, dk_from_resolve);
      }
    }
    dk_ledger_.Draw(vertex_shader->ucode_data_hash(),
                    pixel_shader ? pixel_shader->ucode_data_hash() : 0u, dk_vs_const, dk_ps_const,
                    uint32_t(primitive_processing_result.host_draw_vertex_count),
                    regs[XE_GPU_REG_PA_CL_VTE_CNTL], viewport_info.xy_extent[0],
                    viewport_info.xy_extent[1]);
  }

  draw_util::Scissor scissor;
  draw_util::GetScissor(regs, scissor);
  scissor.offset[0] *= draw_resolution_scale_x;
''')

# --- the render target cache: every resolve -----------------------------------------------------
edit("src/graphics/d3d12/render_target_cache.cpp",
     '''  // DK_GPU_MARKERS: one range per resolve (copy to a texture and / or clear), ended on every return.
''',
     '''  // DK_PASS_LEDGER (SDK patch 23): the resolve as a record of the frame.
  if (command_processor_.dk_ledger().recording()) {
    bool dk_ledger_depth =
        resolve_info.rb_copy_control.copy_src_select >= xenos::kMaxColorRenderTargets;
    const draw_util::ResolveEdramInfo& dk_ledger_source =
        dk_ledger_depth ? resolve_info.depth_edram_info : resolve_info.color_edram_info;
    command_processor_.dk_ledger().Resolve(
        dk_ledger_depth, uint32_t(dk_ledger_source.base_tiles), uint32_t(dk_ledger_source.format),
        uint32_t(resolve_info.coordinate_info.width_div_8) << 3,
        uint32_t(resolve_info.height_div_8) << 3, uint32_t(resolve_info.copy_dest_extent_start),
        uint32_t(resolve_info.copy_dest_extent_length),
        uint32_t(resolve_info.copy_dest_info.copy_dest_format),
        resolve_info.copy_dest_extent_length != 0, resolve_info.IsClearingColor(),
        resolve_info.IsClearingDepth(), D3D12CommandProcessor::DkLedgerTicks());
  }

  // DK_GPU_MARKERS: one range per resolve (copy to a texture and / or clear), ended on every return.
''')

loaded = {}
for path, old, new in edits:
    full = os.path.join(root, path)
    if full not in loaded:
        with io.open(full, "r", encoding="utf-8", newline="") as f:
            loaded[full] = f.read()
    text = loaded[full]
    crlf = "\r\n" in text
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
shutil.copyfile(os.path.join(here, "dk_pass_ledger.h"),
                os.path.join(root, "include", "rex", "graphics", "dk_pass_ledger.h"))
shutil.copyfile(os.path.join(here, "dk_pass_ledger_test.cpp"),
                os.path.join(root, "tests", "dk_pass_ledger_test.cpp"))
print("copied the two new files; %d edits in %d files" % (len(edits), len(loaded)))
