// =============================================================================
//  GameContext.h  -  Player state (balance, tickets, messages) shared between
//  the park objects and the application.
// =============================================================================
#pragma once
#include <functional>
#include <map>
#include <set>
#include <string>
#include "core/Config.h"
#include "math/MathLib.h"

class Ride;

struct PlayerState {
    int balance = 1000;
    std::map<std::string, int> tickets;
    std::string message;
    float messageTimer = 0.0f;
    float snack = -1.0f;          // box or cup in the hand: < 0 = none, 0 .. 1 = what is left
    bool  soda = false;           // it is a cup of soda, otherwise popcorn
    int teddies = 0, bestThrow = 0;   // won at the can toss, most cans knocked down
    bool teddyInHand = true;      // false = in the bag
    std::set<std::string> stamps; // ride pass: rides taken so far
    bool passRewarded = false;
    unsigned int chimes = 0;      // counts purchases; every one plays a chime

    void notify(const std::string& text, float seconds = 3.0f) { message = text; messageTimer = seconds; }

    int ticketsFor(const std::string& ride) const {
        std::map<std::string, int>::const_iterator it = tickets.find(ride);
        return it == tickets.end() ? 0 : it->second;
    }
    int totalTickets() const {
        int n = 0;
        for (std::map<std::string, int>::const_iterator it = tickets.begin(); it != tickets.end(); ++it) n += it->second;
        return n;
    }
    bool buyTicket(const std::string& ride, int price) {
        if (balance < price) { notify("Not enough credits! Top up at the park entrance.", 3.5f); return false; }
        balance -= price;
        tickets[ride] += 1;
        ++chimes;
        notify("Ticket Purchased!  (" + ride + ")", 3.0f);
        return true;
    }
    bool useTicket(const std::string& ride) {
        std::map<std::string, int>::iterator it = tickets.find(ride);
        if (it == tickets.end() || it->second <= 0) return false;
        it->second -= 1;
        return true;
    }
};

struct GameContext {
    PlayerState player;
    // Puts the camera into a ride seat (implemented by the Application)
    std::function<void(Ride*, int)> boardRide;
    // Sits down on a bench; eye = matrix of the head of a sitting person (looks along -Z)
    std::function<void(const mat4&)> sitDown;
    // Buys popcorn or soda; both are held in the left hand, so only one at a time
    std::function<void(bool)> buySnack;
    // Starts a conversation with the popcorn seller
    std::function<void()> talkToSeller;
    // Starts a round of the can toss (takes the money)
    std::function<void()> playCanToss;
    vec3 playerEye;                     // where the player looks from; people look back at this point
    bool playerIsRiding = false;
    const Ride* playerRide = nullptr;   // ride and seat occupied by the player
    int  playerSeat = 0;
};
