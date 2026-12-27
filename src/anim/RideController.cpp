#include "anim/RideController.h"
#include "math/MathLib.h"

const char* rideStateName(RideState s) {
    switch (s) {
    case RideState::Stopped:  return "STOPPED";
    case RideState::Starting: return "STARTING";
    case RideState::Running:  return "RUNNING";
    case RideState::Stopping: return "STOPPING";
    }
    return "?";
}

void RideController::start() {
    if (m_state == RideState::Starting || m_state == RideState::Running) return;
    m_powerAtTransition = m_power;
    m_state = RideState::Starting;
    m_stateTime = 0.0f;
}

void RideController::stop() {
    if (m_state == RideState::Stopped || m_state == RideState::Stopping) return;
    m_powerAtTransition = m_power;
    m_state = RideState::Stopping;
    m_stateTime = 0.0f;
}

void RideController::update(float dt) {
    m_stateTime += dt;
    switch (m_state) {
    case RideState::Stopped:
        m_power = 0.0f;
        break;
    case RideState::Starting: {
        float t = m_stateTime / maxf(m_startDuration, 0.01f);
        m_power = m_powerAtTransition + (1.0f - m_powerAtTransition) * easeInOutSine(t);
        if (t >= 1.0f) { m_power = 1.0f; m_state = RideState::Running; m_stateTime = 0.0f; }
        break;
    }
    case RideState::Running:
        m_power = 1.0f;
        if (m_runDuration > 0.0f && m_stateTime >= m_runDuration) stop();   // automatic end of ride
        break;
    case RideState::Stopping: {
        float t = m_stateTime / maxf(m_stopDuration, 0.01f);
        m_power = m_powerAtTransition * (1.0f - easeInOutSine(t));
        if (t >= 1.0f) { m_power = 0.0f; m_state = RideState::Stopped; m_stateTime = 0.0f; }
        break;
    }
    }
}
