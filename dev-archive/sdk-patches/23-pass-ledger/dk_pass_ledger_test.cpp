// Number test of the pass ledger (SDK patch 23). No graphics, no game.
// Build and run, from the SDK root:
//   clang++ -std=c++20 -O2 -Iinclude tests/dk_pass_ledger_test.cpp -o dk_pass_ledger_test.exe
//   dk_pass_ledger_test.exe [file to write the sample ledger to]
// The sample it writes is a made-up pair of frames (a shadow map, the main picture, a screen effect);
// dev-archive/build-scripts/dk_passes_test.py reads it to test the reading tool.
#include <rex/graphics/dk_pass_ledger.h>

#include <cstdio>
#include <cstdlib>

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

static const uint32_t kShadow[6] = {1024, 0x80000000u | 0, 0, 0, 0, 0};
static const uint32_t kMain[6] = {1280, 0x80000000u | 600, 0x80000000u | 300, 0, 0, 0};
static const uint32_t kPost[6] = {1280, 0, 0x80000000u | 300, 0, 0, 0};
static const uint32_t kShadowTexture = 0x1F000000u;
static const uint32_t kColourTexture = 0x1F400000u;
static const uint32_t kVteProjected = 0x0000043Fu;
static const uint32_t kVtePixels = 0x00000300u;

// One eye's frame. `eye_bias` stands for the camera: it changes the main pass's vertex constants and
// the screen effect's pixel constants, never the shadow map's.
static void Frame(DkPassLedger& l, uint64_t& t, uint64_t eye_bias, int eye, uint32_t serial,
                  bool* finished) {
  l.BeginPass(kShadow, 1024, 1, true, t);
  for (int i = 0; i < 40; ++i) {
    l.Draw(0xA1, 0, 0x5000 + i, DkPassLedger::kHashStart, 300, kVteProjected, 1024, 1024);
  }
  t += 4000;
  l.Resolve(true, 0, 2, 1024, 1024, kShadowTexture, 0x400000, 22, true, false, false, t);
  t += 500;
  l.BeginPass(kMain, 1280, 1, false, t);
  for (int i = 0; i < 100; ++i) {
    l.Texture(0x10000000u + 0x1000u * uint32_t(i % 5), 256, 256, 18, false);
    l.Texture(kShadowTexture, 1024, 1024, 22, true);
    l.Draw(0xB0 + (i % 3), 0xC0 + (i % 4), 0x7000 + i + eye_bias, 0x9000 + (i % 7), 900,
           kVteProjected, 1280, 720);
  }
  t += 6000;
  l.ClosePass(t);  // the end of a command list
  t += 100;
  l.BeginPass(kMain, 1280, 1, false, t);  // the same layout carries on
  for (int i = 0; i < 20; ++i) {
    l.Draw(0xB0, 0xC0, 0x7100 + i + eye_bias, 0x9000, 600, kVteProjected, 1280, 720);
  }
  t += 1500;
  l.Resolve(false, 300, 6, 1280, 720, kColourTexture, 0x384000, 6, true, false, false, t);
  t += 400;
  l.BeginPass(kPost, 1280, 1, false, t);
  l.Texture(kColourTexture, 1280, 720, 6, true);
  l.Draw(0xD0, 0xE0, 0x1234, 0x4000 + eye_bias, 3, kVtePixels, 1280, 720);
  t += 300;
  *finished = l.Swap(eye, serial, t);
}

