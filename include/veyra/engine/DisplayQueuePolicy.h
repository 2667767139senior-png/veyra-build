#pragma once
#include <cmath>
// When one frame of display queue is enough.
//
// DXGI's maximum frame latency says how far the CPU may run ahead of the panel.
// Three frames is the right default for an unthrottled source: a frame that
// arrives late goes into the queue instead of blocking Present. Under the AFG
// fixed grid the source is not unthrottled - the grid sleeps to its own slot -
// so at or below the refresh a deep queue can only fill with frames that have
// nowhere to go, and each queued frame is a refresh period of latency on top of
// a budget that is already one source interval. At 60 Hz that is up to 33 ms.
//
// Above the refresh the depth must stay: there the source really can outrun the
// panel, and without the queue every late frame would block the CPU instead of
// being absorbed, which is stutter rather than latency.
//
// Kept free of the sink so the rule can be tested without a device. The caller
// pairs it with SetMaximumFrameLatency(1) *and* the frame-latency waitable: a
// depth of 1 alone changes nothing, because DXGI only limits how far Present can
// run ahead while something waits on that object. Measured: eight paired runs at
// 59.94 Hz gave presentsAhead=2 and the same callbackToPresentReturn with the
// depth at 3 and at 1, with no waiter in either.
// Not constexpr: std::isfinite is only constexpr from C++23 and this target is C++20.
namespace veyra::engine {

// fixedTargetFps: 0 when the fixed grid is not driving presentation.
// refreshHz: 0 or non-finite when the asynchronous display query has not landed.
// vrrSync: the panel starts a refresh on arrival, so there is no queue to shorten.
// abandoned: the cadence watchdog already gave the depth back this playback.
// disabledByEnv: the A/B switch.
inline bool tightDisplayQueueWanted(double fixedTargetFps,double refreshHz,bool vsync,
                                    bool vrrSync,bool abandoned,bool disabledByEnv){
    if(disabledByEnv)return false;
    if(!std::isfinite(fixedTargetFps)||fixedTargetFps<=0.0)return false;
    // VSync already installs one frame of depth and waits for it; nothing to add.
    if(vsync)return false;
    if(vrrSync)return false;
    if(!std::isfinite(refreshHz)||refreshHz<1.0)return false;
    // The half-hertz window keeps a 60 target on a 59.94 panel (the common case,
    // and the one where the queue is longest) inside the rule. That configuration
    // does drift against the panel by 0.1%, and a one-deep queue turns each
    // accumulated 0.1% into a blocked Present rather than a queued frame - about
    // one late frame every ~17 s at 60 Hz. That is the price of taking two
    // refresh periods off every other frame, and the watchdog reverts if it grows.
    if(fixedTargetFps>refreshHz+0.5)return false;
    return !abandoned;
}

}
