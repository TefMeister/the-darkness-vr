// Number test for dk_upload_hoist.h (SDK patch 22). No graphics API.
//
// A small model of the shared-memory buffer: guest memory, a "valid" bit per page, and three
// kinds of events in a submission (a copy of a page up to the card, a read by a draw, a write by
// the card). Each random submission is played twice: once in the stock order (every copy where it
// was asked for) and once with the copies the class allows moved to the front. Every read must
// see the same bytes both ways and the buffer must end the same.
//
// Controls: with "always move" in place of the class the test must FAIL (else it proves nothing),
// and the class must actually move a fair share of the copies (else it is merely never wrong).

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>

#include "rex/graphics/dk_upload_hoist.h"

using rex::graphics::DkUploadHoist;

namespace {

constexpr uint32_t kPageLog2 = 6;  // 64-byte pages: collisions are common
constexpr uint32_t kPage = 1u << kPageLog2;
constexpr uint32_t kPages = 8;
constexpr uint32_t kBytes = kPage * kPages;

struct Event {
  enum Kind { kUpload, kRead, kGpuWrite } kind;
  uint32_t start = 0;
  uint32_t length = 0;
  bool hoisted = false;
  std::vector<uint8_t> bytes;  // upload: the page; card write: the data
};

struct Result {
  uint64_t submissions = 0, uploads = 0, hoisted = 0, mismatches = 0;
  uint64_t verdicts[size_t(DkUploadHoist::Verdict::kCount)] = {};
};

enum class Mode { kClass, kAlwaysMove, kAppendOnly };

Result Run(uint32_t seed, uint32_t submissions, Mode mode) {
  std::mt19937 rng(seed);
  auto rnd = [&](uint32_t n) { return uint32_t(rng() % n); };

  std::vector<uint8_t> guest(kBytes), buffer_ref(kBytes, 0), buffer_new(kBytes, 0);
  for (auto& b : guest) b = uint8_t(rng());
  std::vector<bool> valid(kPages, false);
  DkUploadHoist hoist;
  hoist.Initialize(kPages, kPageLog2);
  Result result;
  // The append-only mode's write cursor: the game fills a vertex buffer front to back.
  uint32_t cursor = 0;

  for (uint32_t s = 0; s < submissions; ++s) {
    hoist.BeginSubmission();
    std::vector<Event> events;
    if (mode == Mode::kAppendOnly) cursor = 0;

    auto request = [&](uint32_t start, uint32_t length) {
      uint32_t page_first = start >> kPageLog2, page_last = (start + length - 1) >> kPageLog2;
      for (uint32_t p = page_first; p <= page_last; ++p) {
        if (valid[p]) continue;
        Event e;
        e.kind = Event::kUpload;
        e.start = p * kPage;
        e.length = kPage;
        e.bytes.assign(guest.begin() + p * kPage, guest.begin() + (p + 1) * kPage);
        bool keep = rnd(8) != 0;  // sometimes no copy is kept (the large-range case)
        uint8_t* shadow = keep ? hoist.ShadowAlloc(kPage) : nullptr;
        if (shadow) std::memcpy(shadow, e.bytes.data(), kPage);
        DkUploadHoist::Verdict verdict = hoist.Classify(p, shadow);
        ++result.verdicts[size_t(verdict)];
        e.hoisted = mode == Mode::kAlwaysMove ? true : verdict == DkUploadHoist::Verdict::kHoist;
        hoist.NoteUploaded(p, shadow, !e.hoisted);
        valid[p] = true;
        ++result.uploads;
        result.hoisted += e.hoisted;
        events.push_back(std::move(e));
      }
      hoist.NoteRead(start, length);
    };

    uint32_t ops = 4 + rnd(40);
    for (uint32_t i = 0; i < ops; ++i) {
      uint32_t kind = mode == Mode::kAppendOnly ? rnd(2) : rnd(10);
      if (mode == Mode::kAppendOnly) {
        // The game writes the next few vertices, then draws exactly them.
        uint32_t length = 1 + rnd(40);
        if (cursor + length > kBytes) break;
        for (uint32_t b = 0; b < length; ++b) guest[cursor + b] = uint8_t(rng());
        for (uint32_t p = cursor >> kPageLog2; p <= (cursor + length - 1) >> kPageLog2; ++p)
          valid[p] = false;
        if (kind == 0) {  // sometimes two writes land before the draw is processed
          cursor += length;
          continue;
        }
        request(cursor, length);
        Event e;
        e.kind = Event::kRead;
        e.start = cursor;
        e.length = length;
        events.push_back(std::move(e));
        cursor += length;
        continue;
      }
      uint32_t start = rnd(kBytes);
      uint32_t length = 1 + rnd(kPage * 2);
      if (start + length > kBytes) length = kBytes - start;
      if (kind < 4) {  // the game writes; the pages (and sometimes neighbours) go invalid
        for (uint32_t b = 0; b < length; ++b) guest[start + b] = uint8_t(rng());
        uint32_t page_first = start >> kPageLog2, page_last = (start + length - 1) >> kPageLog2;
        if (rnd(3) == 0 && page_first) --page_first;
        if (rnd(3) == 0 && page_last + 1 < kPages) ++page_last;
        for (uint32_t p = page_first; p <= page_last; ++p) valid[p] = false;
      } else if (kind < 9) {  // a draw reads
        request(start, length);
        Event e;
        e.kind = Event::kRead;
        e.start = start;
        e.length = length;
        events.push_back(std::move(e));
      } else {  // the card writes (after the request the real code makes first)
        request(start, length);
        hoist.NoteGpuWrite(start, length);
        Event e;
        e.kind = Event::kGpuWrite;
        e.start = start;
        e.length = length;
        e.bytes.resize(length);
        for (auto& b : e.bytes) b = uint8_t(rng());
        events.push_back(std::move(e));
      }
    }

    // Stock order.
    std::vector<uint8_t> seen_ref, seen_new;
    for (const Event& e : events) {
      if (e.kind == Event::kRead) {
        seen_ref.insert(seen_ref.end(), buffer_ref.begin() + e.start,
                        buffer_ref.begin() + e.start + e.length);
      } else {
        std::memcpy(buffer_ref.data() + e.start, e.bytes.data(), e.length);
      }
    }
    // Moved copies first, then the rest in order.
    for (const Event& e : events) {
      if (e.kind == Event::kUpload && e.hoisted)
        std::memcpy(buffer_new.data() + e.start, e.bytes.data(), e.length);
    }
    for (const Event& e : events) {
      if (e.kind == Event::kRead) {
        seen_new.insert(seen_new.end(), buffer_new.begin() + e.start,
                        buffer_new.begin() + e.start + e.length);
      } else if (!(e.kind == Event::kUpload && e.hoisted)) {
        std::memcpy(buffer_new.data() + e.start, e.bytes.data(), e.length);
      }
    }
    ++result.submissions;
    if (seen_ref != seen_new || buffer_ref != buffer_new) {
      ++result.mismatches;
      buffer_new = buffer_ref;  // carry on from a common state
    }
  }
  return result;
}

}  // namespace

