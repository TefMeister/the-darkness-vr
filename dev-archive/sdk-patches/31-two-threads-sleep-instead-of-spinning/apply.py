"""SDK patch 31 -- two threads of the engine layer sleep instead of spinning (2027-01-02, for F-758).

    python apply.py <the rexglue-sdk folder>          (safe to run twice: it says "already in")

Edits src/core/timer_queue.cpp and src/graphics/command_processor.cpp. See README.md beside this file.
Each file's text is checked in full before anything is written, so a refusal leaves both files as they were.
"""
import os
import sys

MARK = "DK patch 31"
TIMER = os.path.join("src", "core", "timer_queue.cpp")
GPU = os.path.join("src", "graphics", "command_processor.cpp")

TIMER_EDITS = [
    ("""#include <algorithm>
#include <forward_list>
""", """#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <forward_list>
#include <mutex>
"""),
    ("""namespace rex::thread {

using WaitItem = TimerQueueWaitItem;
""", """// DK patch 31: the switch and what it does, for the port to show and set while the game runs.
//   [0] 1 = the timer thread sleeps until its next tick, 0 = it spins first, as it always did (the start value)
//   [1] times it looked   [2] the latest a timer was called, microseconds (write 0 to start over)
static std::atomic<int32_t> dk_timer_rest[3];
static_assert(sizeof(dk_timer_rest) == 3 * sizeof(int32_t));
#ifdef _WIN32
extern "C" __declspec(dllexport) int32_t* rex_dk_timer_rest() {
  return reinterpret_cast<int32_t*>(dk_timer_rest);
}
#endif

namespace rex::thread {

using WaitItem = TimerQueueWaitItem;

// DK patch 31: two ways to wait behind one switch. The library's spinning one burns some 0.1 to 0.2 ms in place before its
// first sleep, and the 1 ms clock timer of the kernel sends it there a thousand times a second. The sleeping one is ours:
// the library's own (blocking_wait_strategy.hpp) hands wait_until its arguments in the wrong order and does not compile.
// The wake-up is always sent, so the switch can change while a thread waits.
class DkSwitchedWait {
 public:
  dp::sequence_t wait_until_published(dp::sequence_t sequence, size_t count,
                                      const std::atomic<dp::sequence_t>* const sequences[]) {
    if (!Sleeps()) return spinning_.wait_until_published(sequence, count, sequences);
    dp::sequence_t result;
    std::unique_lock<std::mutex> lock(mutex_);
    published_.wait(lock, [&] {
      result = dp::minimum_sequence_after(sequence, count, sequences);
      return dp::difference(result, sequence) >= 0;
    });
    return result;
  }

  template <typename Clock, typename Duration>
  dp::sequence_t wait_until_published(dp::sequence_t sequence, size_t count,
                                      const std::atomic<dp::sequence_t>* const sequences[],
                                      const std::chrono::time_point<Clock, Duration>& until) {
    if (!Sleeps()) return spinning_.wait_until_published(sequence, count, sequences, until);
    dp::sequence_t result;
    std::unique_lock<std::mutex> lock(mutex_);
    published_.wait_until(lock, until, [&] {
      result = dp::minimum_sequence_after(sequence, count, sequences);
      return dp::difference(result, sequence) >= 0;
    });
    return result;
  }

  void signal_all_when_blocking() {
    std::lock_guard<std::mutex> lock(mutex_);   // never between a waiter's look and its sleep
    published_.notify_all();
  }

 private:
  static bool Sleeps() { return dk_timer_rest[0].load(std::memory_order_relaxed) != 0; }

  dp::spin_wait_strategy spinning_;
  std::mutex mutex_;
  std::condition_variable published_;
};
"""),
    ("""  dp::spin_wait_strategy wait_strategy_;
  dp::multi_threaded_claim_strategy<dp::spin_wait_strategy> claim_strategy_;
  dp::sequence_barrier<dp::spin_wait_strategy> consumed_;
""", """  DkSwitchedWait wait_strategy_;
  dp::multi_threaded_claim_strategy<DkSwitchedWait> claim_strategy_;
  dp::sequence_barrier<DkSwitchedWait> consumed_;
"""),
    ("""      {
        // Check wait queue, invoke callbacks and reschedule
""", """      dk_timer_rest[1].fetch_add(1, std::memory_order_relaxed);
      if (!wait_queue_.empty()) {
        const auto late = std::chrono::duration_cast<std::chrono::microseconds>(
                              clock::now() - wait_queue_.front()->due_)
                              .count();
        if (late > dk_timer_rest[2].load(std::memory_order_relaxed)) {
          dk_timer_rest[2].store(static_cast<int32_t>(std::min<int64_t>(late, INT32_MAX)),
                                 std::memory_order_relaxed);
        }
      }

      {
        // Check wait queue, invoke callbacks and reschedule
"""),
]

GPU_EDITS = [
    ("""namespace rex::graphics {
""", """// DK patch 31: how long the drawing thread asks again and again before it rests, for the port to show and set live.
//   [0] looks before it rests (500 = as it always was, the start value)
//   [1] times it ran out of work   [2] looks while it waited   [3] rests (each ends the moment work arrives)
static std::atomic<int32_t> dk_gpu_idle[4] = {500, 0, 0, 0};
static_assert(sizeof(dk_gpu_idle) == 4 * sizeof(int32_t));
#ifdef _WIN32
extern "C" __declspec(dllexport) int32_t* rex_dk_gpu_idle() {
  return reinterpret_cast<int32_t*>(dk_gpu_idle);
}
#endif

namespace rex::graphics {
"""),
    ("""      uint32_t loop_count = 0;
      do {
        // If we spin around too much, revert to a "low-power" state.
        if (loop_count > 500) {
""", """      uint32_t loop_count = 0;
      const uint32_t dk_looks_before_rest =
          static_cast<uint32_t>(std::max(0, dk_gpu_idle[0].load(std::memory_order_relaxed)));
      dk_gpu_idle[1].fetch_add(1, std::memory_order_relaxed);
      do {
        dk_gpu_idle[2].fetch_add(1, std::memory_order_relaxed);
        // If we spin around too much, revert to a "low-power" state.
        if (loop_count > dk_looks_before_rest) {
          dk_gpu_idle[3].fetch_add(1, std::memory_order_relaxed);
"""),
]


def patched(path, edits):
    with open(path, encoding="utf-8", newline="") as f:
        text = f.read()
    if MARK in text:
        return None
    nl = "\r\n" if "\r\n" in text else "\n"
    for old, new in edits:
        old, new = old.replace("\n", nl), new.replace("\n", nl)
        if text.count(old) != 1:
            sys.exit("refused, nothing written: %d places in %s for:\n%s" % (text.count(old), path, old))
        text = text.replace(old, new)
    return text


def main(argv):
    if len(argv) != 1:
        sys.exit(__doc__)
    todo = [(os.path.join(argv[0], f), e) for f, e in ((TIMER, TIMER_EDITS), (GPU, GPU_EDITS))]
    for path, text in [(p, patched(p, e)) for p, e in todo]:
        if text is None:
            print("already in: " + path)
            continue
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write(text)
        print("patched: " + path)


if __name__ == "__main__":
    main(sys.argv[1:])
