// =============================================================================
//  RideController.h  -  Reusable ride state machine
// -----------------------------------------------------------------------------
//        start()            power reaches 1             stop() / run time over
//   STOPPED ----> STARTING ----------------> RUNNING ----------------> STOPPING
//      ^                                                                  |
//      +----------------------- power reaches 0 --------------------------+
//
//  'power' is a smooth 0..1 envelope that rides multiply with their maximum
//  speed / amplitude:
//     STARTING:  power = p0 + (1 - p0) * easeInOutSine(t / startDuration)
//     STOPPING:  power = p0 * (1 - easeInOutSine(t / stopDuration))
//  where p0 is the power at the moment the state changed (so a stop during
//  start-up is continuous).  easeInOutSine(x) = 0.5 - 0.5 cos(pi x) has zero
//  slope at both ends -> no jerk when the motor engages or disengages.
//  Path-following rides (coaster, train) use their own physics and only use
//  the state field of this class.
// =============================================================================
#pragma once

enum class RideState { Stopped, Starting, Running, Stopping };
const char* rideStateName(RideState s);

class RideController {
public:
    RideController(float startDuration = 5.0f, float stopDuration = 5.0f, float runDuration = 0.0f)
        : m_startDuration(startDuration), m_stopDuration(stopDuration), m_runDuration(runDuration) {}

    void start();
    void stop();
    void update(float dt);

    RideState state() const { return m_state; }
    void setState(RideState s) { m_state = s; m_stateTime = 0.0f; }
    float power() const { return m_power; }          // 0..1 envelope
    float stateTime() const { return m_stateTime; }
    bool isActive() const { return m_state != RideState::Stopped; }

    void setDurations(float start, float stop, float run) {
        m_startDuration = start; m_stopDuration = stop; m_runDuration = run;
    }

private:
    RideState m_state = RideState::Stopped;
    float m_stateTime = 0.0f;
    float m_power = 0.0f;
    float m_powerAtTransition = 0.0f;
    float m_startDuration, m_stopDuration, m_runDuration;
};
