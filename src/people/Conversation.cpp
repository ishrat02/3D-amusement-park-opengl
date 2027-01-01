#include "people/Conversation.h"
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include "rides/Ride.h"

namespace {
const float LETTERS_PER_SECOND = 27.0f;

std::string format(const char* fmt, ...) {
    char buf[512];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    return std::string(buf);
}

// "PIRATE SHIP" -> "Pirate Ship"
std::string titleCase(std::string s) {
    for (size_t i = 1; i < s.size(); ++i) if (s[i - 1] != ' ') s[i] = (char)std::tolower((unsigned char)s[i]);
    return s;
}

// How far the mouth is open while a letter is spoken
float opening(char letter) {
    switch (std::tolower((unsigned char)letter)) {
        case 'a': return 1.0f;
        case 'o': return 0.85f;
        case 'e': return 0.65f;
        case 'i': case 'u': case 'y': return 0.45f;
        case 'm': case 'b': case 'p': case '.': case '!': case '?': case ',': return 0.0f;
        case ' ': return 0.12f;
        default:  return 0.28f;
    }
}
}

int Conversation::taste(int question, int choices) const {
    unsigned int h = (unsigned int)(m_who.id * 7919 + question * 104729 + 12345);
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return (int)(h % (unsigned int)choices);
}

std::string Conversation::nameOf(const Visitor& who) {
    static const char* const women[] = {"Maya", "Sofia", "Amina", "Clara", "Priya", "Elena", "Grace", "Nadia", "Julia", "Leila", "Hannah", "Rosa", "Anita", "Emma"};
    static const char* const men[] = {"Daniel", "Omar", "Lucas", "Ravi", "Tom", "Samuel", "Karim", "Felix", "Arjun", "Marco", "Ben", "Imran", "David", "Leo"};
    const unsigned int k = (unsigned int)who.id * 5u + 3u;
    if (who.seller) return who.female ? "Rosa (popcorn seller)" : "Marco (popcorn seller)";
    return who.female ? women[k % 14] : men[k % 14];
}

void Conversation::begin(const Visitor& who, const ParkKnowledge& park) {
    m_who = who;
    m_park = park;
    m_active = true;
    m_playerLine.clear();
    m_puzzled = 0;
    m_mouth = 0.0f;
    for (int i = 0; i < TOPIC_COUNT; ++i) m_used[i] = false;
    m_favourite = m_park.rides.empty() ? 0 : taste(1, (int)m_park.rides.size());
    if (who.child && (m_favourite == 0 || m_favourite == 6)) m_favourite = (int)m_park.rides.size() - 1;      // too small for the coaster and the tower
    m_ride = m_favourite;
    say(HELLO);
    m_met.insert(who.id);
}

void Conversation::update(float dt, const ParkKnowledge& park) {
    if (!m_active) return;
    m_park = park;
    m_since += dt;
    float goal = 0.0f;
    if (speaking()) {
        char now = m_text[(size_t)m_letters];
        // a short rest after a sentence and a very short one after a comma
        float pace = now == '.' || now == '!' || now == '?' ? 0.12f : (now == ',' ? 0.25f : 1.0f);
        m_letters = minf(m_letters + LETTERS_PER_SECOND * pace * dt, (float)m_text.size());
        goal = opening(now);
    } else if (m_leaving >= 0.0f) {
        m_leaving -= dt;
        if (m_leaving < 0.0f) end();
    }
    m_mouth = expApproach(m_mouth, goal, 20.0f, dt);
}

void Conversation::moveSelection(int step) {
    if (m_choices.empty()) return;
    m_moved = true;
    int n = (int)m_choices.size();
    m_selected = (m_selected + step + n) % n;
}

void Conversation::confirm() {
    if (speaking() && !m_moved) m_letters = (float)m_text.size();
    else choose(m_selected);
}

void Conversation::interrupt() {
    if (!speaking()) return;
    m_text = m_text.substr(0, (size_t)m_letters);
    while (!m_text.empty() && m_text[m_text.size() - 1] == ' ') m_text.erase(m_text.size() - 1);
    m_text += "...";
    m_letters = (float)m_text.size();
    m_pointing = false;
    if (m_leaving >= 0.0f) m_leaving = 8.0f;                          // stays although we already said goodbye
}

void Conversation::choose(int reply) {
    if (reply < 0 || reply >= (int)m_choices.size()) return;
    m_playerLine.clear();
    say(m_choices[reply]);
}

Speech Conversation::speech() const {
    Speech s;
    if (!m_active) return s;
    s.person = m_who.id;
    s.mouth = m_mouth;
    s.mood = m_mood;
    s.speaking = speaking();
    s.pointing = m_pointing && m_since < 6.0f;
    s.target = m_target;
    s.since = m_since;
    return s;
}

