// =============================================================================
//  Park.cpp  -  construction order, per-frame update, drawing, light collection
//               and the INTERACTION definitions of every interactive object.
//  (The static layout - ground, paths, buildings, scenery - is in ParkLayout.cpp)
// =============================================================================
#include "park/Park.h"
#include <cstdarg>
#include <cstdio>
#include "core/Config.h"
#include "gfx/Renderer.h"
#include "rides/BumperCars.h"
#include "rides/Carousel.h"
#include "rides/ChairSwing.h"
#include "rides/DropTower.h"
#include "rides/FerrisWheel.h"
#include "rides/PirateShip.h"
#include "rides/RollerCoaster.h"
#include "rides/TeaCups.h"
#include "rides/TrainRide.h"
#include "scene/Props.h"

using namespace Materials;

namespace {
std::string format(const char* fmt, ...) {
    char buf[512];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    return std::string(buf);
}
const vec3 DEMO_CENTER(-14.0f, 0.0f, 32.0f);
}

Park::Park(GameContext& context) : m_ctx(context), m_crowd(context) {
    // ---- rides (each adds its own static structure + colliders) ----
    m_ferris.reset(new FerrisWheel(vec3(-38.0f, 0.0f, -42.0f), m_static, m_collision));
    m_coaster.reset(new RollerCoaster(vec3(-14.0f, 0.0f, 4.0f), m_static, m_collision));
    m_pirate.reset(new PirateShip(vec3(-34.0f, 0.0f, 30.0f), m_static, m_collision));
    m_swing.reset(new ChairSwing(vec3(-33.0f, 0.0f, -5.0f), m_static, m_collision));
    m_train.reset(new TrainRide(vec3(-2.0f, 0.0f, -50.0f), m_static, m_collision));
    m_carousel.reset(new Carousel(vec3(12.2f, 0.0f, -7.4f), m_static, m_collision));
    m_tower.reset(new DropTower(vec3(-12.4f, 0.0f, -9.0f), m_static, m_collision));
    m_bumpers.reset(new BumperCars(vec3(43.0f, 0.0f, 35.2f), m_static, m_collision));
    m_cups.reset(new TeaCups(vec3(22.4f, 0.0f, 39.0f), m_static, m_collision));
    m_rides.push_back(m_coaster.get());
    m_rides.push_back(m_ferris.get());
    m_rides.push_back(m_pirate.get());
    m_rides.push_back(m_swing.get());
    m_rides.push_back(m_train.get());
    m_rides.push_back(m_carousel.get());
    m_rides.push_back(m_tower.get());
    m_rides.push_back(m_bumpers.get());
    m_rides.push_back(m_cups.get());

    // areas kept free of random trees
    reserve(18.0f, -76.0f, 62.0f, 13.0f);     // roller coaster
    reserve(-55.0f, -50.0f, -21.0f, -33.0f);  // ferris wheel
    reserve(-25.0f, -63.0f, 19.0f, -32.0f);   // train
    reserve(-49.0f, 20.0f, -19.0f, 38.0f);    // pirate ship
    reserve(-47.0f, -19.0f, -19.0f, 9.0f);    // chair swing
    reserve(5.0f, -14.6f, 19.4f, -0.2f);      // carousel
    reserve(-18.2f, -14.8f, -6.6f, -3.2f);    // drop tower
    reserve(32.0f, 26.0f, 54.0f, 43.4f);      // bumper cars
    reserve(15.8f, 32.0f, 29.0f, 45.6f);      // tea cups

    reserve(-122.0f, -42.0f, -74.0f, 42.0f);  // landing place of the parachutes

    buildGround();
    buildPaths();
    buildFence();
    buildEntrance();
    buildPlaza();
    buildPopcornShop();
    buildCanToss();
    buildBalloonStand();
    buildShadingDemo();
    buildOutside();
    buildRideDecorations();
    registerInteractions();
    buildStreetLights();
    buildScenery();                            // last: fills the remaining free space
    buildPeople();
    addBenchSeats();

    m_parachutes.build();
    m_trackPoints = m_coaster->trackPoints(3.0f);
    m_parachutes.setPark([this](float x, float z) { return maxf(pathHeight(x, z), m_collision.groundHeight(x, z)); }, [this](const vec3& p, float dt) { return keepClear(p, dt); });

    {   // snowflakes, leaves and petals, see driftFlake() in motion.glsl
        MeshBuilder b;
        Random rng(77);
        const int FLAKES = 6500;
        const Material air(vec3(1.0f), 0.9f, 0.55f, 0.0f, 4.0f, 0.0f, SurfaceType::Flake);
        for (int i = 0; i < FLAKES; ++i) {
            const vec3 seed(rng.next01(), rng.next01(), rng.next01()), up(0, 1, 0);
            const float order = (i + 0.5f) / FLAKES;
            const unsigned int v = b.addVertex(vec3(-1, -1, order), up, air, seed);
            b.addVertex(vec3(1, -1, order), up, air, seed);
            b.addVertex(vec3(1, 1, order), up, air, seed);
            b.addVertex(vec3(-1, 1, order), up, air, seed);
            b.addTriangle(v, v + 1, v + 2);
            b.addTriangle(v, v + 2, v + 3);
        }
        m_flakes.upload(b);
    }

    const StaticBatch* onGround[2] = {&m_static, &m_flat};
    m_grass.build(onGround, 2, grassVariation);
    m_static.upload();
    m_flat.upload();
    m_plants.upload();
    std::printf("[park] built: %u static vertices in %d cells, %d colliders, %d interactive objects, %d plants\n",
                staticVertexCount(), staticCellCount(), m_collision.colliderCount(), m_interactions.count(), m_plants.count());
}

