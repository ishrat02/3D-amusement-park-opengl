// =============================================================================
//  Ride.h  -  Base class of every amusement ride
// -----------------------------------------------------------------------------
//  A ride owns:
//    * static geometry (supports, platforms) added once to the StaticBatch
//    * dynamic meshes drawn every frame with HIERARCHICAL model matrices
//    * a RideController (STOPPED / STARTING / RUNNING / STOPPING)
//    * seat transforms, so the camera can ride along (seatMatrix)
// =============================================================================
#pragma once
#include <string>
#include <vector>
#include "anim/RideController.h"
#include "gfx/Lighting.h"
#include "math/MathLib.h"

class Renderer;

// How the visitors sit in a ride (see Crowd)
enum class RiderPose { Relaxed, Astride, Steering, Harness };

class Ride {
public:
    Ride(const std::string& name, int ticketPrice) : price(ticketPrice), m_name(name) {}
    virtual ~Ride() {}

    virtual void update(float dt) = 0;
    virtual void draw(Renderer& r) const = 0;

    // Passenger eye transform in world space: local -Z = looking direction.
    virtual int  seatCount() const = 0;
    virtual mat4 seatMatrix(int seat) const = 0;
    virtual int  defaultSeat() const { return 0; }
    // Places next to a seat that only visitors use, relative to seatMatrix(seat).
    virtual std::vector<mat4> companionSeats(int seat) const { (void)seat; return std::vector<mat4>(); }

    virtual RiderPose riderPose(int seat) const { (void)seat; return RiderPose::Relaxed; }
    virtual void seatTaken(int seat) { (void)seat; }                  // a visitor will always sit here

    // ---- rides that the player controls (bumper cars, tea cups) ----
    virtual void playerEnters(int seat) { (void)seat; }
    virtual void playerLeaves() {}
    virtual void steer(float forward, float side) { (void)forward; (void)side; }   // -1 .. 1, side: + = right
    virtual const char* controlHint() const { return ""; }            // keys, shown on the screen

    virtual void requestStart() { controller.start(); }
    virtual void requestStop() { controller.stop(); }
    void toggle() { if (controller.isActive()) requestStop(); else requestStart(); }

    virtual float speedValue() const = 0;          // for HUD / debug
    virtual const char* speedUnit() const = 0;
    virtual void collectLights(std::vector<PointLight>& out, float night) const { (void)out; (void)night; }

    RideState state() const { return controller.state(); }
    const std::string& name() const { return m_name; }

    int  price;
    vec3 center;          // used to find the "current ride" near the player
    vec3 boardingPoint;   // where the player stands to board
    vec3 exitPoint;       // where the player is placed after the ride
    RideController controller;

protected:
    std::string m_name;
};
