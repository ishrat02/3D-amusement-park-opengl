#include "app/Application.h"
#include <cstdio>
#include "core/Config.h"
#include "core/FileUtil.h"
#include "gfx/GL.h"
#include "rides/ChairSwing.h"
#include "rides/FerrisWheel.h"
#include "rides/PirateShip.h"
#include "rides/RollerCoaster.h"
#include "rides/TrainRide.h"

// ================================================================== setup ===

bool Application::init() {
    loadConfig(resolveAssetPath("config.ini"));
    if (!m_platform.create((int)cfg.windowWidth, (int)cfg.windowHeight,
                           "Amusement Park - Computer Graphics Project", cfg.vsync > 0.5f, (int)cfg.msaaSamples))
        return false;
    // config.ini is searched again now that the executable directory is known
    loadConfig(resolveAssetPath("config.ini"));
    m_ctx.player.balance = (int)cfg.startBalance;

    glEnable(GL_MULTISAMPLE);
    if (!m_renderer.init()) {
        std::printf("[app] renderer initialisation failed - are the shader files next to the program?\n");
        return false;
    }
    m_post.loadShaders();                 // optional: the program also runs without it
    if (!m_text.init()) return false;

    m_ctx.boardRide = [this](Ride* ride, int seat) { boardRide(ride, seat); };
    m_ctx.talkToSeller = [this]() { talkTo(m_park->crowd().seller()); };
    m_ctx.sitDown = [this](const mat4& eye) { sitDown(eye); };
    createPark();
    if (cfg.soundVolume > 0.0f) m_audio.start();

    m_camera.fovDegrees = cfg.fov;
    m_platform.setMouseCaptured(true);
    m_ctx.player.notify("Welcome! Walk to the gate and press E to open it.", 6.0f);
    return true;
}

void Application::createPark() {
    m_park.reset();                       // free the old GPU meshes first
    m_park.reset(new Park(m_ctx));
    m_feet = m_park->playerStart();
    m_yaw = m_park->playerStartYaw();
    m_pitch = 4.0f;
    m_talk.forgetEverybody();
    m_personInView = -1;
    m_mode = CameraMode::Walk;
    m_ride = nullptr;
    m_ctx.playerIsRiding = false;
    m_ctx.playerRide = nullptr;
}

void Application::reloadAll() {
    std::printf("[app] reloading config.ini, shaders and park...\n");
    if (m_mode == CameraMode::Ride) leaveRide();
    vec3 feet = m_feet;
    float yaw = m_yaw, pitch = m_pitch;
    loadConfig(resolveAssetPath("config.ini"));
    m_renderer.reloadShaders();
    m_post.loadShaders();
    m_renderer.recreateShadowMap();
    createPark();
    m_feet = feet; m_yaw = yaw; m_pitch = pitch;   // stay where we were
    m_camera.fovDegrees = cfg.fov;
    if (cfg.soundVolume > 0.0f) m_audio.start(); else m_audio.stop();
    m_ctx.player.notify("config.ini + shaders reloaded, park rebuilt", 3.0f);
}

void Application::shutdown() {
    m_audio.stop();
    m_park.reset();
    m_platform.destroy();
}

// ============================================================== main loop ===

int Application::run() {
    if (!init()) {
        std::printf("Initialisation failed. Press Enter to exit.\n");
        std::getchar();
        return 1;
    }
    double last = m_platform.timeSeconds();
    float fpsTimer = 0.0f;
    int fpsFrames = 0;

    while (!m_quit && m_platform.pollEvents()) {
        double now = m_platform.timeSeconds();
        float dt = (float)(now - last);
        last = now;
        if (dt > 0.05f) dt = 0.05f;        // avoid huge steps after a hitch
        fpsTimer += dt;
        ++fpsFrames;
        if (fpsTimer >= 0.5f) {
            m_fps = fpsFrames / fpsTimer;
            m_frameMs = 1000.0f * fpsTimer / fpsFrames;
            fpsTimer = 0.0f;
            fpsFrames = 0;
        }

        handleGlobalKeys();
        if (m_quit) break;

        if (!m_paused) {
            m_time += dt;
            if (m_rayTracing) {
                m_rayTracer.update(m_platform, dt);
            } else {
                m_dayNight.update(dt);
                vec3 playerPos = (m_mode == CameraMode::Ride) ? m_camera.position : m_feet;
                m_ctx.playerEye = m_camera.position;
                updateConversation(dt);
                m_park->update(dt, playerPos);           // rides animate first ...
                if (m_mode == CameraMode::Ride) updateRideCamera();   // ... then the camera follows
                else if (m_mode == CameraMode::Sit) updateSitting(dt);
                else updateWalkOrFly(dt);
                handleInteractionKeys();
            }
            if (m_ctx.player.messageTimer > 0.0f) m_ctx.player.messageTimer -= dt;
        }
        updateSound(dt);
        render();
        m_platform.swapBuffers();
    }
    shutdown();
    return 0;
}