Park::~Park() {}

// ------------------------------------------------------------------ update --
void Park::update(float dt, const vec3& playerPos) {
    m_time += dt;
    for (size_t i = 0; i < m_rides.size(); ++i) m_rides[i]->update(dt);
    m_crowd.update(dt, playerPos);
    m_parachutes.update(dt);
    m_canToss.update(dt);
    m_balloons.update(dt, vec3(0.9f, 0.0f, 0.35f) * cfg.wind);
    m_fireworks.update(dt, m_ctx.playerEye);
    m_gateLeft.update(dt);
    m_gateRight.update(dt);
    if (m_demoOrbit) m_demoAngle += dt * 0.6f;

    // highlight the selected Ferris-wheel cabin while the player is near the platform
    m_ferris->showSelection = !m_ctx.playerIsRiding &&
                              horizontalDistance(playerPos, m_ferris->boardingPoint) < 14.0f;
}

vec3 Park::keepClear(const vec3& position, float dt) const {
    vec3 p = position;
    const float away = std::sqrt(p.x * p.x + p.z * p.z), limit = 185.0f;          // nobody is blown out of sight
    if (away > limit) { p.x *= limit / away; p.z *= limit / away; }
    struct Tall { const Ride* ride; float radius, height; };
    const Tall tall[] = {{m_tower.get(), 5.5f, 44.0f}, {m_ferris.get(), 19.0f, 38.0f}, {m_swing.get(), 11.0f, 14.0f}, {m_pirate.get(), 11.0f, 15.0f}, {m_carousel.get(), 7.0f, 8.0f}};
    for (size_t i = 0; i < sizeof(tall) / sizeof(tall[0]); ++i) {
        vec3 d = p - tall[i].ride->center; d.y = 0.0f;
        const float dist = length(d);
        if (p.y < tall[i].height && dist < tall[i].radius && dist > 0.01f) p += d * ((tall[i].radius - dist) / dist);
    }
    for (size_t i = 0; i < m_trackPoints.size(); ++i) {
        const vec3 d = p + vec3(0.0f, 2.0f, 0.0f) - m_trackPoints[i];
        const float dist = length(d), room = 4.5f;
        if (dist < room && dist > 0.01f) p += d * ((room - dist) / dist);
    }
    // roofs, stalls and trees: the wind carries the person over the edge
    const vec3 beside = m_collision.resolve(p, 0.5f, p.y - 0.9f, 1);
    if (horizontalDistance(beside, p) > 0.25f) p.y += 3.6f * dt;
    p = beside + vec3(0.0f, p.y - beside.y, 0.0f);
    const vec3 push(p.x - position.x, 0.0f, p.z - position.z);
    const float shove = length(push), most = 12.0f * dt;               // no sudden jumps
    return shove > most ? vec3(position.x, p.y, position.z) + push * (most / shove) : p;
}

