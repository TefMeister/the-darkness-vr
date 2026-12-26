// SDK patch 23 (The Darkness VR, 2026-12-26, DRK-073 stage 0): the pass ledger.
//
// Takes a frame apart: one record per pass (a run of draws into one render-target layout) and one
// per resolve (a copy of the 360's video memory into a texture), for a few frames, written as a
// tab-separated file that dev-archive/build-scripts/dk_passes.py reads.
//
// Nothing here knows a graphics API or a game. The command processor feeds it plain numbers, on its
// own thread only, and gives it the clock (ticks), so the whole of it runs in a number test.
//
// What each number is for (the questions of the plan's stage 0):
//   ticks            the drawing thread's time inside the pass: where the frame's time goes
//   vs_const         a hash of the float constants the vertex shaders of the pass read, draw by draw.
//                    The same value in the left and the right frame of one pair = the pass does not
//                    depend on the eye (a shadow map, a cube map): drawn twice today for nothing
//   ps_const         the same for the pixel shaders: differs alone = lighting that uses the eye's place
//   reads            textures the pass reads that an earlier resolve of the SAME frame wrote: the pass
//                    reads the screen (depth, the frame so far) and needs its own fix later
//   vte and / or     the guest's PA_CL_VTE_CNTL over the pass's draws: tells screen-space rectangles
//                    (already in pixels) from draws that go through a projection
#ifndef REX_GRAPHICS_DK_PASS_LEDGER_H_
#define REX_GRAPHICS_DK_PASS_LEDGER_H_

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace rex::graphics {

class DkPassLedger {
 public:
  // Limits: a record that would pass one is counted, not stored, and the file says so.
  static constexpr uint32_t kMaxFrames = 16;
  static constexpr uint32_t kMaxRecordsPerFrame = 4096;
  static constexpr uint32_t kMaxReadsPerPass = 24;
  static constexpr uint32_t kMaxShadersPerPass = 48;
  static constexpr uint32_t kMaxDrawLines = 60000;

  struct Read {
    uint32_t address = 0;  // guest address of the texture's first byte
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t format = 0;
    int32_t resolve_seq = -1;  // record of this frame that wrote it; -1 = not written this frame
    bool older_resolve = false;  // written by a resolve of an earlier recorded frame, or the texture
                                 // cache calls it a resolve picture
  };

  struct Record {
    char kind = 'P';  // 'P' pass, 'R' resolve
    uint32_t seq = 0;
    uint64_t ticks = 0;
    // Pass.
    uint32_t key[6] = {};  // the pass marker's key: pitch+msaa, depth, four colours
    uint32_t pitch = 0;
    uint32_t msaa = 1;
    bool depth_only = false;
    uint32_t draws = 0;
    uint64_t vertices = 0;
    uint64_t vs_const = kHashStart;
    uint64_t ps_const = kHashStart;
    uint64_t shaders = kHashStart;
    std::vector<uint64_t> vs_list;
    std::vector<uint64_t> ps_list;
    uint32_t vte_and = 0xFFFFFFFFu;
    uint32_t vte_or = 0;
    uint32_t view_w = 0;  // the first draw's viewport, host pixels
    uint32_t view_h = 0;
    uint32_t views = 0;  // how many times the viewport changed inside the pass
    uint32_t reads_dropped = 0;
    std::vector<Read> reads;
    uint32_t parts = 1;  // how many command lists the pass was spread over
    // Resolve.
    bool source_depth = false;
    uint32_t source_base = 0;  // EDRAM tiles
    uint32_t source_format = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t dest_address = 0;
    uint32_t dest_length = 0;
    uint32_t dest_format = 0;
    bool copies = false;
    bool clears_colour = false;
    bool clears_depth = false;
  };

  struct Frame {
    int eye = -2;
    uint32_t serial = 0;
    uint64_t ticks = 0;
    uint32_t dropped = 0;
    std::vector<Record> records;
  };

  struct DrawLine {
    uint32_t frame;
    uint32_t seq;
    uint64_t vs;
    uint64_t ps;
    uint64_t vs_const;
    uint64_t ps_const;
    uint32_t vertices;
    uint32_t vte;
  };

  static constexpr uint64_t kHashStart = 0xCBF29CE484222325ull;
  static uint64_t Hash(uint64_t hash, const void* data, size_t length) {
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < length; ++i) {
      hash = (hash ^ bytes[i]) * 0x100000001B3ull;
    }
    return hash;
  }
  // The float constants a shader reads: `bitmap` is its 256-bit use map, `constants` the 256
  // four-float registers of its bank. A shader that reads none gives kHashStart.
  static uint64_t HashConstants(const uint64_t bitmap[4], const uint32_t* constants) {
    uint64_t hash = kHashStart;
    for (uint32_t word = 0; word < 4; ++word) {
      uint64_t bits = bitmap[word];
      for (uint32_t bit = 0; bits != 0; ++bit, bits >>= 1) {
        if (bits & 1) {
          hash = Hash(hash, constants + 4 * (64 * word + bit), 16);
        }
      }
    }
    return hash;
  }

  // Asks for the next `frames` whole frames, with one line per draw too when `draw_lines`.
  // Recording starts at the next swap, so a frame is never caught half way.
  void Arm(uint32_t frames, bool draw_lines) {
    frames_.clear();
    draw_lines_.clear();
    draw_lines_dropped_ = 0;
    frames_wanted_ = frames > kMaxFrames ? kMaxFrames : frames;
    want_draw_lines_ = draw_lines;
    armed_ = frames_wanted_ != 0;
    recording_ = false;
    done_ = false;
    open_ = false;
    can_merge_ = false;
  }
  bool armed() const { return armed_; }
  bool recording() const { return recording_; }
  bool done() const { return done_; }
  const std::vector<Frame>& frames() const { return frames_; }

  // A draw is about to go into this layout. A new pass opens unless the layout is the open one.
  // The same layout coming back straight after its own close (the end of a command list) carries on
  // as the same pass.
  void BeginPass(const uint32_t key[6], uint32_t pitch, uint32_t msaa, bool depth_only,
                 uint64_t now) {
    if (!recording_) {
      return;
    }
    if (open_) {
      if (!std::memcmp(Open().key, key, sizeof(Open().key))) {
        return;
      }
      ClosePass(now);
    }
    Frame& frame = frames_.back();
    if (can_merge_ && !frame.records.empty() && frame.records.back().kind == 'P' &&
        !std::memcmp(frame.records.back().key, key, sizeof(frame.records.back().key))) {
      ++frame.records.back().parts;
      open_ = true;
      open_since_ = now;
      return;
    }
    if (frame.records.size() >= kMaxRecordsPerFrame) {
      ++frame.dropped;
      return;
    }
    Record record;
    record.kind = 'P';
    record.seq = uint32_t(frame.records.size());
    std::memcpy(record.key, key, sizeof(record.key));
    record.pitch = pitch;
    record.msaa = msaa;
    record.depth_only = depth_only;
    frame.records.push_back(record);
    open_ = true;
    open_since_ = now;
  }

  void ClosePass(uint64_t now) {
    if (!recording_ || !open_) {
      return;
    }
    Open().ticks += now - open_since_;
    open_ = false;
    can_merge_ = true;
  }

  void Draw(uint64_t vs, uint64_t ps, uint64_t vs_const, uint64_t ps_const, uint32_t vertices,
            uint32_t vte, uint32_t view_w, uint32_t view_h) {
    if (!recording_ || !open_) {
      return;
    }
    Record& pass = Open();
    if (pass.draws == 0) {
      pass.view_w = view_w;
      pass.view_h = view_h;
      last_view_w_ = view_w;
      last_view_h_ = view_h;
    } else if (view_w != last_view_w_ || view_h != last_view_h_) {
      ++pass.views;
      last_view_w_ = view_w;
      last_view_h_ = view_h;
    }
    ++pass.draws;
    pass.vertices += vertices;
    pass.vs_const = Hash(pass.vs_const, &vs_const, sizeof(vs_const));
    pass.ps_const = Hash(pass.ps_const, &ps_const, sizeof(ps_const));
    pass.shaders = Hash(Hash(pass.shaders, &vs, sizeof(vs)), &ps, sizeof(ps));
    AddOnce(pass.vs_list, vs);
    AddOnce(pass.ps_list, ps);
    pass.vte_and &= vte;
    pass.vte_or |= vte;
    if (want_draw_lines_) {
      if (draw_lines_.size() < kMaxDrawLines) {
        draw_lines_.push_back(
            {uint32_t(frames_.size() - 1), pass.seq, vs, ps, vs_const, ps_const, vertices, vte});
      } else {
        ++draw_lines_dropped_;
      }
    }
  }

  // A texture the current draw reads. `cache_says_resolve`: the texture cache holds it as a picture
  // that came from a resolve.
  void Texture(uint32_t address, uint32_t width, uint32_t height, uint32_t format,
               bool cache_says_resolve) {
    if (!recording_ || !open_) {
      return;
    }
    Record& pass = Open();
    for (const Read& read : pass.reads) {
      if (read.address == address && read.width == width && read.height == height &&
          read.format == format) {
        return;
      }
    }
    if (pass.reads.size() >= kMaxReadsPerPass) {
      ++pass.reads_dropped;
      return;
    }
    Read read;
    read.address = address;
    read.width = width;
    read.height = height;
    read.format = format;
    read.resolve_seq = WrittenThisFrame(address);
    read.older_resolve = read.resolve_seq < 0 && (cache_says_resolve || WrittenEarlier(address));
    pass.reads.push_back(read);
  }

  // A resolve closes the open pass and is a record of its own.
  void Resolve(bool source_depth, uint32_t source_base, uint32_t source_format, uint32_t width,
               uint32_t height, uint32_t dest_address, uint32_t dest_length, uint32_t dest_format,
               bool copies, bool clears_colour, bool clears_depth, uint64_t now) {
    if (!recording_) {
      return;
    }
    ClosePass(now);
    can_merge_ = false;
    Frame& frame = frames_.back();
    if (frame.records.size() >= kMaxRecordsPerFrame) {
      ++frame.dropped;
      return;
    }
    Record record;
    record.kind = 'R';
    record.seq = uint32_t(frame.records.size());
    record.source_depth = source_depth;
    record.source_base = source_base;
    record.source_format = source_format;
    record.width = width;
    record.height = height;
    record.dest_address = dest_address;
    record.dest_length = dest_length;
    record.dest_format = dest_format;
    record.copies = copies;
    record.clears_colour = clears_colour;
    record.clears_depth = clears_depth;
    frame.records.push_back(record);
  }

  // The swap ends a frame. `eye` and `serial` are what the game said this swap shows.
  // Returns true once, when the last wanted frame has just ended: the caller then writes the file.
  bool Swap(int eye, uint32_t serial, uint64_t now) {
    if (!armed_) {
      return false;
    }
    if (recording_) {
      ClosePass(now);
      Frame& frame = frames_.back();
      frame.eye = eye;
      frame.serial = serial;
      frame.ticks = now - frame_since_;
      if (frames_.size() >= frames_wanted_) {
        recording_ = false;
        armed_ = false;
        done_ = true;
        return true;
      }
    }
    recording_ = true;
    open_ = false;
    can_merge_ = false;
    frame_since_ = now;
    frames_.emplace_back();
    return false;
  }

  // The file. `ticks_per_second` turns ticks into milliseconds; `note` is one free line (the build,
  // the level, the draw scale) the caller wants kept with the numbers.
  std::string ToText(uint64_t ticks_per_second, const char* note) const {
    std::string out;
    char line[512];
    auto add = [&](int length) {
      if (length > 0) {
        out.append(line, size_t(length) < sizeof(line) ? size_t(length) : sizeof(line) - 1);
      }
    };
    double ms = ticks_per_second ? 1000.0 / double(ticks_per_second) : 0.0;
    add(std::snprintf(line, sizeof(line), "# dk pass ledger v1\t%s\n", note ? note : ""));
    out +=
        "# F\tframe\teye\tserial\tms\trecords\tdropped\n"
        "# P\tframe\tseq\tms\tdraws\tvertices\tpitch\tmsaa\tdepth_only\tdepth_key\tc0\tc1\tc2\tc3\t"
        "view_w\tview_h\tviews\tvs_const\tps_const\tshaders\tn_vs\tn_ps\tvte_and\tvte_or\tparts\t"
        "reads\treads_dropped\n"
        "# T\tframe\tseq\taddress\twidth\theight\tformat\tresolve_seq\tolder_resolve\n"
        "# R\tframe\tseq\tsource\tbase\tsource_format\twidth\theight\tdest_address\tdest_length\t"
        "dest_format\tcopies\tclears_colour\tclears_depth\n"
        "# D\tframe\tseq\tvs\tps\tvs_const\tps_const\tvertices\tvte\n";
    for (size_t f = 0; f < frames_.size(); ++f) {
      const Frame& frame = frames_[f];
      add(std::snprintf(line, sizeof(line), "F\t%u\t%d\t%u\t%.3f\t%u\t%u\n", unsigned(f), frame.eye,
                        frame.serial, double(frame.ticks) * ms, unsigned(frame.records.size()),
                        frame.dropped));
      for (const Record& r : frame.records) {
        if (r.kind == 'R') {
          add(std::snprintf(line, sizeof(line),
                            "R\t%u\t%u\t%s\t%u\t%u\t%u\t%u\t0x%08X\t%u\t%u\t%d\t%d\t%d\n",
                            unsigned(f), r.seq, r.source_depth ? "depth" : "colour", r.source_base,
                            r.source_format, r.width, r.height, r.dest_address, r.dest_length,
                            r.dest_format, int(r.copies), int(r.clears_colour),
                            int(r.clears_depth)));
          continue;
        }
        add(std::snprintf(
            line, sizeof(line),
            "P\t%u\t%u\t%.3f\t%u\t%llu\t%u\t%u\t%d\t0x%08X\t0x%08X\t0x%08X\t0x%08X\t0x%08X\t%u\t%u\t"
            "%u\t%016llX\t%016llX\t%016llX\t%u\t%u\t0x%08X\t0x%08X\t%u\t%u\t%u\n",
            unsigned(f), r.seq, double(r.ticks) * ms, r.draws, (unsigned long long)r.vertices,
            r.pitch, r.msaa, int(r.depth_only), r.key[1], r.key[2], r.key[3], r.key[4], r.key[5],
            r.view_w, r.view_h, r.views, (unsigned long long)r.vs_const,
            (unsigned long long)r.ps_const, (unsigned long long)r.shaders,
            unsigned(r.vs_list.size()), unsigned(r.ps_list.size()), r.draws ? r.vte_and : 0u,
            r.vte_or, r.parts, unsigned(r.reads.size()), r.reads_dropped));
        for (const Read& read : r.reads) {
          add(std::snprintf(line, sizeof(line), "T\t%u\t%u\t0x%08X\t%u\t%u\t%u\t%d\t%d\n",
                            unsigned(f), r.seq, read.address, read.width, read.height, read.format,
                            read.resolve_seq, int(read.older_resolve)));
        }
      }
    }
    for (const DrawLine& d : draw_lines_) {
      add(std::snprintf(line, sizeof(line), "D\t%u\t%u\t%016llX\t%016llX\t%016llX\t%016llX\t%u\t0x%08X\n",
                        d.frame, d.seq, (unsigned long long)d.vs, (unsigned long long)d.ps,
                        (unsigned long long)d.vs_const, (unsigned long long)d.ps_const, d.vertices,
                        d.vte));
    }
    if (draw_lines_dropped_) {
      add(std::snprintf(line, sizeof(line), "# draw lines dropped\t%u\n", draw_lines_dropped_));
    }
    return out;
  }

 private:
  Record& Open() { return frames_.back().records.back(); }

  static void AddOnce(std::vector<uint64_t>& list, uint64_t value) {
    for (uint64_t have : list) {
      if (have == value) {
        return;
      }
    }
    if (list.size() < kMaxShadersPerPass) {
      list.push_back(value);
    }
  }

  // The newest resolve of the current frame whose written range holds the address.
  int32_t WrittenThisFrame(uint32_t address) const {
    const Frame& frame = frames_.back();
    for (size_t i = frame.records.size(); i-- > 0;) {
      const Record& r = frame.records[i];
      if (r.kind == 'R' && r.copies && address >= r.dest_address &&
          address - r.dest_address < r.dest_length) {
        return int32_t(r.seq);
      }
    }
    return -1;
  }
  bool WrittenEarlier(uint32_t address) const {
    for (size_t f = 0; f + 1 < frames_.size(); ++f) {
      for (const Record& r : frames_[f].records) {
        if (r.kind == 'R' && r.copies && address >= r.dest_address &&
            address - r.dest_address < r.dest_length) {
          return true;
        }
      }
    }
    return false;
  }

  std::vector<Frame> frames_;
  std::vector<DrawLine> draw_lines_;
  uint32_t draw_lines_dropped_ = 0;
  uint32_t frames_wanted_ = 0;
  bool want_draw_lines_ = false;
  bool armed_ = false;
  bool recording_ = false;
  bool done_ = false;
  bool open_ = false;
  bool can_merge_ = false;
  uint64_t open_since_ = 0;
  uint64_t frame_since_ = 0;
  uint32_t last_view_w_ = 0;
  uint32_t last_view_h_ = 0;
};

}  // namespace rex::graphics

#endif  // REX_GRAPHICS_DK_PASS_LEDGER_H_