void Application::setPaused(bool paused) {
    m_paused = paused;
    m_platform.setMouseCaptured(!paused);
}

void Application::handleGlobalKeys() {
    Platform& in = m_platform;

    // pause when the window loses focus
    if (m_hadFocus && !in.hasFocus() && !m_paused) setPaused(true);
    m_hadFocus = in.hasFocus();

    // ESC first leaves the text field, then the conversation, then opens the menu
    if (in.keyPressed(Key::Escape)) {
        if (m_paused || !m_talk.active()) setPaused(!m_paused);
        else if (m_typing) m_typing = false;
        else m_talk.end();
    }
    if (m_paused) {
        if (in.leftClicked()) setPaused(false);
        if (in.keyPressed('X')) m_quit = true;
        return;
    }
    if (in.leftClicked() && !in.isMouseCaptured()) in.setMouseCaptured(true);

    if (in.keyPressed(Key::F11)) in.toggleFullscreen();
    if (m_typing) return;                                             // letters belong to the question
    if (in.keyPressed(Key::F1)) m_showDebug = !m_showDebug;
    if (in.keyPressed('H')) m_showHelp = !m_showHelp;
    if (in.keyPressed('M')) {
        m_muted = !m_muted;
        m_ctx.player.notify(m_muted ? "Sound off" : "Sound on", 1.5f);
    }
    if (in.keyPressed('R')) {
        m_rayTracing = !m_rayTracing;
        m_ctx.player.notify(m_rayTracing ? "Ray tracing demo" : "Back to the park", 2.0f);
    }
    if (m_rayTracing) {
        if (in.keyPressed('B')) m_rayTracer.cycleBounces();
        if (in.keyPressed('T')) m_rayTracer.toggleShadows();
        return;
    }

    // ---- shading model switch (Gouraud <-> Phong) ----
    if (in.keyPressed('1') && !m_talk.active()) {
        m_renderer.shadingMode = ShadingMode::Gouraud;
        m_ctx.player.notify("GOURAUD shading: lighting per VERTEX, colour interpolated", 3.0f);
    }
    if (in.keyPressed('2') && !m_talk.active()) {
        m_renderer.shadingMode = ShadingMode::Phong;
        m_ctx.player.notify("PHONG shading: normal interpolated, lighting per PIXEL", 3.0f);
    }
    // ---- day / night ----
    if (in.keyPressed('N')) {
        m_dayNight.toggle();
        m_ctx.player.notify(m_dayNight.isNight() ? "Night: street lights and ride lights on" : "Day", 2.5f);
    }
    // ---- alternate camera (free fly) ----
    if (in.keyPressed('C') && !m_talk.active() && (m_mode == CameraMode::Walk || m_mode == CameraMode::Fly)) {
        if (m_mode == CameraMode::Walk) {
            m_mode = CameraMode::Fly;
            m_ctx.player.notify("Free-fly camera (SPACE up, CTRL down)", 2.5f);
        } else {
            m_mode = CameraMode::Walk;
            m_feet = vec3(m_camera.position.x, 0.0f, m_camera.position.z);
            m_feet = m_park->collision().resolve(m_feet, cfg.playerRadius, 0.0f);
            m_feet.y = m_park->collision().groundHeight(m_feet.x, m_feet.z);
            m_ctx.player.notify("Walking camera", 2.0f);
        }
    }
    // ---- field of view (perspective projection parameter) ----
    if (in.scrollDelta() != 0.0f)
        m_camera.fovDegrees = clampf(m_camera.fovDegrees - in.scrollDelta() * 4.0f, 25.0f, 110.0f);
    if (in.keyPressed(Key::F5)) reloadAll();
}

// ======================================================== camera control ===