static vec3 demoLightPosition(float angle) {
    return DEMO_CENTER + vec3(std::cos(angle) * 4.2f, 2.7f, std::sin(angle) * 2.4f);
}

// -------------------------------------------------------------------- draw --
void Park::drawRoofs(Renderer& r) const {
    m_static.draw(r);
    m_carousel->draw(r);
    m_swing->draw(r);
}

void Park::draw(Renderer& r) const {
    r.setSnow(true);
    m_static.draw(r);
    r.setSnow(false);
    for (size_t i = 0; i < m_rides.size(); ++i) m_rides[i]->draw(r);
    m_crowd.draw(r);
    const vec3 kettle = m_popcornKettle.translation();
    if (!r.isShadowPass() && distance(kettle, r.cameraPosition()) < 22.0f && r.isVisible(kettle - vec3(0.5f), kettle + vec3(0.5f)))
        m_crowd.popcorn().drawPopping(r, m_popcornKettle, m_time);
    r.setSnow(true);
    m_plants.draw(r);
    r.setSnow(false);
    m_canToss.draw(r);
    m_balloons.draw(r);
    m_balloons.drawPassengers(r, m_crowd);
    m_gateLeft.draw(r);
    m_gateRight.draw(r);
    r.draw(m_demoLightMesh, translate(demoLightPosition(m_demoAngle)));
    // Ground last: pixels already covered by objects are skipped by the depth test.
    // Leaving it out of the shadow map saves filling the whole map every frame.
    if (!r.isShadowPass()) {
        r.setSnow(true);
        m_grass.draw(r);
        m_flat.draw(r);
        r.setSnow(false);
    }
}

void Park::drawTransparent(Renderer& r) const {
    if (r.isVisible(m_fountainPos + vec3(-5, 0, -5), m_fountainPos + vec3(5, 6, 5))) {
        r.beginTransparent();
        r.draw(m_waterfallMesh, mat4());
        r.endTransparent();
    }
    if (r.season.y < 0.999f && r.cameraPosition().y < 70.0f) {
        r.beginTransparent();
        r.draw(m_flakes, mat4());
        r.endTransparent();
    }
    m_fireworks.draw(r);
}

void Park::describeMap(ParkMap& map) const {
    map.places.clear();
    map.paths.clear();
    auto place = [&](const std::string& name, const vec3& at, const vec3& arrival, const vec3& lookAt) {
        vec3 a(arrival.x, m_collision.groundHeight(arrival.x, arrival.z), arrival.z);
        ParkMap::Place p = {name, at, a, degrees(std::atan2(lookAt.z - a.z, lookAt.x - a.x))};
        map.places.push_back(p);
    };
    for (size_t i = 0; i < m_rides.size(); ++i) place(m_rides[i]->name(), m_rides[i]->center, m_rides[i]->boardingPoint, m_rides[i]->center);
    place("POPCORN SHOP", vec3(13.0f, 0.0f, 34.0f), popcornShopPosition(), vec3(13.0f, 0.0f, 34.0f));
    place("CAN TOSS", m_canToss.target(), m_canToss.counter() + vec3(0.0f, 0.0f, -1.6f), m_canToss.target());
    place("BALLOONS", m_balloons.counter() - vec3(0.0f, 0.0f, 1.2f), m_balloons.counter() + vec3(0.0f, 0.0f, 0.4f), m_balloons.counter() - vec3(0.0f, 0.0f, 1.2f));
    place("FOUNTAIN", m_fountainPos, m_fountainPos + vec3(0.0f, 0.0f, 9.2f), m_fountainPos);
    place("ENTRANCE", vec3(0.0f, 0.0f, 46.0f), vec3(0.0f, 0.0f, 41.0f), vec3(0.0f, 0.0f, 0.0f));
    for (size_t i = 0; i < m_paths.size(); ++i) {
        const Rect& r = m_paths[i].area;
        map.paths.push_back(vec4(r.minX, r.minZ, r.maxX, r.maxZ));
    }
    map.coaster = m_coaster->trackPoints(3.0f);
    map.railway = m_train->trackPoints(2.5f);
    map.fence = parkBounds();
    map.fountain = m_fountainPos;
}