void Conversation::say(Topic topic) {
    m_used[topic] = true;
    m_pointing = false;
    m_moved = false;
    m_mood = 0.45f;
    m_since = 0.0f;
    m_letters = 0.0f;
    if (topic == FAVOURITE) m_ride = m_favourite;
    m_text = answer(topic);
    m_leaving = topic == BYE ? 1.2f : -1.0f;
    offerReplies(topic);
}

// An answer that does not belong to a topic; 'related' decides which replies are offered next.
void Conversation::say(const std::string& text, float mood, Topic related) {
    m_moved = false;
    m_mood = mood;
    m_since = 0.0f;
    m_letters = 0.0f;
    m_text = text;
    m_leaving = -1.0f;
    offerReplies(related);
}

void Conversation::offerReplies(Topic last) {
    static const Topic next[TOPIC_COUNT][4] = {
        /* HELLO     */ {PARK, FAVOURITE, WEATHER, FOOD},
        /* PARK      */ {FAVOURITE, COMPANY, TIP, BUSY},
        /* FAVOURITE */ {WHERE, SCARY, COST, COMPANY},
        /* WHERE     */ {COST, SCARY, FOOD, TIP},
        /* SCARY     */ {WHERE, COST, JOKE, COMPANY},
        /* COST      */ {WHERE, FOOD, TIP, PARK},
        /* COMPANY   */ {ABOUT, FAVOURITE, JOKE, FOOD},
        /* WEATHER   */ {PARK, COMPANY, FAVOURITE, TIP},
        /* FOOD      */ {TIP, FAVOURITE, ABOUT, JOKE},
        /* JOKE      */ {ABOUT, FAVOURITE, FOOD, TIP},
        /* TIP       */ {BUSY, JOKE, COMPANY, FAVOURITE},
        /* ABOUT     */ {JOKE, FAVOURITE, FOOD, PARK},
        /* BUSY      */ {TIP, FAVOURITE, FOOD, JOKE},
        /* BYE       */ {BYE, BYE, BYE, BYE}};
    m_choices.clear();
    m_replies.clear();
    m_selected = 0;
    if (last == BYE) return;
    const bool knowsRide = m_used[FAVOURITE] || last == WHERE || last == SCARY || last == COST;
    auto offer = [&](Topic t) {
        if (m_choices.size() >= 3 || m_used[t] || t == BYE) return;
        if ((t == WHERE || t == SCARY || t == COST) && !knowsRide) return;       // makes no sense yet
        if (t == COMPANY && m_who.seller) return;
        if (m_park.rides.empty() && t == FAVOURITE) return;
        for (size_t i = 0; i < m_choices.size(); ++i) if (m_choices[i] == t) return;
        m_choices.push_back(t);
    };
    for (int i = 0; i < 4; ++i) offer(next[last][i]);
    for (int t = PARK; t < BYE; ++t) offer((Topic)t);
    m_choices.push_back(BYE);
    for (size_t i = 0; i < m_choices.size(); ++i) m_replies.push_back(question(m_choices[i]));
}

std::string Conversation::question(Topic topic) const {
    switch (topic) {
        case PARK:      return "How do you like the park?";
        case FAVOURITE: return "Which ride do you like best?";
        case WHERE:     return "Where do I find it?";
        case SCARY:     return m_ride == 0 || m_ride == 2 || m_ride == 6 ? "Isn't that scary?" : "Is it exciting?";
        case COST:      return "How much is a ticket?";
        case COMPANY:   return "Who are you here with?";
        case WEATHER:   return m_park.night ? "Beautiful night, isn't it?" : (m_park.season == Season::Winter ? "What a lot of snow!" : (m_park.season == Season::Autumn ? "Look at all the colours!" : "Lovely weather today!"));
        case FOOD:      return m_who.seller ? "What do you sell here?" : "Can I buy something to eat?";
        case JOKE:      return "Do you know a joke?";
        case TIP:       return "Do you have a tip for me?";
        case ABOUT:     return m_who.child ? "What do you like to do?" : "What do you do for a living?";
        case BUSY:      return "Which rides are running now?";
        default:        return "I have to go. Bye!";
    }
}

// Where a place is, seen from the player
std::string Conversation::direction(const vec3& place) const {
    vec3 d = place - m_park.playerPos;
    d.y = 0.0f;
    float dist = length(d);
    if (dist < 14.0f) return "right here, just a few steps away";
    vec3 view = normalize(vec3(m_park.playerView.x, 0.0f, m_park.playerView.z)), to = d / dist;
    float ahead = dot(view, to), right = view.x * to.z - view.z * to.x;
    const char* side = ahead > 0.80f ? "straight ahead of you" : (ahead < -0.80f ? "behind you" : (right > 0.0f ? (ahead < -0.3f ? "behind you on the right" : "on your right") : (ahead < -0.3f ? "behind you on the left" : "on your left")));
    return format("%s, about %d metres from here", side, 5 * (int)(dist / 5.0f + 0.5f));
}