void Application::updateWalkOrFly(float dt) {
    Platform& in = m_platform;
    m_yaw += in.mouseDeltaX() * cfg.mouseSensitivity;
    m_pitch = clampf(m_pitch - in.mouseDeltaY() * cfg.mouseSensitivity, -89.0f, 89.0f);
    if (m_faceTimer > 0.0f && m_talk.active()) {                      // look at the person
        m_faceTimer -= dt;
        vec3 d = m_park->crowd().facePosition(m_talk.person()) - m_camera.position;
        float yaw = degrees(std::atan2(d.z, d.x)), pitch = degrees(std::atan2(d.y - 0.06f, maxf(0.2f, std::sqrt(d.x * d.x + d.z * d.z))));
        float follow = 1.0f - std::exp(-6.0f * dt);
        m_yaw += (wrapf(yaw - m_yaw + 180.0f, 360.0f) - 180.0f) * follow;
        m_pitch += (pitch - m_pitch) * follow;
    }
    vec3 look = Camera::directionFromYawPitch(m_yaw, m_pitch);

    float forwardInput = (in.keyDown('W') ? 1.0f : 0.0f) - (in.keyDown('S') ? 1.0f : 0.0f);
    float strafeInput = (in.keyDown('D') ? 1.0f : 0.0f) - (in.keyDown('A') ? 1.0f : 0.0f);
    if (m_typing) forwardInput = strafeInput = 0.0f;
    bool sprint = in.keyDown(Key::Shift);

    if (m_mode == CameraMode::Fly) {
        vec3 right = normalize(cross(look, vec3(0, 1, 0)));
        float upInput = (in.keyDown(Key::Space) ? 1.0f : 0.0f) - (in.keyDown(Key::Control) ? 1.0f : 0.0f);
        vec3 move = look * forwardInput + right * strafeInput + vec3(0, 1, 0) * upInput;
        if (length(move) > 0.0f) move = normalize(move);
        float speed = cfg.flySpeed * (sprint ? cfg.sprintMultiplier : 1.0f);
        m_camera.position += move * speed * dt;
        m_camera.position.y = maxf(m_camera.position.y, 0.3f);
    } else {
        // walking: move on the ground plane, then resolve collisions
        vec3 flatForward = normalize(vec3(look.x, 0.0f, look.z));
        vec3 right = vec3(-flatForward.z, 0.0f, flatForward.x);
        vec3 move = flatForward * forwardInput + right * strafeInput;
        if (length(move) > 0.0f) move = normalize(move);
        float speed = cfg.cameraSpeed * (sprint ? cfg.sprintMultiplier : 1.0f);
        vec3 before = m_feet;
        vec3 target = m_park->crowd().resolvePlayer(m_feet + move * speed * dt, cfg.playerRadius);
        m_feet = m_park->collision().resolve(target, cfg.playerRadius, m_feet.y);
        float ground = m_park->collision().groundHeight(m_feet.x, m_feet.z);
        m_feet.y = expApproach(m_feet.y, ground, 14.0f, dt);   // smooth steps onto platforms

        // Head movement follows the distance really walked: once down and up per step,
        // once left and right per two steps.
        float moved = minf(horizontalDistance(before, m_feet), 0.6f);
        float walkSpeed = dt > 0.0f ? moved / dt : 0.0f;
        m_walkAmount = expApproach(m_walkAmount, clampf(walkSpeed / 3.0f, 0.0f, 1.0f), 10.0f, dt);
        float previousStride = m_stride;
        m_stride += moved / (0.80f + 0.24f * minf(walkSpeed, 9.0f));      // faster = longer steps
        if (std::floor(m_stride) != std::floor(previousStride) && m_walkAmount > 0.25f) ++m_sound.steps;
        if (m_stride > 1000.0f) m_stride -= 1000.0f;
        float bob = 0.026f * cfg.cameraBob * m_walkAmount;
        m_camera.position = m_feet + vec3(0.0f, cfg.playerEyeHeight - bob * std::cos(TWO_PI * m_stride), 0.0f)
                          + right * (0.6f * bob * std::sin(PI * m_stride));
    }
    m_camera.forward = look;
    m_camera.up = vec3(0.0f, 1.0f, 0.0f);
}