void Park::collectLights(std::vector<PointLight>& points, std::vector<SpotLight>& spots, float night) const {
    points.clear();
    spots.clear();
    if (night > 0.01f) {
        for (size_t i = 0; i < m_nightLights.size(); ++i) {
            PointLight l = m_nightLights[i];
            l.intensity *= night;
            points.push_back(l);
        }
        for (int i = 0; i < Balloons::HOT_AIR_COUNT; ++i)             // the burners light up their baskets
            points.push_back(PointLight(transformPoint(m_balloons.basket(i), vec3(0.0f, 3.5f, 0.0f)), vec3(1.0f, 0.62f, 0.28f), (0.8f + 4.5f * m_balloons.burner(i)) * night, 9.0f));
        for (size_t i = 0; i < m_nightSpots.size(); ++i) {
            SpotLight s = m_nightSpots[i];
            s.intensity *= night;
            spots.push_back(s);
        }
    }
    for (size_t i = 0; i < m_alwaysLights.size(); ++i) points.push_back(m_alwaysLights[i]);
    for (size_t i = 0; i < m_alwaysSpots.size(); ++i) spots.push_back(m_alwaysSpots[i]);
    for (size_t i = 0; i < m_rides.size(); ++i) m_rides[i]->collectLights(points, night);
    points.push_back(PointLight(demoLightPosition(m_demoAngle), vec3(1.0f, 0.95f, 0.85f), 5.0f, 9.0f));
}

Ride* Park::nearestRide(const vec3& p, float maxDistance) const {
    Ride* best = nullptr;
    float bestD = maxDistance;
    for (size_t i = 0; i < m_rides.size(); ++i) {
        float d = minf(horizontalDistance(p, m_rides[i]->center), horizontalDistance(p, m_rides[i]->boardingPoint));
        if (d < bestD) { bestD = d; best = m_rides[i]; }
    }
    return best;
}

// ============================================================ INTERACTIONS ==

void Park::addTicketBooth(Ride* ride, const vec3& pos, float yaw, const vec3& roofColor) {
    vec3 front = Props::ticketBooth(m_static.at(pos), pos, yaw, roofColor, ride->name(), format("%d CREDITS", ride->price));
    m_collision.addBoxCentered(pos, 3.0f, 3.0f, 3.5f);
    reserve(pos.x - 2.0f, pos.z - 2.0f, pos.x + 2.0f, pos.z + 2.0f);

    Interactable it;
    it.name = ride->name() + " TICKETS";
    it.position = front;
    it.radius = 2.8f;
    it.ride = ride;
    GameContext* ctx = &m_ctx;
    it.prompt = [ride, ctx]() {
        return format("%s\nTicket: %d credits    (you own %d)\nPress E to purchase",
                      ride->name().c_str(), ride->price, ctx->player.ticketsFor(ride->name()));
    };
    it.onPrimary = [ride, ctx]() { ctx->player.buyTicket(ride->name(), ride->price); };
    m_interactions.add(it);
}

mat4 Park::benchMatrix(const BenchPlace& p) const {
    float ground = maxf(p.pos.y, pathHeight(p.pos.x, p.pos.z));
    return translate(vec3(p.pos.x, ground, p.pos.z)) * rotateY(p.yaw + PI);
}

// Every bench has a free place: walk up to it and press E.
void Park::addBenchSeats() {
    GameContext* ctx = &m_ctx;
    for (size_t i = 0; i < m_benches.size(); ++i) {
        const mat4 eye = benchMatrix(m_benches[i]) * translate(m_benches[i].freeX, 1.21f, 0.02f);
        Interactable it;
        it.name = "Bench";
        it.position = m_benches[i].pos;
        it.radius = 2.0f;
        it.prompt = []() { return std::string("BENCH\nPress E to sit down"); };
        it.onPrimary = [ctx, eye]() { if (ctx->sitDown) ctx->sitDown(eye); };
        m_interactions.add(it);
    }
}

