// =============================================================================
//  Conversation.h  -  Talking to the visitors of the park
// -----------------------------------------------------------------------------
//  A conversation is a chain of TOPICS. Every topic has a sentence of the player, an
//  answer that depends on the visitor (child, elderly person, popcorn seller, taste) and
//  on the real state of the park (prices, running rides, day or night, directions), and a
//  list of topics that may follow. The player always chooses between two or three topics
//  that were not discussed yet and saying goodbye, so there is no dead end.
//
//  The player may also type any question. ask() looks for key words and phrases (the name
//  of a ride, "how much", "where", ...) and finds the matching topic or a direct answer.
//  Every reply may be given while the visitor is still speaking: it interrupts them.
//
//  The answer appears letter by letter. The letters also move the lips of the figure:
//  wide open for "a" and "o", closed for "m", "b" and "p" (see mouth()).
// =============================================================================
#pragma once
#include <set>
#include <string>
#include <vector>
#include "math/MathLib.h"
#include "people/Crowd.h"

class Ride;

// What a visitor can know about the park
struct ParkKnowledge {
    std::vector<Ride*> rides;
    vec3 popcornShop;
    vec3 entrance, checkIn, fountain, canToss, balloons;
    int  canTossPrice = 0, balloonPrice = 0;
    bool fireworks = false;          // a show is running
    int  popcornPrice = 0, sodaPrice = 0, credits = 0, ticketsOwned = 0;
    bool night = false;
    Season season = Season::Summer;
    vec3 playerPos, playerView;
};

class Conversation {
public:
    void begin(const Visitor& who, const ParkKnowledge& park);
    void end() { m_active = false; }
    void forgetEverybody() { end(); m_met.clear(); }
    void update(float dt, const ParkKnowledge& park);

    // ---- input ----
    void moveSelection(int step);
    void choose(int reply);          // says reply 0, 1, 2 ...
    void confirm();                  // shows the whole answer at once, or says the selected reply
    void ask(const std::string& question);           // free text
    void interrupt();                // the visitor stops in the middle of the sentence and listens

    // ---- state for the display and for the figure ----
    bool active() const { return m_active; }
    bool hasMet(int person) const { return m_met.count(person) > 0; }
    int  person() const { return m_who.id; }
    std::string name() const { return nameOf(m_who); }
    static std::string nameOf(const Visitor& who);
    const std::string& playerLine() const { return m_playerLine; }       // the question typed last
    const std::string& text() const { return m_text; }
    int  visibleLetters() const { return (int)m_letters; }
    bool speaking() const { return m_active && m_letters < (float)m_text.size(); }
    const std::vector<std::string>& replies() const { return m_replies; }
    int  selected() const { return m_selected; }
    Speech speech() const;

private:
    enum Topic { HELLO, PARK, FAVOURITE, WHERE, SCARY, COST, COMPANY, WEATHER, FOOD, JOKE, TIP, ABOUT, BUSY, BYE, TOPIC_COUNT };

    void say(Topic topic);
    void say(const std::string& text, float mood, Topic related);
    void show(const vec3& place) { m_pointing = true; m_target = place; }
    std::string answer(Topic topic);
    std::string question(Topic topic) const;
    std::string direction(const vec3& place) const;
    void offerReplies(Topic last);
    int  taste(int question, int choices) const;     // always the same for the same person

    Visitor m_who;
    ParkKnowledge m_park;
    std::set<int> m_met;
    bool  m_active = false, m_used[TOPIC_COUNT];
    std::string m_text, m_playerLine;
    std::vector<std::string> m_replies;
    std::vector<Topic> m_choices;
    int   m_selected = 0, m_favourite = 0, m_ride = 0;     // m_ride = the ride we are talking about
    int   m_puzzled = 0;                                 // number of questions not understood
    bool  m_moved = false;                               // the player chose a reply while listening
    float m_letters = 0.0f, m_mouth = 0.0f, m_mood = 0.5f, m_leaving = -1.0f, m_since = 0.0f;
    bool  m_pointing = false;
    vec3  m_target;
};