// The camera inherits the seat's full transformation (position + orientation).
void Application::updateRideCamera() {
    if (!m_ride) return;
    m_ctx.playerRide = m_ride;
    m_ctx.playerSeat = m_seat;
    Platform& in = m_platform;
    m_rideYaw = clampf(m_rideYaw + in.mouseDeltaX() * cfg.mouseSensitivity, -160.0f, 160.0f);
    m_ridePitch = clampf(m_ridePitch - in.mouseDeltaY() * cfg.mouseSensitivity, -80.0f, 80.0f);

    mat4 seat = m_ride->seatMatrix(m_seat);          // world matrix of the passenger's head
    float y = radians(m_rideYaw), p = radians(m_ridePitch);
    vec3 localDir(std::sin(y) * std::cos(p), std::sin(p), -std::cos(y) * std::cos(p));
    // vibration of the wheels on the rails
    float shake = 0.0f;
    if (m_ride == m_park->rollerCoaster()) shake = minf(m_ride->speedValue() / 70.0f, 1.3f);
    else if (m_ride == m_park->train()) shake = 0.35f * minf(m_ride->speedValue() / 20.0f, 1.0f);
    shake *= shake * cfg.cameraBob;
    float t = m_time;
    localDir += vec3(std::sin(t * 61.0f) + std::sin(t * 37.0f + 1.0f), std::sin(t * 53.0f + 2.0f) + std::sin(t * 71.0f), 0.0f) * (0.0022f * shake);
    m_camera.position = seat.translation() + vec3(0.0f, 0.005f * shake * std::sin(t * 83.0f), 0.0f);
    m_camera.forward = normalize(transformVector(seat, localDir));
    m_camera.up = normalize(transformVector(seat, vec3(0.0f, 1.0f, 0.0f)));
}

void Application::boardRide(Ride* ride, int seat) {
    if (!ride) return;
    m_modeBeforeRide = m_mode == CameraMode::Ride ? CameraMode::Walk : m_mode;
    m_mode = CameraMode::Ride;
    m_ride = ride;
    m_seat = seat;
    m_rideYaw = 0.0f;
    m_ridePitch = 0.0f;
    m_ctx.playerIsRiding = true;
    if (FerrisWheel* f = dynamic_cast<FerrisWheel*>(ride)) {
        f->selectedCabin = seat;
        f->riddenCabin = seat;
    }
    if (ride->state() == RideState::Stopped) ride->requestStart();
    m_ctx.player.notify("Enjoy the " + ride->name() + "!  (Q = leave the ride)", 3.5f);
    updateRideCamera();
}

void Application::leaveRide() {
    if (!m_ride) return;
    if (FerrisWheel* f = dynamic_cast<FerrisWheel*>(m_ride)) f->riddenCabin = -1;
    m_feet = m_ride->exitPoint;
    m_feet = m_park->collision().resolve(m_feet, cfg.playerRadius, 0.0f);
    m_feet.y = m_park->collision().groundHeight(m_feet.x, m_feet.z);
    // keep looking in the same direction
    vec3 f = m_camera.forward;
    m_yaw = degrees(std::atan2(f.z, f.x));
    m_pitch = 0.0f;
    m_ride = nullptr;
    m_mode = CameraMode::Walk;
    m_ctx.playerIsRiding = false;
    m_ctx.playerRide = nullptr;
    m_camera.position = m_feet + vec3(0.0f, cfg.playerEyeHeight, 0.0f);
    m_camera.up = vec3(0, 1, 0);
}

void Application::sitDown(const mat4& eye) {
    m_benchEye = eye;
    m_standEye = m_camera.position;
    m_standYaw = m_yaw;
    m_standPitch = m_pitch;
    m_rideYaw = m_ridePitch = 0.0f;
    m_seated = 0.0f;
    m_gettingUp = false;
    m_mode = CameraMode::Sit;
    // the feet rest in front of the bench, where the player stands up again
    m_feet = transformPoint(eye, vec3(0.0f, 0.0f, -1.15f));
    m_feet.y = m_park->collision().groundHeight(m_feet.x, m_feet.z);
    m_feet = m_park->collision().resolve(m_feet, cfg.playerRadius, m_feet.y);
    m_walkAmount = 0.0f;
}

void Application::standUp() {
    if (m_gettingUp) return;
    m_gettingUp = true;
    m_feet.y = m_park->collision().groundHeight(m_feet.x, m_feet.z);
    m_standEye = m_feet + vec3(0.0f, cfg.playerEyeHeight, 0.0f);
    // keep the direction of view
    vec3 bench = transformVector(m_benchEye, vec3(0.0f, 0.0f, -1.0f));
    m_standYaw = degrees(std::atan2(bench.z, bench.x)) + m_rideYaw;
    m_standPitch = m_ridePitch;
}

