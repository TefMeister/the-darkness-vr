"""SDK patch 24 (The Darkness VR, DRK-073 stage 1): a side picture drawn once per eye pair.

What the pass ledger showed (2026-12-27, NY3_Mansion): every frame first draws the whole scene into a
small picture (a 512 x 512 viewport in the same surface: the water's mirror image), then the real view. That small picture is
more than half of a frame's draws, and it is drawn again for the second eye. With this patch the game
program can name a viewport size for the frame now being drawn; every draw made with that viewport, and
every resolve that follows such a draw, is skipped, so the textures the first eye's frame resolved stay as
they are and the second eye's main view reads them.

The game program decides (export `dk_frame_mono_size(frame index)`, (width << 16) | height, asked once per frame at its first
draw or resolve; the index is the number of swaps issued so far, the same count `dk_sbs_swap_eye` uses).
A program without the export, or one that answers 0, changes nothing.

Applies to the ReXGlue SDK v0.10.0 tree that already carries patches 04 to 23. Each replacement must
match exactly once; the script stops without writing anything if one does not.
Usage: python apply.py <sdk root>
"""
import io
import os
import sys

root = sys.argv[1].rstrip("/\\")
edits = []


def edit(path, old, new):
    edits.append((path, old, new))


H = "include/rex/graphics/d3d12/command_processor.h"
C = "src/graphics/d3d12/command_processor.cpp"

edit(H,
     '''  char dk_ledger_tag_[64] = {};
''',
     '''  char dk_ledger_tag_[64] = {};
  // DK (SDK patch 24): a side picture drawn once per eye pair. The surface pitch whose draws and
  // resolves are skipped in the frame now being drawn (0 = none), asked from the game program once
  // per frame.
  bool DkMonoSkip(bool is_copy);
  uint32_t dk_mono_size_ = 0;     // (width << 16) | height of the side picture's viewport, guest pixels
  bool dk_mono_asked_ = false;
  bool dk_mono_phase_ = false;    // the draws at hand belong to the side picture (its resolves go with them)
  uint64_t dk_mono_skipped_draws_ = 0;
  uint64_t dk_mono_skipped_copies_ = 0;
''')

edit(C,
     '''void D3D12CommandProcessor::DkLedgerSwap() {
''',
     '''// DK (SDK patch 24): is the draw or resolve at hand part of a side picture this frame leaves out?
// The side picture is told by its viewport (the mansion's mirror image: 512 x 512, drawn into the same
// surface as the 1280 x 720 view, so the surface pitch does not tell them apart [measured 2026-12-27]).
// A draw with that viewport is part of it; a draw with another viewport ends it; a draw with no
// viewport of its own (a clear rectangle) changes nothing and is drawn; a resolve belongs to
// whatever was drawn last.
bool D3D12CommandProcessor::DkMonoSkip(bool is_copy) {
  if (!dk_mono_asked_) {
    dk_mono_asked_ = true;
    using MonoSizeFn = uint32_t (*)(uint64_t frame_index);
    static const MonoSizeFn mono_size = [] {
      HMODULE exe = GetModuleHandleW(nullptr);
      return exe ? reinterpret_cast<MonoSizeFn>(
                       reinterpret_cast<void*>(GetProcAddress(exe, "dk_frame_mono_size")))
                 : nullptr;
    }();
    dk_mono_size_ = mono_size ? mono_size(sbs_issue_index_) : 0;
  }
  if (dk_mono_size_ == 0) {
    return false;
  }
  if (is_copy) {
    return dk_mono_phase_;
  }
  const RegisterFile& regs = *register_file_;
  auto vte = regs.Get<reg::PA_CL_VTE_CNTL>();
  if (!vte.vport_x_scale_ena || !vte.vport_y_scale_ena) {
    return false;
  }
  const float w = 2.0f * std::fabs(regs.Get<float>(XE_GPU_REG_PA_CL_VPORT_XSCALE));
  const float h = 2.0f * std::fabs(regs.Get<float>(XE_GPU_REG_PA_CL_VPORT_YSCALE));
  dk_mono_phase_ = uint32_t(w + 0.5f) == (dk_mono_size_ >> 16) &&
                   uint32_t(h + 0.5f) == (dk_mono_size_ & 0xFFFFu);
  return dk_mono_phase_;
}

void D3D12CommandProcessor::DkLedgerSwap() {
''')

edit(C,
     '''    sbs_swap_eye_ = eye_for_swap ? eye_for_swap(sbs_issue_index_, &sbs_swap_serial_) : -2;
    ++sbs_issue_index_;
''',
     '''    sbs_swap_eye_ = eye_for_swap ? eye_for_swap(sbs_issue_index_, &sbs_swap_serial_) : -2;
    ++sbs_issue_index_;
    dk_mono_asked_ = false;  // DK (SDK patch 24): the next frame asks again
    dk_mono_phase_ = false;
''')

edit(C,
     '''  xenos::EdramMode edram_mode = regs.Get<reg::RB_MODECONTROL>().edram_mode;
  if (edram_mode == xenos::EdramMode::kCopy) {
    // Special copy handling.
    return IssueCopy();
  }

  bool surface_pitch_is_zero = regs.Get<reg::RB_SURFACE_INFO>().surface_pitch == 0;
''',
     '''  xenos::EdramMode edram_mode = regs.Get<reg::RB_MODECONTROL>().edram_mode;
  if (edram_mode == xenos::EdramMode::kCopy) {
    // Special copy handling.
    return IssueCopy();
  }
  if (DkMonoSkip(false)) {  // DK (SDK patch 24): the first eye of this pair drew it
    ++dk_mono_skipped_draws_;
    return true;
  }

  bool surface_pitch_is_zero = regs.Get<reg::RB_SURFACE_INFO>().surface_pitch == 0;
''')

edit(C,
     '''bool D3D12CommandProcessor::IssueCopy() {
#if XE_GPU_FINE_GRAINED_DRAW_SCOPES
  SCOPE_profile_cpu_f("gpu");
#endif  // XE_GPU_FINE_GRAINED_DRAW_SCOPES
  if (!BeginSubmission(true)) {
''',
     '''bool D3D12CommandProcessor::IssueCopy() {
#if XE_GPU_FINE_GRAINED_DRAW_SCOPES
  SCOPE_profile_cpu_f("gpu");
#endif  // XE_GPU_FINE_GRAINED_DRAW_SCOPES
  if (DkMonoSkip(true)) {  // DK (SDK patch 24): the first eye's resolve stays in the texture
    ++dk_mono_skipped_copies_;
    return true;
  }
  if (!BeginSubmission(true)) {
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
print("%d edits in %d files" % (len(edits), len(loaded)))
