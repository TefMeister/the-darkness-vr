"""SDK patch 30 -- the screen-tick thread pauses when its wait returns at once (2027-01-02, DRK-119, for F-758).

    python apply.py <the rexglue-sdk folder>          (safe to run twice: it says "already in")

Edits src/ui/presenter.cpp, Presenter::DXGIUITickThread(). See README.md beside this file.
"""
import os
import sys

FILE = os.path.join("src", "ui", "presenter.cpp")
MARK = "DK patch 30"

INCLUDES_AFTER = "#include <cctype>"
INCLUDES = ["#include <chrono>", "#include <cstdlib>"]

WAIT_OLD = [
    "    bool wait_succeeded;",
    "    {",
    "      Microsoft::WRL::ComPtr<IDXGIOutput> dxgi_output = dxgi_ui_tick_output_;",
    "      dxgi_ui_tick_lock.unlock();",
    "      wait_succeeded = SUCCEEDED(dxgi_ui_tick_output_->WaitForVBlank());",
    "    }",
    "    dxgi_ui_tick_lock.lock();",
]
WAIT_NEW = [
    "    bool wait_succeeded;",
    "    const auto dk_wait_began = std::chrono::steady_clock::now();   // " + MARK,
    "    {",
    "      Microsoft::WRL::ComPtr<IDXGIOutput> dxgi_output = dxgi_ui_tick_output_;",
    "      dxgi_ui_tick_lock.unlock();",
    "      wait_succeeded = SUCCEEDED(dxgi_ui_tick_output_->WaitForVBlank());",
    "    }",
    "    const bool dk_wait_was_instant = std::chrono::steady_clock::now() - dk_wait_began < kDkInstantWait;",
    "    dxgi_ui_tick_lock.lock();",
]

FUNC = "void Presenter::DXGIUITickThread() {"
NOTIFY_OLD = [
    "    dxgi_ui_tick_signal_condition_.notify_all();",
    "  }",
    "}",
]
NOTIFY_NEW = [
    "    dxgi_ui_tick_signal_condition_.notify_all();",
    "    // " + MARK + ": on a screen that is asleep, or an output with no real vertical blanks, the wait above returns at once",
    "    // and this loop would take a whole core. After a few such waits in a row: a short pause, ended early by anything",
    "    // that signals the control condition (a new output, shutdown). The first real wait ends it.",
    "    dk_instant_waits = wait_succeeded && dk_wait_was_instant ? dk_instant_waits + 1 : 0;",
    "    if (dk_tick_pace && dk_instant_waits >= kDkInstantWaitsBeforePause) {",
    "      if (!dk_said) {",
    "        dk_said = true;",
    '        REXLOG_WARN("Presenter: the vertical-blank wait returns at once; the tick thread pauses between waits (DK_TICK_PACE)");',
    "      }",
    "      dxgi_ui_tick_control_condition_.wait_for(dxgi_ui_tick_lock, kDkInstantWaitPause);",
    "    }",
    "  }",
    "}",
]
FUNC_HEAD_NEW = [
    "// " + MARK + " (2027-01-02, DRK-119): the numbers of the pause below, and its switch (DK_TICK_PACE=1; off unless set).",
    "static constexpr std::chrono::microseconds kDkInstantWait{1000};   // a wait shorter than this did not wait for a blank",
    "static constexpr int kDkInstantWaitsBeforePause = 4;",
    "static constexpr std::chrono::milliseconds kDkInstantWaitPause{4};",
    "",
    FUNC,
    "  const char* dk_env = std::getenv(\"DK_TICK_PACE\");",
    "  const bool dk_tick_pace = dk_env && dk_env[0] == '1';",
    "  int dk_instant_waits = 0;",
    "  bool dk_said = false;",
]


def main(argv):
    if len(argv) != 1:
        sys.exit(__doc__)
    path = os.path.join(argv[0], FILE)
    with open(path, encoding="utf-8", newline="") as f:
        text = f.read()
    if MARK in text:
        print("already in: " + path)
        return
    nl = "\r\n" if "\r\n" in text else "\n"
    start = text.index(FUNC)
    head, body = text[:start], text[start:]

    def swap(where, old, new):
        old_s, new_s = nl.join(old), nl.join(new)
        if where.count(old_s) != 1:
            sys.exit("refused: expected exactly one place for: " + old[0].strip())
        return where.replace(old_s, new_s)

    end = body.index(nl + "}" + nl) + len(nl + "}" + nl)           # the function's own closing brace
    func, rest = body[:end], body[end:]
    func = swap(func, WAIT_OLD, WAIT_NEW)
    func = swap(func, NOTIFY_OLD, NOTIFY_NEW)
    func = swap(func, [FUNC], FUNC_HEAD_NEW)
    head = swap(head, [INCLUDES_AFTER], [INCLUDES_AFTER] + INCLUDES)
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(head + func + rest)
    print("patched: " + path)


if __name__ == "__main__":
    main(sys.argv[1:])