void Application::updateSitting(float dt) {
    Platform& in = m_platform;
    const float DURATION = 0.9f;
    m_seated = clampf(m_seated + (m_gettingUp ? -dt : dt) / DURATION, 0.0f, 1.0f);
    m_rideYaw = clampf(m_rideYaw + in.mouseDeltaX() * cfg.mouseSensitivity, -125.0f, 125.0f);
    m_ridePitch = clampf(m_ridePitch - in.mouseDeltaY() * cfg.mouseSensitivity, -75.0f, 80.0f);

    const vec3 bench = transformVector(m_benchEye, vec3(0.0f, 0.0f, -1.0f));
    const float seatYaw = degrees(std::atan2(bench.z, bench.x)) + m_rideYaw;
    // Forwards or backwards first, then down: nobody sinks straight into the seat.
    const float level = smoothstep01(m_seated), height = smoothstep01(clampf(m_seated * 1.35f - 0.35f, 0.0f, 1.0f));
    vec3 seat = m_benchEye.translation() + vec3(0.0f, 0.004f * std::sin(1.4f * m_time), 0.0f);      // breathing
    m_camera.position = mix(m_standEye, seat, level);
    m_camera.position.y = lerpf(m_standEye.y, seat.y, height);
    float turn = wrapf(seatYaw - m_standYaw + 180.0f, 360.0f) - 180.0f;      // the shorter way round
    m_yaw = m_standYaw + turn * level;
    m_pitch = lerpf(m_standPitch, m_ridePitch, level);
    m_camera.forward = Camera::directionFromYawPitch(m_yaw, m_pitch);
    m_camera.up = vec3(0.0f, 1.0f, 0.0f);
    if (m_gettingUp && m_seated <= 0.0f) m_mode = CameraMode::Walk;
}

// ========================================================= conversations ===

ParkKnowledge Application::parkKnowledge() const {
    ParkKnowledge k;
    k.rides = m_park->rides();
    k.popcornShop = m_park->popcornShopPosition();
    k.entrance = vec3(0.0f, 0.0f, 46.0f);
    k.checkIn = vec3(10.5f, 0.0f, 48.5f);
    k.fountain = m_park->fountainPosition();
    k.popcornPrice = (int)cfg.pricePopcorn;
    k.credits = m_ctx.player.balance;
    k.ticketsOwned = m_ctx.player.totalTickets();
    k.night = m_dayNight.isNight();
    k.playerPos = m_feet;
    k.playerView = m_camera.forward;
    return k;
}

void Application::talkTo(int person) {
    if (person < 0) return;
    m_talk.begin(m_park->crowd().visitor(person), parkKnowledge());
    m_faceTimer = 0.9f;
    m_typing = false;
}

void Application::updateConversation(float dt) {
    if (m_talk.active()) {
        m_talk.update(dt, parkKnowledge());
        // walking away is a way to say goodbye, too
        if (distance(m_park->crowd().facePosition(m_talk.person()), m_camera.position) > 4.2f) m_talk.end();
    }
    if (!m_talk.active()) m_typing = false;
    m_park->crowd().setSpeech(m_talk.speech());
}

void Application::handleTalkKeys() {
    Platform& in = m_platform;
    if (m_typing) {
        const std::string& typed = in.typedText();
        for (size_t i = 0; i < typed.size(); ++i) {
            if (typed[i] == 8) { if (!m_question.empty()) m_question.erase(m_question.size() - 1); }
            else if (m_question.size() < 90) m_question += typed[i];
        }
        if (in.keyPressed(Key::Enter)) {
            m_typing = false;
            m_talk.ask(m_question);
        }
        return;
    }
    // Everything works while the visitor is still speaking, too.
    if (in.keyPressed('Q')) { m_talk.end(); return; }
    if (in.keyPressed('T')) { m_typing = true; m_question.clear(); m_talk.interrupt(); return; }
    if (in.keyPressed(Key::Up)) m_talk.moveSelection(-1);
    if (in.keyPressed(Key::Down)) m_talk.moveSelection(1);
    if (in.keyPressed('E') || in.keyPressed(Key::Enter)) { m_talk.confirm(); return; }
    for (int i = 0; i < 4; ++i)
        if (in.keyPressed('1' + i)) { m_talk.choose(i); return; }
}