int main() {
  int failures = 0;
  auto check = [&](bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
    failures += !ok;
  };

  Result random_run{};
  for (uint32_t seed = 1; seed <= 40; ++seed) {
    Result r = Run(seed, 5000, Mode::kClass);
    random_run.submissions += r.submissions;
    random_run.uploads += r.uploads;
    random_run.hoisted += r.hoisted;
    random_run.mismatches += r.mismatches;
    for (size_t v = 0; v < size_t(DkUploadHoist::Verdict::kCount); ++v)
      random_run.verdicts[v] += r.verdicts[v];
  }
  std::printf("random: %llu submissions, %llu copies, %llu moved (%.1f %%); verdicts move %llu, "
              "pinned %llu, read-no-copy %llu, changed %llu\n",
              (unsigned long long)random_run.submissions, (unsigned long long)random_run.uploads,
              (unsigned long long)random_run.hoisted,
              100.0 * double(random_run.hoisted) / double(random_run.uploads),
              (unsigned long long)random_run.verdicts[0], (unsigned long long)random_run.verdicts[1],
              (unsigned long long)random_run.verdicts[2], (unsigned long long)random_run.verdicts[3]);
  check(random_run.mismatches == 0, "random writes, reads and card writes: every read and the buffer the same");
  check(random_run.hoisted * 5 > random_run.uploads, "random: more than a fifth of the copies moved");
  for (size_t v = 0; v < size_t(DkUploadHoist::Verdict::kCount); ++v)
    check(random_run.verdicts[v] > 1000, "random: this verdict was reached often");

  Result append{};
  for (uint32_t seed = 100; seed < 110; ++seed) {
    Result r = Run(seed, 5000, Mode::kAppendOnly);
    append.uploads += r.uploads;
    append.hoisted += r.hoisted;
    append.mismatches += r.mismatches;
  }
  std::printf("append-only: %llu copies, %llu moved (%.1f %%)\n", (unsigned long long)append.uploads,
              (unsigned long long)append.hoisted,
              100.0 * double(append.hoisted) / double(append.uploads));
  check(append.mismatches == 0, "a buffer filled front to back, drawn piece by piece: the same");
  check(append.hoisted * 10 >= append.uploads * 8,
        "front-to-back filling: at least 8 in 10 copies moved (the case the patch is for)");

  Result control{};
  for (uint32_t seed = 1; seed <= 4; ++seed) {
    Result r = Run(seed, 2000, Mode::kAlwaysMove);
    control.mismatches += r.mismatches;
    control.submissions += r.submissions;
  }
  std::printf("control (always move): %llu of %llu submissions differ\n",
              (unsigned long long)control.mismatches, (unsigned long long)control.submissions);
  check(control.mismatches > 100, "control: moving every copy is caught by this test");

  std::printf("%s\n", failures ? "FAILED" : "ALL PASS");
  return failures ? 1 : 0;
}
