#pragma once

#include <stdint.h>

class GrinderOutputGuard;

// B4g.1: all writes to active-LOW GPIO16 belong to this module.
// OFF-only remains the default. The explicit bench and physical build modes
// share one output guard and a separate software heartbeat supervisor.
// The supervisor is not an independent mains disconnect; a shorted SSR
// cannot be turned off by firmware.
void grinderRelayInitOff();

// Immediately force HIGH/OFF and latch an emergency inhibit. Async callbacks
// may call this while the main-loop task is active.
void grinderRelayForceOff();

// OTA/reboot is irreversible until ESP setup() runs again. A concurrent
// main-loop unprepared-reset must never rearm the SSR during an upload.
void grinderRelayForceOffUntilRestart();

// Only call after the controller is idle, vessel removed, output guard reset
// and OTA/reboot inactive. This resets the asynchronous emergency latch;
// merely releasing a held button must not clear it.
void grinderRelayRearmAfterUnprepared();

// Apply the independent guard, never an unchecked motor request. Only
// explicitly enabled bench or physical builds can actually emit LOW.
void grinderRelayApplyGuard(const GrinderOutputGuard& guard);

// B4c.6/B4g.1 supervisor in both active modes: a second FreeRTOS task
// checks that the main loop refreshes an active LOW output. Missing
// heartbeats force HIGH and latch an abort. SOFTWARE safeguard only;
// it cannot disconnect mains or recover from a shorted SSR.
void grinderRelayWatchdogPoll(uint32_t nowMs);
bool grinderRelayWatchdogTripped();