void Park::addBoardingPoint(Ride* ride) {
    Interactable it;
    it.name = ride->name() + " ENTRANCE";
    it.position = ride->boardingPoint;
    it.radius = 3.5f;
    it.ride = ride;
    GameContext* ctx = &m_ctx;
    FerrisWheel* ferris = (ride == m_ferris.get()) ? m_ferris.get() : nullptr;

    it.prompt = [ride, ctx, ferris]() {
        std::string s = format("%s  [%s]\n", ride->name().c_str(), rideStateName(ride->state()));
        if (ferris) s += format("Selected cabin: #%d   (LEFT / RIGHT to choose)\n", ferris->selectedCabin + 1);
        if (ctx->player.ticketsFor(ride->name()) > 0)
            s += ferris ? "Press E to enter the selected cabin (uses 1 ticket)\n"
                        : "Press E to board (uses 1 ticket)\n";
        else
            s += "You need a ticket - buy one at the ticket booth\n";
        s += ride->state() == RideState::Stopped ? "Press F to start the ride" : "Press F to stop the ride";
        return s;
    };
    it.onPrimary = [ride, ctx]() {
        if (!ctx->player.useTicket(ride->name())) {
            ctx->player.notify("You need a " + ride->name() + " ticket. Buy one at the ticket booth!", 3.5f);
            return;
        }
        if (ctx->boardRide) ctx->boardRide(ride, ride->defaultSeat());
    };
    it.onSecondary = [this, ride, ctx]() {
        bool wasActive = ride->state() != RideState::Stopped;
        ride->toggle();
        if (!wasActive) ctx->player.notify(ride->name() + " is starting...", 2.5f);
        else if (ride == m_coaster.get()) ctx->player.notify("The coaster always completes its lap and brakes in the station.", 3.5f);
        else if (ride == m_train.get()) ctx->player.notify("The train will stop at the station.", 3.0f);
        else ctx->player.notify(ride->name() + " is slowing down...", 2.5f);
    };
    if (ferris) it.onCycle = [ferris](int dir) { ferris->selectCabin(dir); };
    m_interactions.add(it);
}