std::string Conversation::answer(Topic topic) {
    const bool child = m_who.child, elder = m_who.elder, seller = m_who.seller, night = m_park.night;
    const Ride* ride = m_park.rides.empty() ? nullptr : m_park.rides[m_ride];
    const std::string rideName = ride ? titleCase(ride->name()) : "carousel";
    const std::string name = nameOf(m_who);
    const int variant = taste(20 + topic, 3);

    switch (topic) {
        case HELLO:
            m_mood = 0.8f;
            if (hasMet(m_who.id)) {
                if (child) return "You again! Did you go on a ride? Tell me!";
                if (seller) return "Back so soon? That popcorn is hard to resist, I know!";
                return m_park.ticketsOwned > 0 ? "Hello again! I see you bought a ticket. Good choice!" : "Oh, hello again! Are you having a good time?";
            }
            if (seller) return "Welcome to the popcorn shop! Fresh, warm and crunchy. How can I help you?";
            if (child) return format(variant == 0 ? "Hi! I'm %s and I'm %d years old!" : (variant == 1 ? "Hello! My name is %s. I'm already %d!" : "Hi! Do you work here? I'm %s. I'm %d."), name.c_str(), 6 + taste(3, 4));
            if (elder) return format(night ? "Good evening! How nice that somebody stops for a chat. I'm %s." : "Good day to you! How nice that somebody stops for a chat. I'm %s.", name.c_str());
            if (m_who.sitting) return format(variant == 0 ? "Hi! Come, take a seat. I'm %s." : "Oh, hello! I'm %s. I'm just resting my feet for a moment.", name.c_str());
            return format(variant == 0 ? "Hi there! I'm %s. Nice to meet you!" : (variant == 1 ? "Oh, hello! You startled me a little. I'm %s." : "Hey! I'm %s. Great place, isn't it?"), name.c_str());

        case PARK:
            if (seller) return "I see happy faces all day long. What more could I want?";
            if (child) return "It's the best place in the whole world! I never want to go home!";
            if (elder) return "I came here as a child. Everything is bigger now, but the smell of popcorn is the same.";
            return variant == 0 ? "I love it! The fountain is so pretty, and there is something to see everywhere."
                 : (variant == 1 ? "It's great. I only wanted to stay for an hour, and now I've been here all day!"
                                 : "Very nice! It's clean, people are friendly, and the queues are short.");

        case FAVOURITE: {
            m_mood = 0.75f;
            static const char* const why[9][2] = {
                {"The Roller Coaster! When you fly down that first hill, your stomach stays at the top.", "The Roller Coaster, of course. I've been on it three times today!"},
                {"The Ferris Wheel. From the top you can see the whole park.", "I like the Ferris Wheel. It's calm, and the view is wonderful."},
                {"The Pirate Ship! It swings so high that you float out of your seat for a second.", "The Pirate Ship. Sit at the very end, that's where it swings the most!"},
                {"The Chair Swing. It feels just like flying!", "The Chair Swing! Wind in your hair and your feet in the air."},
                {"The Park Train. You sit down, relax and see the park go by.", "The Park Train! I love the sound of the wheels on the rails."},
                {"The Carousel! The white horse is mine, please don't take it.", "The old Carousel. I rode it as a child, and it still makes me smile."},
                {"The Sky Drop! You sit up there, nothing happens, and then... whoosh!", "The Sky Drop. Two seconds without any weight, there is nothing like it!"},
                {"The Bumper Cars! Finally I can drive the way I want to.", "The Bumper Cars. I always aim for my best friend!"},
                {"The Tea Cups! Pull at the wheel and you spin until you see stars.", "The Tea Cups. They look harmless, but wait until somebody turns the wheel!"}};
            if (child && m_favourite != 2) return format("The %s! Mum says I can go again if I'm good. I'm always good!", rideName.c_str());
            return why[m_favourite % 9][taste(5, 2)];
        }
        case WHERE:
            if (!ride) return "I'm not sure, sorry!";
            m_pointing = true;
            m_target = ride->boardingPoint;
            return "The " + rideName + "? Look, it's " + direction(m_target) + ". The ticket booth is right next to it.";

        case SCARY:
            if (m_ride == 0) return child ? "I'm not scared! Well... maybe a little bit." : "Oh yes! But that's the fun of it. Hold on tight and scream as loud as you can!";
            if (m_ride == 2) return "Only when it swings all the way up. Then everybody screams, and I scream the loudest!";
            if (m_ride == 3) return "A little! When it gets faster, the chairs swing far out over the grass.";
            if (m_ride == 6) return "Scary? You wait at the very top and don't know when it drops. My knees were shaking. I went again at once!";
            if (m_ride == 7) return "Not scary, but hold on to the wheel! Everybody wants to bump into the new driver.";
            if (m_ride == 8) return "Only for your stomach! If you feel dizzy, just stop turning the wheel.";
            return "Not scary at all. It's just right if you want to slow down and look around.";

        case COST: {
            if (!ride) return "I don't remember, sorry.";
            std::string s = format("A ticket for the %s costs %d credits.", rideName.c_str(), ride->price);
            if (m_park.credits < ride->price) return s + " You can top up your credits at the entrance.";
            return s + (ride->price >= 80 ? " Not cheap, but worth every credit!" : " That's a fair price, I think.");
        }
        case COMPANY:
            if (m_who.sitting) return elder ? "My grandchildren are on the rides somewhere. I'm guarding this bench." : "With friends. They wanted to go on one more ride, so I'm waiting for them here.";
            if (child) return "With my family! They walk sooo slowly.";
            if (m_who.childrenAlong > 0) return "With my little one here. So much energy! I can hardly keep up.";
            if (m_who.company > 1) return "With my friends here. We try to come every year.";
            if (m_who.company == 1) return variant == 0 ? "With my best friend here. We've known each other since school." : "We're here together. It was my idea, and I'm very proud of it!";
            return "I came on my own today. That way I never have to wait for anybody!";

        case WEATHER:
            switch (m_park.season) {
                case Season::Winter:
                    if (night) return child ? "The snow glitters! And my hat keeps my ears warm." : "Yes! Coloured lights on the snow, there is nothing prettier.";
                    return child ? "Snow! Snow everywhere! I want to build a snowman next to the fountain!" : (elder ? "It's cold, but I have my scarf. And the park is so quiet and white." : "I love it! You only have to dress warmly, then the rides are twice as much fun.");
                case Season::Autumn:
                    if (night) return child ? "It gets dark so early now! That means more lights!" : "Yes, a bit chilly already. But the lights look warm.";
                    return child ? "I found a red leaf, a yellow one and a brown one!" : (elder ? "Autumn is my favourite time. All that gold on the trees!" : "The trees are beautiful right now. Look at the leaves dancing in the wind!");
                case Season::Spring:
                    if (night) return child ? "Even the flowers are asleep. But not me!" : "Yes, and the air smells of blossoms.";
                    return child ? "The trees are pink! Like candy floss!" : (elder ? "Everything is in bloom. It makes me feel young again." : "It is! The first warm days, and the trees are full of blossoms.");
                default: break;
            }
            if (night) return child ? "I'm allowed to stay up late today! Look at all the lights!" : "Yes! I like the park best at night, when all the lights are on.";
            return child ? "Yes! And I didn't even need my jacket!" : (elder ? "It is. Just right for my old bones." : "Perfect, isn't it? Not too hot, just a few white clouds.");

        case FOOD:
            if (seller) return format("Popcorn, freshly made, for %d credits: press E at the counter. And cold soda for %d: press X.", m_park.popcornPrice, m_park.sodaPrice);
            m_pointing = true;
            m_target = m_park.popcornShop;
            return format("Yes, popcorn! The shop with the red and white stripes is %s. A bag costs %d credits, a soda %d.", direction(m_target).c_str(), m_park.popcornPrice, m_park.sodaPrice);

        case JOKE: {
            m_mood = 1.0f;
            static const char* const jokes[] = {"Why did the skeleton not ride the coaster? It didn't have the guts!",
                                                "Why is the Ferris Wheel always so calm? It knows that everything comes around again!",
                                                "What do you call a pirate who skips class? Captain Hooky!",
                                                "Why did the train go to the doctor? It couldn't stop coughing. Choo! Choo!",
                                                "How does popcorn say hello? It just pops in!"};
            return jokes[taste(6, 5)];
        }
        case TIP:
            if (seller) return "Eat the popcorn after the Pirate Ship. Not before. Trust me!";
            if (child) return "You can press N to switch the night on! Don't tell anybody!";
            if (elder) return "Sit down on a bench now and then. The best show in the park is the people walking by.";
            return variant == 0 ? "Go up in the Ferris Wheel when it's dark. All the lights below you, it's magical!"
                 : (variant == 1 ? "On the coaster you should look around on the first hill. The view is amazing, if you dare!"
                                 : "The Shading Demo near the entrance is interesting. You can see how computer pictures are made!");
        case ABOUT:
            m_mood = 0.6f;
            if (seller) return "You're looking at it! Twelve years of popcorn, and I still eat it every day.";
            if (child) return variant == 0 ? "Drawing, football, and ice cream! Mostly ice cream." : "I collect stones. I have fifty-two! Do you want to see one?";
            if (elder) return "I was a teacher for forty years. Now I have time for the important things, like this.";
            switch (taste(7, 5)) {
                case 0: return "I'm a nurse. After a week of night shifts, a day like this is exactly what I need.";
                case 1: return "I fix bicycles. So I can't help it, I always look at the wheels of the coaster first.";
                case 2: return "I study computer graphics. When I see that fountain, I only think about particles!";
                case 3: return "I'm a cook. Today somebody else has to do the cooking.";
                default: return "I work in an office. Lots of screens, no fountains. So I enjoy this!";
            }
        case BUSY: {
            std::string running;
            int count = 0;
            for (size_t i = 0; i < m_park.rides.size(); ++i) {
                if (m_park.rides[i]->state() == RideState::Stopped) continue;
                if (count++ > 0) running += ", ";
                running += titleCase(m_park.rides[i]->name());
            }
            if (count == 0) return "I think all of them are standing still at the moment. Go and start one!";
            if (count == (int)m_park.rides.size()) return "All of them! You can take whatever you like.";
            if (count == 1) return "Only the " + running + " right now. You can start the others yourself!";
            return format("I can see %d of them moving: ", count) + running + ".";
        }
        default:
            m_mood = 0.8f;
            if (seller) return "See you soon! Everybody comes back for more.";
            if (child) return "Bye bye! Have fun!";
            if (elder) return "Take care of yourself, my friend. It was lovely talking to you.";
            return variant == 0 ? "Bye! Have a great time!" : (variant == 1 ? "It was nice talking to you. See you around!" : (night ? "Good night, and enjoy the lights!" : "Bye! Enjoy the rest of your day!"));
    }
}