void Application::handleInteractionKeys() {
    Platform& in = m_platform;
    InteractionSystem& interactions = m_park->interactions();
    m_personInView = -1;
    if (m_talk.active()) { handleTalkKeys(); return; }

    if (m_mode == CameraMode::Ride) {
        if (in.keyPressed('Q')) { leaveRide(); return; }
        if (in.keyPressed('F') && m_ride) m_ride->toggle();
        FerrisWheel* ferris = dynamic_cast<FerrisWheel*>(m_ride);
        if (ferris && (in.keyPressed(Key::Left) || in.keyPressed(Key::Right))) {
            // switch to the perspective of another cabin while riding
            int dir = in.keyPressed(Key::Right) ? 1 : -1;
            ferris->selectCabin(dir);
            m_seat = ferris->selectedCabin;
            ferris->riddenCabin = m_seat;
        }
        return;
    }

    if (m_mode == CameraMode::Sit) {
        bool walks = in.keyPressed('W') || in.keyPressed('A') || in.keyPressed('S') || in.keyPressed('D');
        if (m_seated >= 1.0f && !m_gettingUp) m_personInView = m_park->crowd().personInView(m_camera.position, m_camera.forward, 2.6f);
        if (m_personInView >= 0 && in.keyPressed('E')) { talkTo(m_personInView); return; }
        if (m_seated >= 1.0f && (walks || in.keyPressed('E') || in.keyPressed('Q') || in.keyPressed(Key::Space))) standUp();
        return;
    }

    vec3 probe = (m_mode == CameraMode::Fly) ? vec3(m_camera.position.x, 0.0f, m_camera.position.z) : m_feet;
    interactions.update(probe, m_camera.forward);
    if (m_mode == CameraMode::Walk) m_personInView = m_park->crowd().personInView(m_camera.position, m_camera.forward, 2.6f);
    if (in.keyPressed('E')) {
        if (m_personInView >= 0) { talkTo(m_personInView); return; }
        interactions.primary();
    }
    if (in.keyPressed('F')) interactions.secondary();
    if (in.keyPressed(Key::Left)) interactions.cycle(-1);
    if (in.keyPressed(Key::Right)) interactions.cycle(1);
}

// ================================================================== sound ===

// Describes for the synthesiser what the player hears at the current position.
void Application::updateSound(float dt) {
    SoundScene& s = m_sound;
    const vec3 ear = m_camera.position;
    const vec3 right = normalize(cross(m_camera.forward, m_camera.up));
    bool silent = m_paused || m_muted || m_rayTracing;
    s.master = silent ? 0.0f : clampf(cfg.soundVolume, 0.0f, 2.0f);

    // Volume falls with the square of the distance beyond 'reference' metres and
    // reaches zero at 'range'; the direction decides between left and right.
    auto hear = [&](const vec3& source, float reference, float range, float volume) {
        vec3 d = source - ear;
        float distance = length(d);
        float x = distance / reference, fade = clampf(1.0f - distance / range, 0.0f, 1.0f);
        volume *= fade / (1.0f + x * x);
        float side = distance > 0.01f ? dot(d, right) / distance * minf(distance / 3.0f, 1.0f) : 0.0f;
        Ears e;
        e.left = volume * std::sqrt(0.5f * (1.0f - 0.8f * side));
        e.right = volume * std::sqrt(0.5f * (1.0f + 0.8f * side));
        return e;
    };

    float night = m_dayNight.nightFactor();
    s.birds = 1.0f - night;
    s.crickets = night;
    s.wind = minf(cfg.wind, 2.0f) * clampf(0.55f + 0.04f * ear.y, 0.0f, 1.6f);
    s.fountain = hear(m_park->fountainPosition() + vec3(0.0f, 1.0f, 0.0f), 4.0f, 35.0f, 1.0f);

    // rides (speedValue of coaster and train is in km/h)
    const RollerCoaster* coaster = m_park->rollerCoaster();
    s.coasterSpeed = coaster->speedValue() / 3.6f;
    s.coasterClimbs = coaster->isClimbing();
    s.coaster = hear(coaster->seatMatrix(0).translation(), 14.0f, 140.0f, coaster->state() == RideState::Stopped ? 0.0f : 1.0f);

    const TrainRide* train = m_park->train();
    s.trainSpeed = train->speedValue() / 3.6f;
    s.train = hear(train->seatMatrix(0).translation(), 10.0f, 110.0f, 1.0f);
    bool stopped = train->state() == RideState::Stopped;
    if (m_trainWasStopped && !stopped) ++s.whistles;
    m_trainWasStopped = stopped;

    const PirateShip* ship = m_park->pirateShip();
    float swing = std::fabs(ship->angularSpeed());
    s.pirate = hear(ship->seatMatrix(0).translation(), 9.0f, 60.0f, minf(swing * swing, 1.5f));

    // air rushing past the ears on a ride
    float speed = dt > 0.0f ? length(ear - m_lastEar) / dt : 0.0f;
    m_lastEar = ear;
    float rush = m_mode == CameraMode::Ride ? clampf(speed / 20.0f, 0.0f, 1.3f) : 0.0f;
    s.rush = rush * rush;

    s.stepOnStone = m_park->isPaved(m_feet.x, m_feet.z);
    s.chimes = m_ctx.player.chimes;
    m_audio.setScene(s);
}