void Park::registerInteractions() {
    GameContext* ctx = &m_ctx;

    // ---- ride ticket booths + boarding points ----
    addTicketBooth(m_coaster.get(), vec3(55.0f, 0.0f, 24.5f), PI, rgb(0, 140, 160));
    addTicketBooth(m_ferris.get(), vec3(-32.5f, 0.0f, -31.0f), -PI * 0.5f, rgb(200, 40, 50));
    addTicketBooth(m_pirate.get(), vec3(-40.0f, 0.0f, 22.5f), PI * 0.5f, rgb(110, 60, 30));
    addTicketBooth(m_swing.get(), vec3(-27.5f, 0.0f, 11.5f), -PI * 0.5f, rgb(220, 160, 30));
    addTicketBooth(m_train.get(), vec3(7.0f, 0.0f, -31.5f), -PI * 0.5f, rgb(40, 90, 60));
    addTicketBooth(m_carousel.get(), vec3(6.5f, 0.0f, 1.4f), -PI * 0.5f, rgb(176, 28, 48));
    addTicketBooth(m_tower.get(), vec3(-6.5f, 0.0f, -15.2f), PI * 0.5f, rgb(92, 48, 150));
    addTicketBooth(m_bumpers.get(), vec3(38.4f, 0.0f, 24.0f), PI, rgb(24, 40, 92));
    addTicketBooth(m_cups.get(), vec3(27.7f, 0.0f, 32.0f), -PI * 0.5f, rgb(226, 110, 160));
    for (size_t i = 0; i < m_rides.size(); ++i) addBoardingPoint(m_rides[i]);

    // ---- entrance gate ----
    {
        Door* left = &m_gateLeft;
        Door* right = &m_gateRight;
        Interactable gate;
        gate.name = "ENTRANCE GATE";
        gate.position = vec3(0.0f, 0.0f, 46.0f);
        gate.radius = 6.5f;
        gate.prompt = [left]() {
            return std::string(left->isOpen() ? "ENTRANCE GATE\nPress E to close the gate"
                                              : "ENTRANCE GATE\nPress E to open the gate");
        };
        gate.onPrimary = [left, right, ctx]() {
            bool open = !left->isOpen();
            left->setOpen(open);
            right->setOpen(open);
            ctx->player.notify(open ? "Welcome to the AMUSEMENT PARK!" : "Gate closing", 2.5f);
        };
        m_interactions.add(gate);
    }

    // ---- check-in booths at the entrance: top up credits ----
    for (int side = -1; side <= 1; side += 2) {
        vec3 pos(side * 10.5f, 0.0f, 50.5f);
        vec3 front = Props::ticketBooth(m_static.at(pos), pos, 0.0f, rgb(200, 40, 50), "CHECK-IN", format("+%d CREDITS", (int)cfg.topUpAmount));
        m_collision.addBoxCentered(pos, 3.0f, 3.0f, 3.5f);
        Interactable it;
        it.name = "CHECK-IN";
        it.position = front;
        it.radius = 2.8f;
        it.prompt = [ctx]() {
            return format("PARK CHECK-IN\nBalance: %d credits\nPress E to top up +%d credits",
                          ctx->player.balance, (int)cfg.topUpAmount);
        };
        it.onPrimary = [ctx]() {
            ctx->player.balance += (int)cfg.topUpAmount;
            ++ctx->player.chimes;
            ctx->player.notify(format("Credits added! Balance: %d", ctx->player.balance), 2.5f);
        };
        m_interactions.add(it);
    }

    // ---- popcorn counter ----
    {
        Interactable it;
        it.name = "POPCORN";
        it.position = popcornShopPosition();
        it.radius = 2.8f;
        it.prompt = []() {
            return format("POPCORN SHOP\nE: popcorn (%d credits)   X: soda (%d credits)   F: talk", (int)cfg.pricePopcorn, (int)cfg.priceSoda);
        };
        it.onSecondary = [ctx]() { if (ctx->talkToSeller) ctx->talkToSeller(); };
        it.onPrimary = [ctx]() { if (ctx->buySnack) ctx->buySnack(false); };
        it.onExtra = [ctx]() {
            if (ctx->buySnack) ctx->buySnack(true);
        };
        m_interactions.add(it);
    }

    // ---- can toss ----
    {
        const CanToss* game = &m_canToss;
        Interactable it;
        it.name = "CAN TOSS";
        it.position = m_canToss.counter();
        it.radius = 2.6f;
        it.prompt = [game]() {
            return format("CAN TOSS\nThrow %d cans off the table with %d balls and win a teddy bear!\nPress E to play: %d credits",
                          (int)CanToss::CANS, (int)CanToss::BALLS, (int)cfg.priceCanToss);
        };
        it.onPrimary = [ctx]() { if (ctx->playCanToss) ctx->playCanToss(); };
        m_interactions.add(it);
    }

    // ---- balloon stand ----
    {
        Balloons* stand = &m_balloons;
        Interactable it;
        it.name = "BALLOONS";
        it.position = m_balloons.counter();
        it.radius = 2.4f;
        it.prompt = [stand]() {
            return format("BALLOONS\nColour: %s   (LEFT / RIGHT to choose)\nPress E to buy: %d credits%s", Balloons::colorName(stand->chosen), (int)cfg.priceBalloon,
                          stand->held() ? "   B: let your balloon fly" : "");
        };
        it.onPrimary = [stand, ctx]() {
            const int price = (int)cfg.priceBalloon;
            if (ctx->player.balance < price) { ctx->player.notify("Not enough credits!", 2.5f); return; }
            ctx->player.balance -= price;
            ++ctx->player.chimes;
            stand->give(stand->chosen, stand->counter() + vec3(0.0f, 1.2f, 0.0f));
            ctx->player.notify(format("A %s balloon! Press B to let it fly", Balloons::colorName(stand->chosen)), 3.5f);
        };
        it.onCycle = [stand](int dir) { stand->chosen = (stand->chosen + dir + Balloons::COLORS) % Balloons::COLORS; };
        m_interactions.add(it);
    }

    // ---- shading demo ----
    {
        Interactable it;
        it.name = "SHADING DEMO";
        it.position = DEMO_CENTER;
        it.radius = 7.0f;
        bool* orbit = &m_demoOrbit;
        it.prompt = [orbit]() {
            return std::string("SHADING DEMO  (low-polygon spheres + coarse floor)\n"
                               "1 = Gouraud (per-vertex)   2 = Phong (per-pixel)\n") +
                   (*orbit ? "Press E to freeze the orbiting light" : "Press E to let the light orbit");
        };
        it.onPrimary = [orbit]() { *orbit = !*orbit; };
        m_interactions.add(it);
    }
}