// ------------------------------------------------------------- free questions --
namespace {
// A question reduced to small letters and single spaces: " how much is the pirate ship "
struct Question {
    std::string text;
    std::vector<std::string> words;

    explicit Question(const std::string& s) : text(" ") {
        std::string word;
        for (size_t i = 0; i <= s.size(); ++i) {
            const char c = i < s.size() ? (char)std::tolower((unsigned char)s[i]) : ' ';
            if (std::isalnum((unsigned char)c)) { word += c; continue; }
            if (c == '\'') continue;                                 // what's = whats
            if (word.empty()) continue;
            words.push_back(word);
            text += word + " ";
            word.clear();
        }
    }
    // One of the words of the list; "scar*" stands for every word that starts with "scar".
    bool has(const char* list) const {
        std::string key;
        for (const char* c = list;; ++c) {
            if (*c && *c != ' ') { key += *c; continue; }
            if (!key.empty()) {
                const bool open = key[key.size() - 1] == '*';
                const std::string start = open ? key.substr(0, key.size() - 1) : key;
                for (size_t i = 0; i < words.size(); ++i)
                    if (open ? words[i].compare(0, start.size(), start) == 0 : words[i] == start) return true;
            }
            key.clear();
            if (!*c) return false;
        }
    }
    bool says(const char* phrase) const { return text.find(std::string(" ") + phrase + " ") != std::string::npos; }
    // The longest word is probably what the question is about.
    std::string subject() const {
        static const char* const common = " about there their where which would could should because really please something anything someone people think know when what have does with this that from your like want tell many much were they them ";
        std::string best;
        for (size_t i = 0; i < words.size(); ++i)
            if (words[i].size() > 3 && words[i].size() > best.size() && std::string(common).find(" " + words[i] + " ") == std::string::npos) best = words[i];
        return best;
    }
};
}