int main(int argc, char** argv) {
  DkPassLedger l;
  uint64_t t = 1000;
  bool finished = false;

  // Not armed: nothing is kept.
  l.BeginPass(kMain, 1280, 1, false, t);
  l.Draw(1, 2, 3, 4, 5, 6, 7, 8);
  CHECK(!l.Swap(0, 0, t));
  CHECK(l.frames().empty());

  l.Arm(2, true);
  CHECK(l.armed() && !l.recording());
  // The frame that is under way when the request comes is not recorded.
  l.BeginPass(kMain, 1280, 1, false, t);
  l.Draw(1, 2, 3, 4, 5, 6, 7, 8);
  CHECK(!l.Swap(1, 6, t));
  CHECK(l.recording() && l.frames().size() == 1 && l.frames()[0].records.empty());

  Frame(l, t, 0, 0, 7, &finished);
  CHECK(!finished);
  Frame(l, t, 0x100000, 1, 7, &finished);
  CHECK(finished && l.done() && !l.recording() && !l.armed());
  CHECK(l.frames().size() == 2);

  const DkPassLedger::Frame& left = l.frames()[0];
  const DkPassLedger::Frame& right = l.frames()[1];
  CHECK(left.eye == 0 && right.eye == 1 && left.serial == 7 && right.serial == 7);
  CHECK(left.records.size() == 5 && right.records.size() == 5);
  CHECK(left.ticks == 12800 && right.ticks == 12800);

  const DkPassLedger::Record& shadow = left.records[0];
  CHECK(shadow.kind == 'P' && shadow.depth_only && shadow.draws == 40 && shadow.vertices == 12000);
  CHECK(shadow.ticks == 4000);
  CHECK(shadow.vs_list.size() == 1 && shadow.ps_list.size() == 1);
  CHECK(shadow.vs_const == right.records[0].vs_const);  // the eye does not reach the shadow map

  CHECK(left.records[1].kind == 'R' && left.records[1].source_depth);

  const DkPassLedger::Record& main_pass = left.records[2];
  CHECK(main_pass.kind == 'P' && main_pass.draws == 120 && main_pass.parts == 2);
  CHECK(main_pass.ticks == 7500);  // both parts, not the gap between them
  CHECK(main_pass.vs_list.size() == 3 && main_pass.ps_list.size() == 4);
  CHECK(main_pass.vs_const != right.records[2].vs_const);  // the eye reaches the main picture
  CHECK(main_pass.ps_const == right.records[2].ps_const);
  CHECK(main_pass.reads.size() == 6);
  int from_resolve = 0;
  for (const DkPassLedger::Read& read : main_pass.reads) {
    if (read.resolve_seq == 1) {
      ++from_resolve;
      CHECK(read.address == kShadowTexture);
    } else {
      CHECK(read.resolve_seq == -1 && !read.older_resolve);
    }
  }
  CHECK(from_resolve == 1);
  CHECK(main_pass.vte_and == kVteProjected && main_pass.vte_or == kVteProjected);

  const DkPassLedger::Record& post = left.records[4];
  CHECK(post.kind == 'P' && post.draws == 1 && post.reads.size() == 1);
  CHECK(post.reads[0].resolve_seq == 3);  // it reads the frame so far
  CHECK(post.vs_const == right.records[4].vs_const && post.ps_const != right.records[4].ps_const);
  CHECK(post.vte_or == kVtePixels);

  // A layout that comes back after a resolve is a new pass, not the old one carried on.
  DkPassLedger m;
  m.Arm(1, false);
  m.Swap(0, 0, 0);
  m.BeginPass(kMain, 1280, 1, false, 0);
  m.Draw(1, 2, 3, 4, 5, kVteProjected, 1280, 720);
  m.Resolve(false, 300, 6, 1280, 720, kColourTexture, 0x1000, 6, false, true, false, 10);
  m.BeginPass(kMain, 1280, 1, false, 10);
  m.Draw(1, 2, 3, 4, 5, kVteProjected, 640, 360);
  m.Draw(1, 2, 3, 4, 5, kVteProjected, 1280, 720);
  // A resolve that only clears writes no texture: a read of that address is not "the screen".
  m.Texture(kColourTexture, 1280, 720, 6, false);
  CHECK(m.Swap(0, 1, 30));
  CHECK(m.frames()[0].records.size() == 3);
  CHECK(m.frames()[0].records[2].parts == 1 && m.frames()[0].records[2].views == 1);
  CHECK(m.frames()[0].records[2].reads.size() == 1 &&
        m.frames()[0].records[2].reads[0].resolve_seq == -1);

  // The constants hash: only the registers the shader reads count.
  uint32_t bank[256 * 4] = {};
  uint64_t reads_two[4] = {0x5, 0, 0, 0};  // registers 0 and 2
  uint64_t before = DkPassLedger::HashConstants(reads_two, bank);
  bank[4 * 1] = 0x3F800000;  // register 1: not read
  CHECK(DkPassLedger::HashConstants(reads_two, bank) == before);
  bank[4 * 2 + 3] = 0x3F800000;  // register 2: read
  CHECK(DkPassLedger::HashConstants(reads_two, bank) != before);
  uint64_t reads_none[4] = {};
  CHECK(DkPassLedger::HashConstants(reads_none, bank) == DkPassLedger::kHashStart);

  // The limit on records: counted, not stored.
  DkPassLedger big;
  big.Arm(1, false);
  big.Swap(0, 0, 0);
  for (uint32_t i = 0; i < DkPassLedger::kMaxRecordsPerFrame + 10; ++i) {
    big.Resolve(false, i, 6, 8, 8, 0x1000 * i, 16, 6, true, false, false, i);
  }
  big.Swap(0, 1, 99999);
  CHECK(big.frames()[0].records.size() == DkPassLedger::kMaxRecordsPerFrame);
  CHECK(big.frames()[0].dropped == 10);

  std::string text = l.ToText(1000000, "sample: made-up frames from dk_pass_ledger_test");
  CHECK(text.find("# dk pass ledger v1") == 0);
  CHECK(text.find("\nF\t1\t1\t7\t12.800\t5\t0\n") != std::string::npos);
  if (argc > 1) {
    std::FILE* file = std::fopen(argv[1], "wb");
    if (file) {
      std::fwrite(text.data(), 1, text.size(), file);
      std::fclose(file);
    } else {
      std::printf("could not write %s\n", argv[1]);
      ++g_failed;
    }
  }
  std::printf("%d checks, %d failed\n", g_checks, g_failed);
  return g_failed ? 1 : 0;
}