// ============================================================== rendering ===

void Application::render() {
    int w = m_platform.width(), h = m_platform.height();
    if (w <= 0 || h <= 0) return;

    if (m_rayTracing) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, w, h);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        m_rayTracer.render(m_renderer.rayTraceShader(), m_renderer.emptyVAO(), w, h);
    } else {
        // ---- camera / projection parameters ----
        m_camera.aspect = (float)w / (float)h;
        m_camera.nearPlane = cfg.nearPlane;
        m_camera.farPlane = cfg.farPlane;

        // ---- lights for this frame ----
        m_dayNight.apply(m_lighting);
        float night = m_dayNight.nightFactor();
        m_park->collectLights(m_allPointLights, m_allSpotLights, night);
        selectPointLights(m_allPointLights, m_camera.position, m_lighting.pointLights);
        selectSpotLights(m_allSpotLights, m_camera.position, m_lighting.spotLights);
        m_lighting.totalPointLights = (int)m_allPointLights.size();
        m_lighting.lightSpace = ShadowMap::computeLightSpace(m_lighting.sunDirection, vec3(0.0f, 0.0f, -5.0f), cfg.shadowArea);

        m_renderer.time = m_time;

        // ---- pass 1: shadow map (depth from the sun) ----
        m_renderer.beginShadowPass(m_lighting.lightSpace);
        m_park->draw(m_renderer);
        m_renderer.endShadowPass(w, h);

        // ---- pass 2: sky + lit scene from the camera ----
        m_renderer.resetStats();
        m_post.begin(w, h);                        // off-screen when post-processing is enabled
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        mat4 view = m_camera.viewMatrix();          // V
        mat4 projection = m_camera.projectionMatrix(); // P
        m_renderer.drawSky(view, projection, m_camera.position, m_lighting);
        m_renderer.beginScenePass(view, projection, m_camera.position, m_lighting);
        m_park->draw(m_renderer);
        m_renderer.endScenePass();

        // ---- pass 3: ambient occlusion and glow (post-processing) ----
        m_post.end(m_renderer.emptyVAO(), projection, m_camera.nearPlane, m_camera.farPlane, night);
        m_lastDrawCalls = m_renderer.drawCalls;
        m_lastCulled = m_renderer.culledObjects;
        m_lastTriangles = m_renderer.trianglesDrawn;
    }

    // ---- pass 4: HUD ----
    HudInfo info;
    fillHud(info);
    m_text.begin(w, h);
    m_hud.draw(m_text, info);
    m_text.end();
}

