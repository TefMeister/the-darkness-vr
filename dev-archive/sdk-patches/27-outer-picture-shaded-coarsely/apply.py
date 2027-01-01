"""SDK patch 27 (The Darkness VR, DRK-103): the outer part of the eye's picture shaded more coarsely.

Direct3D 12 variable rate shading, tier 2: a small "rate picture" says, tile by tile, how many pixels share one
run of the pixel shader. The middle of the eye's picture stays full, a ring round it and the part beyond get the
rates the game program names. Depth and coverage stay at full size.

OFF unless the game program asks: bit 4 (16) of dk_layer_switches, and its new export
    uint32_t dk_layer_foveate(float* v, uint32_t n)     asked once per submission while the bit is set; 0 = off
        v[0] v[1] the middle (fractions of the picture), v[2] v[3] the two radii (half-heights of the picture),
        v[4] v[5] the ring's and the outer part's rate (Direct3D's codes: 0 = 1x1, 5 = 2x2, 10 = 4x4 ...),
        v[6] v[7] the picture's width and height in the game's pixels (1280 x 720).
A draw uses the rate picture only when dk_draw_ndc (SDK patch 18) answers with bit 1 (2) set for it ("a draw of the
scene"), it writes colour, and it goes to the whole eye picture (dk_foveate.h, DkFoveateDrawWanted). Everything the
layer draws by itself (transfers, resolves, clears, the swap) takes the rate picture off first.
With the bit clear nothing is made and no command is added: one test per draw and one per submission.

New files (beside this script in the repo): include/rex/graphics/dk_foveate.h, tests/dk_foveate_test.cpp.
Applies to the ReXGlue SDK v0.10.0 tree that already carries patches 04 to 26. Each replacement must match
exactly once; the script stops without writing anything if one does not.
Usage: python apply.py <sdk root> [--undo]     (--undo takes exactly these edits out again)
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


H = "include/rex/graphics/d3d12/command_processor.h"
C = "src/graphics/d3d12/command_processor.cpp"
DH = "include/rex/graphics/d3d12/deferred_command_list.h"
DC = "src/graphics/d3d12/deferred_command_list.cpp"

# --- the deferred command list: one new command -----------------------------------------------------
edit(DH,
     '''  void D3DResolveQueryData(ID3D12QueryHeap* query_heap, D3D12_QUERY_TYPE type, UINT start_index,
''',
     '''  // DK (SDK patch 27): the rate picture for the draws that follow (nullptr takes it off again).
  // Played only when the fifth command-list interface was handed over.
  void DkSetShadingRateImage(ID3D12Resource* image) {
    auto& args = *reinterpret_cast<DkSetShadingRateImageArguments*>(
        WriteCommand(Command::kDkSetShadingRateImage, sizeof(DkSetShadingRateImageArguments)));
    args.image = image;
  }
  void DkSetCommandList5(ID3D12GraphicsCommandList5* command_list_5) {
    dk_command_list_5_ = command_list_5;
  }

  void D3DResolveQueryData(ID3D12QueryHeap* query_heap, D3D12_QUERY_TYPE type, UINT start_index,
''')
edit(DH,
     '''    kD3DEndQuery,
    kD3DResolveQueryData,
''',
     '''    kD3DEndQuery,
    kDkSetShadingRateImage,
    kD3DResolveQueryData,
''')
edit(DH,
     '''  struct D3DIASetVertexBuffersHeader {
''',
     '''  struct DkSetShadingRateImageArguments {
    ID3D12Resource* image;
  };

  struct D3DIASetVertexBuffersHeader {
''')
edit(DH,
     '''  const D3D12CommandProcessor& command_processor_;

''',
     '''  const D3D12CommandProcessor& command_processor_;
  ID3D12GraphicsCommandList5* dk_command_list_5_ = nullptr;  // DK (SDK patch 27), not owned

''')
edit(DC,
     '''      case Command::kD3DEndQuery: {
        auto& args = *reinterpret_cast<const D3DQueryArguments*>(stream);
        command_list->EndQuery(args.query_heap, args.type, args.index);
      } break;
''',
     '''      case Command::kD3DEndQuery: {
        auto& args = *reinterpret_cast<const D3DQueryArguments*>(stream);
        command_list->EndQuery(args.query_heap, args.type, args.index);
      } break;
      case Command::kDkSetShadingRateImage: {  // DK (SDK patch 27)
        auto& args = *reinterpret_cast<const DkSetShadingRateImageArguments*>(stream);
        if (dk_command_list_5_ != nullptr) {
          if (args.image != nullptr) {
            // The draw's own rate stays 1x1 and passes through the per-primitive step; the second
            // step lets the rate picture decide (with both steps passing through, the default, the
            // picture would be ignored).
            static const D3D12_SHADING_RATE_COMBINER
                kImageDecides[D3D12_RS_SET_SHADING_RATE_COMBINER_COUNT] = {
                    D3D12_SHADING_RATE_COMBINER_PASSTHROUGH, D3D12_SHADING_RATE_COMBINER_OVERRIDE};
            dk_command_list_5_->RSSetShadingRate(D3D12_SHADING_RATE_1X1, kImageDecides);
            dk_command_list_5_->RSSetShadingRateImage(args.image);
          } else {
            dk_command_list_5_->RSSetShadingRateImage(nullptr);
            dk_command_list_5_->RSSetShadingRate(D3D12_SHADING_RATE_1X1, nullptr);
          }
        }
      } break;
''')

# --- the command processor's header ---------------------------------------------------------------
edit(H,
     '''#include <rex/graphics/dk_card_times.h>
''',
     '''#include <rex/graphics/dk_card_times.h>
#include <rex/graphics/dk_foveate.h>
''')
edit(H,
     '''  void DkLayerTell(const uint64_t* ticks);  // 5 clock readings round the hand-over to Direct3D
''',
     '''  void DkLayerTell(const uint64_t* ticks);  // 5 clock readings round the hand-over to Direct3D
  // DK (SDK patch 27): the outer part of the eye's picture shaded more coarsely (dk_foveate.h). Off unless
  // the game program's switches ask for it.
  void DkFoveateAsk(uint32_t switches);                           // once per submission
  bool DkFoveateSupported();                                      // asks the card, once
  void DkFoveateDraw(int draw_kind, uint32_t normalized_color_mask);  // before each draw of the game's
  void DkFoveateBind(ID3D12Resource* picture);                    // nullptr takes it off
  ID3D12Resource* DkFoveatePicture();                             // the rate picture for the shape at hand
  struct DkFoveatePictureEntry {
    DkFoveateShape shape;
    uint32_t width = 0;   // of the eye's picture, host pixels
    uint32_t height = 0;
    uint64_t last_submission = 0;
    Microsoft::WRL::ComPtr<ID3D12Resource> texture;
    Microsoft::WRL::ComPtr<ID3D12Resource> upload;
  };
  static constexpr size_t kDkFoveatePicturesMost = 8;  // shapes kept at once (a dial being turned makes new ones)
  std::vector<DkFoveatePictureEntry> dk_fov_pictures_;
  Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList5> dk_fov_list_;
  ID3D12Resource* dk_fov_bound_ = nullptr;  // what the command list at hand has set
  DkFoveateShape dk_fov_shape_;
  DkFoveateShape dk_fov_shape_said_;
  int dk_fov_support_ = 0;  // 0 not asked yet, 1 the card can, -1 it cannot
  bool dk_fov_on_ = false;
  bool dk_fov_additional_rates_ = false;
  uint32_t dk_fov_tile_ = 0;
  uint32_t dk_fov_picture_width_ = 0;  // the game's pixels
  uint32_t dk_fov_picture_height_ = 0;
  uint64_t dk_fov_draws_ = 0;
  uint64_t dk_fov_binds_ = 0;
  uint64_t dk_fov_made_ = 0;
''')

# --- the command processor -----------------------------------------------------------------------
edit(C,
     '''  shared_memory_->DkSetSwitches(switches ? switches() : 0u);
}
''',
     '''  const uint32_t dk_switches = switches ? switches() : 0u;
  shared_memory_->DkSetSwitches(dk_switches);
  DkFoveateAsk(dk_switches);  // SDK patch 27
}

// DK (SDK patch 27): the outer part of the eye's picture shaded more coarsely, see dk_foveate.h.
bool D3D12CommandProcessor::DkFoveateSupported() {
  if (dk_fov_support_ != 0) {
    return dk_fov_support_ > 0;
  }
  dk_fov_support_ = -1;
  D3D12_FEATURE_DATA_D3D12_OPTIONS6 options = {};
  ID3D12Device* device = GetD3D12Provider().GetDevice();
  if (FAILED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS6, &options, sizeof(options)))) {
    REXGPU_ERROR("foveate: the card's driver does not answer the question (OPTIONS6)");
    return false;
  }
  if (options.VariableShadingRateTier < D3D12_VARIABLE_SHADING_RATE_TIER_2 ||
      options.ShadingRateImageTileSize == 0) {
    REXGPU_ERROR("foveate: the card has no rate picture (tier {}, tile {})",
                 int(options.VariableShadingRateTier), options.ShadingRateImageTileSize);
    return false;
  }
  if (!dk_fov_list_) {
    REXGPU_ERROR("foveate: no fifth command-list interface");
    return false;
  }
  dk_fov_tile_ = options.ShadingRateImageTileSize;
  dk_fov_additional_rates_ = options.AdditionalShadingRatesSupported != FALSE;
  dk_fov_support_ = 1;
  REXGPU_INFO("foveate: the card can (tier {}, tile {}, the rates beyond 2x2 {})",
              int(options.VariableShadingRateTier), dk_fov_tile_,
              dk_fov_additional_rates_ ? "too" : "not");
  return true;
}

void D3D12CommandProcessor::DkFoveateAsk(uint32_t switches) {
  dk_fov_bound_ = nullptr;  // a new command list starts with no rate picture
  bool on = (switches & kDkSwitchFoveate) != 0;
  if (!on && !dk_fov_on_) {
    return;
  }
  float v[kDkFoveateValues] = {};
  if (on) {
    using FoveateFn = uint32_t (*)(float* v, uint32_t n);
    static const FoveateFn foveate = [] {
      HMODULE exe = GetModuleHandleW(nullptr);
      return exe ? reinterpret_cast<FoveateFn>(
                       reinterpret_cast<void*>(GetProcAddress(exe, "dk_layer_foveate")))
                 : nullptr;
    }();
    on = foveate && foveate(v, kDkFoveateValues) != 0 && DkFoveateSupported();
  }
  DkFoveateShape shape;
  if (on) {
    shape = DkFoveateMakeShape(v, dk_fov_additional_rates_);
    dk_fov_picture_width_ = uint32_t(std::max(v[6], 0.0f) + 0.5f);
    dk_fov_picture_height_ = uint32_t(std::max(v[7], 0.0f) + 0.5f);
    on = dk_fov_picture_width_ != 0 && dk_fov_picture_height_ != 0;
  }
  if (on && (!dk_fov_on_ || !(shape == dk_fov_shape_said_))) {
    const uint32_t width = dk_fov_picture_width_ * texture_cache_->draw_resolution_scale_x();
    const uint32_t height = dk_fov_picture_height_ * texture_cache_->draw_resolution_scale_y();
    const float aspect = float(dk_fov_picture_width_) / float(dk_fov_picture_height_);
    REXGPU_INFO(
        "foveate on: middle {:.3f} {:.3f}, radii {:.3f} {:.3f}, rates {} {}, picture {} x {}, "
        "shading work left {:.3f}",
        shape.cx_f(), shape.cy_f(), shape.r1_f(), shape.r2_f(), shape.ring, shape.outer, width, height,
        DkFoveateWorkLeft(dk_fov_tile_, width, height, aspect, shape));
    dk_fov_shape_said_ = shape;
  }
  if (!on && dk_fov_on_) {
    REXGPU_INFO("foveate off: {} draws used a rate picture, set or taken off {} times, {} pictures made",
                dk_fov_draws_, dk_fov_binds_, dk_fov_made_);
    dk_fov_draws_ = dk_fov_binds_ = 0;
  }
  dk_fov_shape_ = shape;
  dk_fov_on_ = on;
}

void D3D12CommandProcessor::DkFoveateBind(ID3D12Resource* picture) {
  if (dk_fov_bound_ == picture) {
    return;
  }
  dk_fov_bound_ = picture;
  ++dk_fov_binds_;
  deferred_command_list_.DkSetShadingRateImage(picture);
}

void D3D12CommandProcessor::DkFoveateDraw(int draw_kind, uint32_t normalized_color_mask) {
  if (!dk_fov_on_) {
    return;
  }
  const RegisterFile& regs = *register_file_;
  auto vte = regs.Get<reg::PA_CL_VTE_CNTL>();
  const float viewport_width = 2.0f * std::fabs(regs.Get<float>(XE_GPU_REG_PA_CL_VPORT_XSCALE));
  const uint32_t surface_pitch = uint32_t(regs.Get<reg::RB_SURFACE_INFO>().surface_pitch);
  ID3D12Resource* picture = nullptr;
  if (DkFoveateDrawWanted(draw_kind, normalized_color_mask, vte.vport_x_scale_ena != 0, viewport_width,
                          surface_pitch, dk_fov_picture_width_)) {
    picture = DkFoveatePicture();
    if (picture) {
      ++dk_fov_draws_;
    }
  }
  DkFoveateBind(picture);
}

ID3D12Resource* D3D12CommandProcessor::DkFoveatePicture() {
  const uint32_t width = dk_fov_picture_width_ * texture_cache_->draw_resolution_scale_x();
  const uint32_t height = dk_fov_picture_height_ * texture_cache_->draw_resolution_scale_y();
  for (DkFoveatePictureEntry& entry : dk_fov_pictures_) {
    if (entry.width == width && entry.height == height && entry.shape == dk_fov_shape_) {
      entry.last_submission = submission_current_;
      return entry.texture.Get();
    }
  }
  if (dk_fov_pictures_.size() >= kDkFoveatePicturesMost) {
    // Room is made by the one used longest ago, if the card is done with it; if not, this draw goes without.
    auto oldest = std::min_element(dk_fov_pictures_.begin(), dk_fov_pictures_.end(),
                                   [](const DkFoveatePictureEntry& a, const DkFoveatePictureEntry& b) {
                                     return a.last_submission < b.last_submission;
                                   });
    if (oldest->last_submission > submission_completed_) {
      return nullptr;
    }
    dk_fov_pictures_.erase(oldest);
  }
  const uint32_t tiles_x = DkFoveateTiles(width, dk_fov_tile_);
  const uint32_t tiles_y = DkFoveateTiles(height, dk_fov_tile_);
  if (!tiles_x || !tiles_y) {
    return nullptr;
  }
  ID3D12Device* device = GetD3D12Provider().GetDevice();
  DkFoveatePictureEntry entry;
  entry.shape = dk_fov_shape_;
  entry.width = width;
  entry.height = height;
  entry.last_submission = submission_current_;
  // One byte a tile, one mip, no render-target flag: what Direct3D asks of a rate picture.
  D3D12_RESOURCE_DESC texture_desc = {};
  texture_desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
  texture_desc.Width = tiles_x;
  texture_desc.Height = tiles_y;
  texture_desc.DepthOrArraySize = 1;
  texture_desc.MipLevels = 1;
  texture_desc.Format = DXGI_FORMAT_R8_UINT;
  texture_desc.SampleDesc.Count = 1;
  texture_desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
  D3D12_HEAP_PROPERTIES texture_heap = {};
  texture_heap.Type = D3D12_HEAP_TYPE_DEFAULT;
  if (FAILED(device->CreateCommittedResource(&texture_heap, D3D12_HEAP_FLAG_NONE, &texture_desc,
                                             D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                             IID_PPV_ARGS(&entry.texture)))) {
    REXGPU_ERROR("foveate: no rate picture of {} x {} tiles", tiles_x, tiles_y);
    return nullptr;
  }
  D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint = {};
  UINT64 upload_bytes = 0;
  device->GetCopyableFootprints(&texture_desc, 0, 1, 0, &footprint, nullptr, nullptr, &upload_bytes);
  D3D12_HEAP_PROPERTIES upload_heap = {};
  upload_heap.Type = D3D12_HEAP_TYPE_UPLOAD;
  D3D12_RESOURCE_DESC upload_desc = {};
  upload_desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
  upload_desc.Width = upload_bytes;
  upload_desc.Height = 1;
  upload_desc.DepthOrArraySize = 1;
  upload_desc.MipLevels = 1;
  upload_desc.Format = DXGI_FORMAT_UNKNOWN;
  upload_desc.SampleDesc.Count = 1;
  upload_desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  void* mapping = nullptr;
  D3D12_RANGE nothing_read = {0, 0};
  if (FAILED(device->CreateCommittedResource(&upload_heap, D3D12_HEAP_FLAG_NONE, &upload_desc,
                                             D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                             IID_PPV_ARGS(&entry.upload))) ||
      FAILED(entry.upload->Map(0, &nothing_read, &mapping)) || mapping == nullptr) {
    REXGPU_ERROR("foveate: no upload buffer for the rate picture");
    return nullptr;
  }
  DkFoveateFill(static_cast<uint8_t*>(mapping) + footprint.Offset, footprint.Footprint.RowPitch,
                dk_fov_tile_, width, height,
                float(dk_fov_picture_width_) / float(dk_fov_picture_height_), dk_fov_shape_);
  entry.upload->Unmap(0, nullptr);
  D3D12_TEXTURE_COPY_LOCATION copy_to = {};
  copy_to.pResource = entry.texture.Get();
  copy_to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  copy_to.SubresourceIndex = 0;
  D3D12_TEXTURE_COPY_LOCATION copy_from = {};
  copy_from.pResource = entry.upload.Get();
  copy_from.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  copy_from.PlacedFootprint = footprint;
  deferred_command_list_.D3DCopyTextureRegion(&copy_to, 0, 0, 0, &copy_from, nullptr);
  PushTransitionBarrier(entry.texture.Get(), D3D12_RESOURCE_STATE_COPY_DEST,
                        D3D12_RESOURCE_STATE_SHADING_RATE_SOURCE);
  SubmitBarriers();
  ++dk_fov_made_;
  dk_fov_pictures_.push_back(entry);
  return dk_fov_pictures_.back().texture.Get();
}
''')
edit(C,
     '''  command_list_->QueryInterface(IID_PPV_ARGS(&command_list_1_));
''',
     '''  command_list_->QueryInterface(IID_PPV_ARGS(&command_list_1_));
  // DK (SDK patch 27): the fifth interface carries the shading-rate calls. Optional too.
  command_list_->QueryInterface(IID_PPV_ARGS(&dk_fov_list_));
  deferred_command_list_.DkSetCommandList5(dk_fov_list_.Get());
''')
edit(C,
     '''  dk_card_heap_.Reset();
  dk_card_buffer_.Reset();

  ui::d3d12::util::ReleaseAndNull(readback_buffer_);
''',
     '''  dk_card_heap_.Reset();
  dk_card_buffer_.Reset();
  dk_fov_on_ = false;  // SDK patch 27
  dk_fov_bound_ = nullptr;
  dk_fov_support_ = 0;
  dk_fov_pictures_.clear();
  deferred_command_list_.DkSetCommandList5(nullptr);
  dk_fov_list_.Reset();

  ui::d3d12::util::ReleaseAndNull(readback_buffer_);
''')
edit(C,
     '''void D3D12CommandProcessor::SetExternalPipeline(ID3D12PipelineState* pipeline) {
  if (current_external_pipeline_ != pipeline) {
''',
     '''void D3D12CommandProcessor::SetExternalPipeline(ID3D12PipelineState* pipeline) {
  if (dk_fov_bound_) {
    DkFoveateBind(nullptr);  // SDK patch 27: what the layer draws by itself is never shaded coarsely
  }
  if (current_external_pipeline_ != pipeline) {
''')
edit(C,
     '''  // DK_HUD (Darkness VR, 2026-11-30, SDK patch 18): the game program may move and size this one draw on the
''',
     '''  int dk_draw_kind = 0;  // SDK patch 27: dk_draw_ndc's answer
  // DK_HUD (Darkness VR, 2026-11-30, SDK patch 18): the game program may move and size this one draw on the
''')
edit(C,
     '''    if (draw_ndc) {
      draw_ndc(vertex_shader->ucode_data_hash(), pixel_shader ? pixel_shader->ucode_data_hash() : 0u,
               regs[XE_GPU_REG_PA_CL_VTE_CNTL], regs[XE_GPU_REG_RB_DEPTHCONTROL], regs[XE_GPU_REG_RB_COLOR_INFO],
               viewport_info.ndc_scale, viewport_info.ndc_offset);
    }
  }
''',
     '''    if (draw_ndc) {
      dk_draw_kind = draw_ndc(
               vertex_shader->ucode_data_hash(), pixel_shader ? pixel_shader->ucode_data_hash() : 0u,
               regs[XE_GPU_REG_PA_CL_VTE_CNTL], regs[XE_GPU_REG_RB_DEPTHCONTROL], regs[XE_GPU_REG_RB_COLOR_INFO],
               viewport_info.ndc_scale, viewport_info.ndc_offset);
    }
  }
  // SDK patch 27: the rate picture on for a draw of the scene into the eye's picture, off for any other.
  DkFoveateDraw(is_rasterization_done ? dk_draw_kind : 0, normalized_color_mask);
''')
edit(C,
     '''    DkPassMarkerClose();  // DK_GPU_MARKERS: ranges must not cross a command list

    uint64_t dk_ticks[5];  // DK (SDK patch 25)
''',
     '''    DkPassMarkerClose();  // DK_GPU_MARKERS: ranges must not cross a command list
    DkFoveateBind(nullptr);  // SDK patch 27: nor does a rate picture

    uint64_t dk_ticks[5];  // DK (SDK patch 25)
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
if not undo:
    shutil.copyfile(os.path.join(here, "dk_foveate.h"),
                    os.path.join(root, "include", "rex", "graphics", "dk_foveate.h"))
    shutil.copyfile(os.path.join(here, "dk_foveate_test.cpp"),
                    os.path.join(root, "tests", "dk_foveate_test.cpp"))
print("%d edits in %d files" % (len(edits), len(loaded)))
