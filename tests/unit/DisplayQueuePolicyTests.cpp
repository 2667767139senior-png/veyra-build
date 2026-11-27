// When one frame of display queue is enough.
//
// The rule decides whether a fixed-target grid runs against a one-deep DXGI
// queue (up to two refresh periods of latency given back) or the three-deep
// default (which absorbs a late frame instead of blocking Present). Getting it
// wrong in the "above the refresh" direction is the dangerous one: there the
// source really can outrun the panel, and a one-deep queue turns every late
// frame into a blocked CPU - stutter, not saved latency. So both directions are
// pinned here.
#include "veyra/engine/DisplayQueuePolicy.h"

#include <cstdio>
#include <limits>

using veyra::engine::tightDisplayQueueWanted;

namespace {
int failures = 0;

void check(bool ok, const char* label)
{
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    if (!ok) ++failures;
}

bool want(double target, double refresh, bool vsync = false, bool vrr = false,
          bool abandoned = false, bool disabled = false)
{
    return tightDisplayQueueWanted(target, refresh, vsync, vrr, abandoned, disabled);
}
}

int main()
{
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();

    // The case the change exists for: the grid runs at the panel's rate, so a
    // deep queue holds only frames that have nowhere to go.
    check(want(60.0, 60.0), "60 target on a 60 Hz panel: one frame deep");
    check(want(30.0, 60.0), "30 target on a 60 Hz panel: one frame deep");
    check(want(50.0, 144.0), "50 target on a 144 Hz panel: one frame deep");

    // 59.94 panels against a 60 target is the common real configuration and the
    // one with the longest queue, so the window has to admit it.
    check(want(60.0, 59.94), "60 target on a 59.94 Hz panel: still one frame deep");
    check(want(59.94, 60.0), "59.94 target on a 60 Hz panel: one frame deep");

    // Above the refresh the depth must stay: the queue is what keeps a frame
    // that arrives late from blocking the CPU.
    check(!want(120.0, 60.0), "120 target on a 60 Hz panel keeps the deep queue");
    check(!want(90.0, 59.94), "90 target on a 59.94 Hz panel keeps the deep queue");
    check(!want(61.0, 60.0), "just above the refresh is already too far");
    check(want(60.4, 60.0), "inside the half-hertz window");
    check(!want(60.6, 60.0), "outside the half-hertz window");

    // Configurations where the depth is somebody else's decision.
    check(!want(0.0, 60.0), "no fixed target: the deep queue stays");
    check(!want(60.0, 60.0, true), "explicit VSync already installs one frame");
    check(!want(60.0, 144.0, false, true), "variable refresh: the panel starts on arrival");

    // An unknown refresh cannot answer the question; guessing "shallow" would
    // block Present on an unknown panel.
    check(!want(60.0, 0.0), "unmeasured refresh: keep the deep queue");
    check(!want(60.0, -1.0), "negative refresh is not a measurement");
    check(!want(60.0, nan), "NaN refresh: keep the deep queue");
    check(!want(60.0, inf), "infinite refresh: keep the deep queue");

    // Degenerate targets.
    check(!want(-60.0, 60.0), "negative target is not a cadence");
    check(!want(nan, 60.0), "NaN target is not a cadence");

    // Switches and the watchdog.
    check(!want(60.0, 60.0, false, false, true), "the watchdog's revert is final for the playback");
    check(!want(60.0, 60.0, false, false, false, true), "the A/B switch disables the rule");

    // The revert must not be re-entrant: abandoned stays false only when the
    // rule itself never engaged, so a second call with abandoned=false still
    // returns true (the caller keeps the flag, this only pins the arithmetic).
    check(want(60.0, 60.0, false, false, false), "not abandoned yet: still one frame deep");

    std::printf(failures ? "display queue policy: %d FAILURES\n" : "display queue policy: all checks passed\n", failures);
    return failures ? 1 : 0;
}