void Conversation::ask(const std::string& typed) {
    const Question q(typed);
    if (!m_active || q.words.empty()) return;
    m_playerLine = typed;
    m_pointing = false;
    const bool child = m_who.child, elder = m_who.elder, night = m_park.night;

    // ---- which ride? "it" means the ride mentioned before ----
    int ride = -1;
    if (q.has("coaster* rollercoaster* roller")) ride = 0;
    else if (q.has("ferris wheel*")) ride = 1;
    else if (q.has("pirate* ship* boat*")) ride = 2;
    else if (q.has("carousel* horse* pony ponies merry")) ride = 5;
    else if (q.has("tower* drop* fall")) ride = 6;
    else if (q.has("bumper* dodgem* car cars")) ride = 7;
    else if (q.has("teacup* cup cups tea")) ride = 8;
    else if (q.has("swing* chair chairs")) ride = 3;
    else if (q.has("train* locomotive railway")) ride = 4;
    if (ride >= (int)m_park.rides.size()) ride = -1;
    if (ride >= 0) m_ride = ride;
    const Ride* now = m_park.rides.empty() ? nullptr : m_park.rides[m_ride];
    const std::string rideName = now ? titleCase(now->name()) : "ride";
    const bool aboutRide = ride >= 0 || (now && q.has("it ride rides one"));

    const bool where = q.has("where wheres") || q.says("how do i get") || q.says("how can i get") || q.says("way to") || q.says("how far") || q.has("direction directions");
    const bool price = q.has("cost* price* expensive cheap* fee") || q.says("how much") || q.says("pay for");
    const bool food = q.has("eat* food hungry popcorn* snack* drink* thirsty soda* cola coke lemonade ice burger pizza lunch dinner");

    // ---- the person ----
    if (q.has("bye goodbye cya farewell") || q.says("see you") || q.says("have to go") || q.says("got to go") || q.says("good night")) return say(BYE);
    if (q.has("stupid idiot ugly dumb hate* fool") || q.says("shut up")) return say(child ? "Hey! That's not nice. Mum says you should be kind to everybody." : "That's not very kind. Let's talk about something nicer, shall we?", 0.0f, HELLO);
    if (q.has("with") && q.has("who whom")) return say(COMPANY);
    const size_t told = q.text.find(" my name is ");
    if (told != std::string::npos && told + 12 < q.text.size()) {
        std::string you = q.text.substr(told + 12);
        you = you.substr(0, you.find(' '));
        you[0] = (char)std::toupper((unsigned char)you[0]);
        return say("Nice to meet you, " + you + "! " + (child ? "Do you like rides, too?" : "I hope you're having a lovely time here."), 0.9f, HELLO);
    }
    if (q.says("your name") || q.says("who are you") || q.says("who r u") || q.says("are you called") || q.has("name")) return say("My name is " + nameOf(m_who) + ". " + (child ? "What's yours?" : "And it's a pleasure to meet you!"), 0.7f, HELLO);
    if (q.says("how old") || q.says("your age")) {
        if (child) return say(format("I'm %d! Almost a grown-up.", 6 + taste(3, 4)), 0.7f, ABOUT);
        return say(elder ? "Old enough to remember when this park had only one ride, and young enough to try all the new ones!" : "Old enough to pay the full price for the rides, sadly!", 0.7f, ABOUT);
    }
    // ---- things to do ----
    if (q.has("firework* rocket* explosion* sparks")) {
        if (m_park.fireworks) return say(child ? "Look up! They're so loud and so pretty!" : "Just look at the sky! Isn't it wonderful?", 1.0f, PARK);
        return say(night ? "There is a show every evening. Press G if you want to see another one!" : "They light them after dark, behind the train. Press N and wait a moment, or press G at night.", 0.8f, PARK);
    }
    if (q.has("toss throw* teddy bear bears cans prize* win games") || q.says("a game") || q.says("play something") || q.says("can i play") || q.says("can i do")) {
        show(m_park.canToss);
        return say(format("Try the can toss! It's %s. %d credits for five balls. Hold the mouse button, and let go when the bar reaches the mark.", direction(m_park.canToss).c_str(), m_park.canTossPrice), 0.8f, TIP);
    }
    if (q.has("balloon*")) {
        show(m_park.balloons);
        return say(format(child ? "I want a red one! The balloons are %s. They cost %d credits." : "There is a balloon stand with a striped umbrella, %s. A balloon costs %d credits.", direction(m_park.balloons).c_str(), m_park.balloonPrice), 0.9f, TIP);
    }
    if (q.has("pass stamp* reward*")) return say("Every ride gives you a stamp on your ride pass. If you try all of them, you win 500 credits!", 0.8f, TIP);
    if (q.has("map lost")) return say("Press TAB, then you see a map of the whole park. It can even take you where you want to go!", 0.6f, TIP);
    if (q.has("photo* picture* camera selfie")) return say(child ? "Say cheese! You have to press P." : "Press P to take a photo. The Ferris Wheel at night is my favourite picture!", 0.7f, TIP);
    if (q.says("are you real") || q.has("robot computer ai npc bot human game simulation graphics opengl code program*"))
        return say(child ? "I'm made of triangles! Thousands of them! Cool, right?" : "Between you and me? I'm made of about fifty thousand triangles. But I try to be good company!", 0.8f, TIP);
    if (q.says("how are you") || q.says("how r u") || q.says("how do you do") || q.says("how is it going") || q.says("hows it going") || q.says("are you ok") || q.says("whats up"))
        return say(child ? "Super! I'm in an amusement park!" : (elder ? "Very well, thank you for asking. My feet are a little tired, that's all." : "I'm fine, thanks! A day in the park always helps. I hope you're well, too."), 0.7f, HELLO);
    if (q.has("love marry date boyfriend girlfriend kiss* beautiful pretty handsome cute") && q.has("you your u me"))
        return say(child ? "Eww! Let's talk about the rides!" : "Oh, that's kind of you! But I only came here for the rides.", 0.6f, PARK);
    if (q.has("thank* thx")) return say(child ? "You're welcome!" : "You're welcome! I'm happy to help.", 0.8f, HELLO);
    if (q.has("sorry")) return say("Don't worry, everything is fine!", 0.6f, HELLO);
    if (q.says("where are you from") || q.says("where do you live") || q.says("which country") || q.says("which city") || q.says("where do you come from"))
        return say(child ? "From the house with the blue door! It's not far." : "I live in the town nearby. On quiet evenings I can hear the coaster from my window.", 0.5f, ABOUT);
    if (q.has("toilet* restroom* bathroom* wc loo")) return say("Good question! I haven't seen any toilets here. I think they forgot to build them!", 0.6f, TIP);

    // ---- places ----
    if (where && ride < 0) {
        if (food) return say(FOOD);
        if (q.has("exit entrance gate out")) { show(m_park.entrance); return say("The gate is " + direction(m_park.entrance) + ". Are you leaving already?", 0.4f, TIP); }
        if (q.has("fountain* water")) { show(m_park.fountain); return say("The fountain is " + direction(m_park.fountain) + ". You can't miss it, it's in the middle of the park.", 0.5f, PARK); }
        if (q.has("money credit* bank atm top")) { show(m_park.checkIn); return say("You get more credits at the check-in booth next to the entrance. That's " + direction(m_park.checkIn) + ".", 0.4f, COST); }
        if (q.has("bench* sit* seat*")) return say("There are benches all along the paths. Walk up to one and press E, there is always a free place.", 0.5f, TIP);
        if (q.has("parents mum mom dad family friend* husband wife")) return say(COMPANY);
        if (q.says("am i") || q.says("are we")) return say("You're in the best amusement park I know! The fountain is the middle, and the signs show you the way to the rides.", 0.6f, PARK);
        if (q.has("ticket* booth*") && !now) return say(BUSY);
    }

    // ---- rides ----
    if (now && (aboutRide || where || price || q.has("ticket*"))) {
        if (where && !food) return say(WHERE);
        if (price && !food) return say(COST);
        if (q.has("scar* danger* safe* afraid fear* exciting sick accident*")) return say(SCARY);
        if (q.has("running open closed moving stopped working") && ride >= 0)
            return say("The " + rideName + (now->state() == RideState::Stopped ? " is standing still. You can start it yourself at its entrance, with F." : " is running right now. Quick, go and have a look!"), 0.5f, WHERE);
        if (q.has("fast high tall long big speed height") && !q.says("how long have")) {
            static const char* const facts[9] = {"Very! It climbs up high, and then you race down faster than a car on a country road. The whole lap takes a minute or two.",
                                                 "It's the highest place in the park. One turn is slow, so you have plenty of time to look around.",
                                                 "It swings higher and higher, until you look straight down at the ground.",
                                                 "It starts slowly. The faster it turns, the higher the chairs fly.",
                                                 "Slow and comfortable. You could almost walk beside it, but sitting is nicer.",
                                                 "It turns four times a minute, and the horses gallop up and down. Fast enough for me!",
                                                 "The tower is thirty-five metres high. You fall so fast that you weigh nothing for two seconds!",
                                                 "Not faster than a good runner. But it feels fast when somebody comes straight at you!",
                                                 "That depends on you! The more you turn the wheel, the faster your cup spins."};
            return say(facts[m_ride % 9], 0.6f, SCARY);
        }
        if ((q.has("how") && q.has("start* stop* board* enter use get ride")) || q.says("can i ride") || q.says("can i start"))
            return say("Buy a ticket at the booth next to the " + rideName + ", then go to its entrance and press E. With F you start and stop the ride.", 0.5f, WHERE);
        if (ride >= 0) {
            static const char* const opinions[9] = {"The Roller Coaster is wild! The first hill is the best part. Keep your hands up, if you're brave.",
                                                    "The Ferris Wheel is lovely, above all at night, when the whole park is glowing below you.",
                                                    "The Pirate Ship is great fun. The seats at the ends swing the most.",
                                                    "The Chair Swing makes you feel like a bird. I could do it all day.",
                                                    "The Park Train is perfect for a rest. Take a seat by the window and wave at the people.",
                                                    "The Carousel is so pretty! Sixteen horses, and every one has a golden pole.",
                                                    "The Sky Drop is only for brave people. The view from the top is great, if you keep your eyes open.",
                                                    "The Bumper Cars are great fun! You drive with W and S and steer with A and D.",
                                                    "The Tea Cups are lovely. Press A or D in your cup, and it spins faster and faster!"};
            return say(opinions[ride], 0.7f, FAVOURITE);
        }
    }

    // ---- everything else ----
    if (food) return say(FOOD);
    if (q.has("credit* money broke")) { show(m_park.checkIn); return say(format("You have %d credits. If you need more, the check-in booth at the entrance tops them up for free!", m_park.credits), 0.5f, COST); }
    if (q.has("joke* funny laugh")) return say(JOKE);
    if (q.has("running open closed moving working")) return say(BUSY);
    if (q.has("why")) return say(child ? "I don't know! Grown-ups always say: because it is like that!" : "Why? That's a question for a clever book, I'm afraid. I'm better with rides and popcorn.", 0.5f, HELLO);
    if (q.has("sit bench* seat*")) return say("There are benches all along the paths. Walk up to one and press E, there is always a free place.", 0.5f, TIP);
    if (q.has("snow* snowman winter cold") && m_park.season == Season::Winter) return say(WEATHER);
    if (q.has("leaf leaves autumn fall") && m_park.season == Season::Autumn) return say(WEATHER);
    if (q.has("blossom* spring flower*") && m_park.season == Season::Spring) return say(WEATHER);
    if (q.has("season* spring summer autumn winter snow* snowman")) {
        static const char* const now[4] = {"It's spring, the trees are in bloom!", "It's summer! The best time for a park, if you ask me.", "It's autumn, the leaves are turning red and gold.", "It's winter! Can't you feel it in your fingers?"};
        return say(now[(int)m_park.season], 0.5f, WEATHER);
    }
    if (q.has("parachut* skydiv* jump*")) return say(child ? "Did you see the people under the parachutes? I want to do that when I'm big!" : "The parachutes? They jump out of a balloon and land on the meadow over there. If you dare, press J!", 0.6f, TIP);
    if (q.has("rain* storm* umbrella*")) return say("Rain? I don't think so. I've only ever seen friendly clouds here.", 0.5f, WEATHER);
    if (q.has("weather rain* sun* hot cold wind* cloud* sky moon star stars")) return say(WEATHER);
    if (q.has("time clock late night evening today day")) return say(night ? "It's dark already, so it must be late. But the lights make it the best time of the day!" : "I don't wear a watch in the park. The sun is still up, so there's plenty of time!", 0.5f, WEATHER);
    if (q.has("alone friend* family husband wife kids children parents mum mom dad brother sister") || q.says("who are you here") || q.says("with whom")) return say(COMPANY);
    if (q.has("job work* living profession study school teacher") || q.says("do you do")) return say(ABOUT);
    if (q.has("favorite favourite best prefer")) return say(FAVOURITE);
    if (q.has("recommend* advice tip* suggest* should bored boring") || q.says("what can i do") || q.says("what to do")) return say(TIP);
    if (q.says("like to do") || q.has("hobby hobbies music song* football cricket sport* movie* film* book* read* sing* dance*"))
        return say(child ? "Football! And drawing monsters. Do you want to see my monster face?" : "I like music and long walks. And people watching, so a park is just the right place for me.", 0.6f, ABOUT);
    if (q.has("animal* bird* dog* cat cats")) return say("Did you hear the birds in the trees? They sing all day long. At night the crickets take over.", 0.6f, PARK);
    if (q.has("fountain* tree* flower* bench* lamp* light*")) return say("Somebody takes good care of everything here. The fountain is my favourite. Go close to it and listen!", 0.6f, PARK);
    if (q.has("help control* key keys")) return say("Press H to see all the controls. And if you get lost, just ask one of us. We don't bite!", 0.5f, TIP);
    if (q.has("scar* danger* safe* afraid")) return say(SCARY);
    if (q.has("park place here")) return say(PARK);
    if (q.has("hi hello hey hiya morning afternoon")) return say(child ? "Hi hi hi! What do you want to know?" : "Hello! What would you like to know?", 0.8f, HELLO);
    if (q.has("yes yeah yep sure ok okay fine cool nice great good wow")) return say(child ? "Yay!" : "Wonderful! Is there anything else you would like to know?", 0.8f, HELLO);
    if (q.has("no nope nothing never")) return say("All right! Just ask if something comes to your mind.", 0.4f, HELLO);

    // ---- not understood ----
    const std::string subject = q.subject();
    const int kind = m_puzzled++ % 3;
    if (kind == 0 && !subject.empty() && subject.size() < 20)
        return say("Hmm, \"" + subject + "\"? I don't know much about that, sorry. But ask me about the rides, the prices or the way!", 0.3f, HELLO);
    if (kind == 1) return say(child ? "I don't know that one! I'm only little. Ask me about the rides!" : "That's a good question, but you've got me there. I know the rides and the food here, that's all.", 0.4f, HELLO);
    return say("Sorry, I didn't quite understand. Could you say it in other words?", 0.2f, HELLO);
}