void Application::fillHud(HudInfo& in) const {
    char buf[256];
    in.screenWidth = m_platform.width();
    in.screenHeight = m_platform.height();
    in.showHelp = m_showHelp;
    in.showDebug = m_showDebug;
    in.paused = m_paused;
    in.rayTracing = m_rayTracing;
    in.shadingMode = m_renderer.shadingModeName();
    in.lightingMode = m_dayNight.isNight() ? "NIGHT" : "DAY";
    in.cameraMode = m_mode == CameraMode::Walk ? "WALK" : (m_mode == CameraMode::Fly ? "FREE FLY" : (m_mode == CameraMode::Sit ? "SITTING" : "RIDE"));
    in.balance = m_ctx.player.balance;
    in.tickets = m_ctx.player.totalTickets();
    in.message = m_ctx.player.message;
    in.messageAlpha = clampf(m_ctx.player.messageTimer, 0.0f, 1.0f);
    std::snprintf(buf, sizeof(buf), "%d (%s)", m_rayTracer.bounces(), m_rayTracer.shadows() ? "shadows on" : "shadows off");
    in.rayTraceInfo = buf;

    // ---- prompt ----
    const Interactable* focus = m_park->interactions().focus();
    if (m_mode == CameraMode::Ride && m_ride) {
        in.prompt = "Riding the " + m_ride->name() + "\nMouse: look around   F: start / stop   Q: leave the ride";
        if (dynamic_cast<FerrisWheel*>(m_ride)) {
            std::snprintf(buf, sizeof(buf), "\nCabin #%d   LEFT / RIGHT: switch to another cabin", m_seat + 1);
            in.prompt += buf;
        }
    } else if (m_talk.active()) {
        in.talking = true;
        in.speaker = m_talk.name();
        in.speech = m_talk.text();
        in.visibleLetters = m_talk.visibleLetters();
        in.speechFinished = !m_talk.speaking();
        in.playerLine = m_talk.playerLine();
        in.typing = m_typing;
        in.question = m_question;
        in.cursorVisible = std::fmod(m_time, 1.0f) < 0.6f;
        in.replies = m_talk.replies();
        in.selectedReply = m_talk.selected();
    } else if (m_personInView >= 0) {
        const Visitor who = m_park->crowd().visitor(m_personInView);
        std::string name = m_talk.hasMet(who.id) ? Conversation::nameOf(who) : (who.child ? "CHILD" : "VISITOR");
        in.prompt = name + "\nPress E to talk";
        if (m_mode == CameraMode::Sit) in.prompt += "   Q: stand up";
    } else if (m_mode == CameraMode::Sit) {
        if (m_seated >= 1.0f) in.prompt = "Sitting on the bench\nMouse: look around   E: stand up";
    } else if (focus && focus->prompt) {
        in.prompt = focus->prompt();
    }

    // ---- ride info: the ride being ridden, else the closest ride ----
    Ride* ride = m_ride ? m_ride : m_park->nearestRide(m_mode == CameraMode::Fly ? m_camera.position : m_feet, 32.0f);
    if (focus && focus->ride && !m_ride) ride = focus->ride;
    if (ride) {
        in.hasRide = true;
        in.rideName = ride->name();
        in.rideState = rideStateName(ride->state());
        std::snprintf(buf, sizeof(buf), "%.1f %s", ride->speedValue(), ride->speedUnit());
        in.rideSpeed = buf;
        if (const RollerCoaster* c = dynamic_cast<const RollerCoaster*>(ride)) {
            in.rideExtra = std::string("Phase : ") + c->phaseName();
        } else if (const PirateShip* p = dynamic_cast<const PirateShip*>(ride)) {
            std::snprintf(buf, sizeof(buf), "Amplitude : %.0f deg", p->amplitudeDegrees());
            in.rideExtra = buf;
        } else if (const ChairSwing* s = dynamic_cast<const ChairSwing*>(ride)) {
            std::snprintf(buf, sizeof(buf), "Swing-out : %.0f deg", s->swingAngleDegrees());
            in.rideExtra = buf;
        } else if (const FerrisWheel* f = dynamic_cast<const FerrisWheel*>(ride)) {
            std::snprintf(buf, sizeof(buf), "Selected cabin : #%d", f->selectedCabin + 1);
            in.rideExtra = buf;
        } else if (const TrainRide* t = dynamic_cast<const TrainRide*>(ride)) {
            std::snprintf(buf, sizeof(buf), "Laps left : %d", t->lapsRemaining());
            in.rideExtra = buf;
        }
    }

    // ---- debug ----
    in.fps = m_fps;
    in.frameMs = m_frameMs;
    in.cameraPos = m_camera.position;
    in.yaw = m_mode == CameraMode::Ride ? m_rideYaw : m_yaw;
    in.pitch = m_mode == CameraMode::Ride ? m_ridePitch : m_pitch;
    in.fov = m_camera.fovDegrees;
    in.nearPlane = m_camera.nearPlane;
    in.farPlane = m_camera.farPlane;
    in.drawCalls = m_lastDrawCalls;
    in.culledCells = m_lastCulled;
    in.triangles = m_lastTriangles;
    in.staticVertices = m_park->staticVertexCount();
    in.pointLights = (int)m_lighting.pointLights.size();
    in.totalPointLights = m_lighting.totalPointLights;
    in.spotLights = (int)m_lighting.spotLights.size();
    if (m_mode == CameraMode::Ride && m_ride) {
        std::snprintf(buf, sizeof(buf), "%s seat %d", m_ride->name().c_str(), m_seat + 1);
        in.selectedObject = buf;
    } else if (focus) {
        in.selectedObject = focus->name;
    }
}
