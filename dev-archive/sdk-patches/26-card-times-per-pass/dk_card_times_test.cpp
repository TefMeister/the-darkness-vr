// Number test of the card times (SDK patch 26). No graphics, no game.
// Build and run, from the SDK root (after apply.py: the ledger needs its pass_open()):
//   clang++ -std=c++20 -O2 -Iinclude tests/dk_card_times_test.cpp -o dk_card_times_test.exe
//   dk_card_times_test.exe [ledger file to write]     (the stamps go beside it as <name>.card.tsv)
// The Rig below makes the calls in the order the Direct3D 12 command processor makes them (pass
// marker update and close, resolve, the end of a command list, swap) with a made-up card clock,
// so every time in the sample is known: dev-archive/build-scripts/dk_card_test.py reads the two
// files and must find exactly these times again.
#include <rex/graphics/dk_card_times.h>
#include <rex/graphics/dk_pass_ledger.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using rex::graphics::DkCardTimes;
using rex::graphics::DkPassLedger;

static int g_checks = 0;
static int g_failed = 0;
#define CHECK(what)                                              \
  do {                                                           \
    ++g_checks;                                                  \
    if (!(what)) {                                               \
      ++g_failed;                                                \
      std::printf("FAIL line %d: %s\n", __LINE__, #what);        \
    }                                                            \
  } while (0)

static const uint64_t kFrequency = 10000000;  // the made-up card clock: 100 ns a tick
static const uint32_t kShadow[6] = {1024, 0x80000000u | 0, 0, 0, 0, 0};
static const uint32_t kMain[6] = {1280, 0x80000000u | 600, 0x80000000u | 300, 0, 0, 0};
static const uint32_t kPost[6] = {1280, 0, 0x80000000u | 300, 0, 0, 0};

struct Rig {
  DkPassLedger ledger;
  DkCardTimes card;
  std::vector<uint64_t> ticks;  // the card's answer per slot
  uint64_t card_now = 5000000;  // where the card's clock stands
  uint64_t cpu_now = 0;
  uint64_t submission = 1;
  bool marker_open = false;

  // What the card works through between two stamps, in hundredths of a millisecond.
  void Work(uint32_t hundredths) { card_now += uint64_t(hundredths) * 100; }

  void Stamp(char kind) {
    const auto& frames = ledger.frames();
    uint32_t frame = frames.empty() ? 0 : uint32_t(frames.size() - 1);
    uint32_t seq = 0;
    if (kind == 'F') {
      if (!ledger.recording()) {
        frame = uint32_t(frames.size());
      }
    } else if (!frames.empty() && !frames.back().records.empty()) {
      seq = frames.back().records.back().seq;
    }
    if (card.Add(kind, frame, seq, submission) >= 0) {
      ticks.push_back(card_now);
    }
  }
  void Close() {
    if (!marker_open) {
      return;
    }
    marker_open = false;
    if (ledger.recording()) {
      if (ledger.pass_open()) {
        Stamp('E');
      }
      ledger.ClosePass(cpu_now += 10);
    }
  }
  void Pass(const uint32_t key[6], bool depth_only, int draws) {
    Close();
    if (ledger.recording()) {
      ledger.BeginPass(key, key[0], 1, depth_only, cpu_now += 10);
      if (ledger.pass_open()) {
        Stamp('B');
      }
    }
    marker_open = true;
    for (int i = 0; i < draws; ++i) {
      ledger.Draw(0xA1, depth_only ? 0 : 0xB2, 0x5000 + i, 0x6000, 300, 0x43F, key[0], 720);
    }
  }
  void Resolve() {
    Close();
    if (ledger.recording()) {
      ledger.Resolve(false, 300, 6, 1280, 720, 0x1F400000u, 1280 * 720 * 4, 6, true, false, false,
                     cpu_now += 10);
      Stamp('R');
    }
  }
  void NewCommandList() {
    Close();
    ++submission;
  }
  bool Swap(int eye, uint32_t serial) {
    Close();
    bool finished = false;
    if (ledger.armed()) {
      finished = ledger.Swap(eye, serial, cpu_now += 10);
      Stamp('F');
    }
    return finished;
  }
};

// Frame 0 of the sample, 8.80 ms on the card:
//   0.50 swap and start | shadow 2.00 | 0.10 between | main 3.00 | 0.40 across a hand-over |
//   main again 1.50 (the same pass, second command list) | resolve 0.25 | screen effect 1.00 | 0.05
static void FrameA(Rig& r) {
  r.Work(50);
  r.Pass(kShadow, true, 40);
  r.Work(200);
  r.Close();
  r.Work(10);
  r.Pass(kMain, false, 300);
  r.Work(300);
  r.NewCommandList();
  r.Work(40);
  r.Pass(kMain, false, 150);
  r.Work(150);
  r.Resolve();
  r.Work(25);
  r.Pass(kPost, false, 1);
  r.Work(100);
  r.Close();
  r.Work(5);
}
// Frame 1, 7.20 ms: 0.60 | shadow 2.20 | resolve 0.30 | main 4.00 | 0.10
static void FrameB(Rig& r) {
  r.Work(60);
  r.Pass(kShadow, true, 40);
  r.Work(220);
  r.Resolve();
  r.Work(30);
  r.Pass(kMain, false, 450);
  r.Work(400);
  r.Close();
  r.Work(10);
}

static std::string Kinds(const DkCardTimes& card) {
  std::string out;
  for (const auto& s : card.stamps()) {
    out += s.kind;
  }
  return out;
}

int main(int argc, char** argv) {
  // Off: nothing is taken.
  {
    DkCardTimes card;
    CHECK(card.mode() == DkCardTimes::kModeOff);
    CHECK(card.Add('F', 0, 0, 1) == -1);
    CHECK(card.count() == 0 && card.dropped() == 0);
    card.Begin(9);  // anything above 2 is 2
    CHECK(card.mode() == DkCardTimes::kModePasses);
    card.End();
    CHECK(card.mode() == DkCardTimes::kModeOff);
  }
  // Every pass and resolve.
  Rig r;
  r.ledger.Arm(2, false);
  r.card.Begin(DkCardTimes::kModePasses);
  r.Pass(kMain, false, 5);  // before the first swap: not recorded, no stamp
  CHECK(r.card.count() == 0);
  CHECK(!r.Swap(0, 7));
  CHECK(r.card.count() == 1 && r.card.stamps()[0].kind == 'F' && r.card.stamps()[0].frame == 0);
  FrameA(r);
  CHECK(!r.Swap(0, 7));
  FrameB(r);
  CHECK(r.Swap(1, 7));
  CHECK(Kinds(r.card) == "FBEBEBERBEF" "BERBEF");
  CHECK(r.card.count() == r.ticks.size());
  const auto& s = r.card.stamps();
  // The main pass of frame 0 is one record drawn over two command lists.
  CHECK(s[3].kind == 'B' && s[3].seq == 1 && s[5].kind == 'B' && s[5].seq == 1);
  CHECK(s[3].submission == 1 && s[5].submission == 2);
  CHECK(r.ledger.frames()[0].records[1].parts == 2);
  CHECK(s[7].kind == 'R' && s[7].seq == 2 && s[8].seq == 3);
  CHECK(s[10].kind == 'F' && s[10].frame == 1);
  CHECK(s[16].kind == 'F' && s[16].frame == 2);  // the end of the last frame carries the count
  CHECK(s[11].frame == 1 && s[11].seq == 0);
  // The known times, straight from the slots.
  auto ms = [&](int from, int to) { return double(r.ticks[to] - r.ticks[from]) * 1000.0 / kFrequency; };
  auto near = [](double a, double b) { return a > b - 1e-9 && a < b + 1e-9; };
  CHECK(near(ms(0, 10), 8.80));
  CHECK(near(ms(10, 16), 7.20));
  CHECK(near(ms(1, 2), 2.00));
  CHECK(near(ms(3, 4) + ms(5, 6), 4.50));
  CHECK(near(ms(4, 5), 0.40));
  CHECK(near(ms(7, 8), 0.25));
  // After the recording nothing more is taken by the rig (the ledger is neither armed nor recording).
  r.Pass(kMain, false, 5);
  r.Swap(0, 8);
  CHECK(r.card.count() == 17);
  std::string text = r.card.ToText(r.ticks.data(), kFrequency, "tag sample");
  int lines = 0;
  for (char c : text) {
    lines += c == '\n';
  }
  CHECK(lines == 5 + 17);
  CHECK(text.find("# frequency\t10000000\n") != std::string::npos);
  CHECK(text.find("S\t5\tB\t0\t1\t2\t") != std::string::npos);
  CHECK(text.find("S\t16\tF\t2\t0\t2\t") != std::string::npos);

  // Only the swaps.
  {
    Rig f;
    f.ledger.Arm(2, false);
    f.card.Begin(DkCardTimes::kModeFrames);
    f.Swap(0, 1);
    FrameA(f);
    f.Swap(0, 1);
    FrameB(f);
    CHECK(f.Swap(1, 1));
    CHECK(Kinds(f.card) == "FFF");
    CHECK(near(double(f.ticks[1] - f.ticks[0]) * 1000.0 / kFrequency, 8.80));
    CHECK(near(double(f.ticks[2] - f.ticks[1]) * 1000.0 / kFrequency, 7.20));
  }
  // Full: counted, not taken; the slots stay in step with the answers.
  {
    DkCardTimes card;
    card.Begin(DkCardTimes::kModePasses);
    int last = -1;
    for (uint32_t i = 0; i < DkCardTimes::kCapacity + 3; ++i) {
      last = card.Add('B', 0, i, 1);
    }
    CHECK(last == -1);
    CHECK(card.count() == DkCardTimes::kCapacity && card.dropped() == 3);
    card.Begin(DkCardTimes::kModePasses);
    CHECK(card.count() == 0 && card.dropped() == 0 && card.Add('B', 0, 0, 1) == 0);
  }

  if (argc > 1) {
    std::string ledger_text = r.ledger.ToText(1000000000ull, "tag sample\tdraw scale 1x1");
    std::string path = argv[1];
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (file) {
      std::fwrite(ledger_text.data(), 1, ledger_text.size(), file);
      std::fclose(file);
    }
    std::string card_path = path;
    if (card_path.size() > 4 && card_path.substr(card_path.size() - 4) == ".tsv") {
      card_path.resize(card_path.size() - 4);
    }
    card_path += ".card.tsv";
    file = std::fopen(card_path.c_str(), "wb");
    if (file) {
      std::fwrite(text.data(), 1, text.size(), file);
      std::fclose(file);
    }
  }
  std::printf("%d checks, %d failed\n", g_checks, g_failed);
  return g_failed ? 1 : 0;
}
