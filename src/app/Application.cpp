#include "app/Application.h"
#include <cstdio>
#include "core/Config.h"
#include "core/FileUtil.h"
#include "gfx/GL.h"
#include "park/Teddy.h"
#include "rides/BumperCars.h"
#include "rides/ChairSwing.h"
#include "rides/DropTower.h"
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
    m_seasons.set((Season)(((int)cfg.season % 4 + 4) % 4));

    glEnable(GL_MULTISAMPLE);
    if (!m_renderer.init()) {
        std::printf("[app] renderer initialisation failed - are the shader files next to the program?\n");
        return false;
    }
    m_post.loadShaders();                 // optional: the program also runs without it
    if (!m_text.init()) return false;

    m_ctx.boardRide = [this](Ride* ride, int seat) { boardRide(ride, seat); };
    m_ctx.buySnack = [this](bool soda) {
        PlayerState& p = m_ctx.player;
        const int price = (int)(soda ? cfg.priceSoda : cfg.pricePopcorn);
        if (p.snack > 0.0f && p.soda != soda) { p.notify(p.soda ? "Finish your soda first.  Left mouse button: drink" : "Finish your popcorn first.  Left mouse button: eat", 3.5f); return; }
        if (p.balance < price) { p.notify("Not enough credits!", 2.5f); return; }
        p.balance -= price;
        ++p.chimes;
        p.snack = 1.0f;                                       // the seller takes back an empty box or cup
        p.soda = soda;
        p.notify(soda ? "Enjoy your cold soda!  Left mouse button: drink" : "Enjoy your popcorn!  Left mouse button: eat", 4.0f);
    };
    m_ctx.talkToSeller = [this]() { talkTo(m_park->crowd().seller()); };
    m_ctx.playCanToss = [this]() { playCanToss(); };
    m_ctx.sitDown = [this](const mat4& eye) { sitDown(eye); };
    createPark();
    m_hands.init();
    if (cfg.soundVolume > 0.0f) m_audio.start();

    m_camera.fovDegrees = cfg.fov;
    m_platform.setMouseCaptured(true);
    m_ctx.player.notify("Welcome! Walk to the gate and press E to open it.", 6.0f);
    return true;
}

void Application::createPark() {
    m_park.reset();                       // free the old GPU meshes first
    m_hands.forgetRide();
    m_park.reset(new Park(m_ctx));
    m_park->crowd().dressFor(m_seasons.weights().w + 0.7f * m_seasons.weights().z, true);
    m_feet = m_park->playerStart();
    m_yaw = m_park->playerStartYaw();
    m_pitch = 4.0f;
    m_park->describeMap(m_map);
    m_talk.forgetEverybody();
    m_personInView = -1;
    m_mode = CameraMode::Walk;
    m_ride = nullptr;
    m_ctx.playerIsRiding = false;
    m_ctx.playerRide = nullptr;
    m_renderer.createLampMap(m_park->streetLights());
    m_renderer.beginSkyMap();
    m_park->drawRoofs(m_renderer);
    m_renderer.endShadowPass(m_platform.width(), m_platform.height());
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
                m_seasons.update(dt);
                m_park->crowd().dressFor(m_seasons.weights().w + 0.7f * m_seasons.weights().z);
                vec3 playerPos = (m_mode == CameraMode::Ride || outOfBody()) ? m_camera.position : m_feet;
                m_ctx.playerEye = m_camera.position;
                updateConversation(dt);
                m_park->update(dt, playerPos);           // rides animate first ...
                if (m_mode == CameraMode::Ride) updateRideCamera();   // ... then the camera follows
                else if (m_mode == CameraMode::Sit) updateSitting(dt);
                else if (m_mode == CameraMode::Play) updateCanToss(dt);
                else if (m_mode == CameraMode::Follow) updateFollow(dt);
                else if (m_mode == CameraMode::Chute) updateChute(dt);
                else updateWalkOrFly(dt);
                handleInteractionKeys();
                updateFireworks(dt);
                updateBalloon();
                updatePopcorn(dt);
            }
            m_photoFlash = maxf(m_photoFlash - dt * 2.2f, 0.0f);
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
        if (in.leftClicked()) { setPaused(false); m_throwReady = false; m_clickUsed = true; }     // this click throws no ball
        if (in.keyPressed('X')) m_quit = true;
        return;
    }
    if (in.leftClicked() && !in.isMouseCaptured()) { in.setMouseCaptured(true); m_clickUsed = true; }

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

    if (in.keyPressed('P')) m_photoWanted = true;
    if (in.keyPressed('G')) {
        if (m_dayNight.nightFactor() < 0.6f) m_ctx.player.notify("Fireworks need a dark sky: press N first", 3.0f);
        else if (!m_park->fireworks().running()) { m_showSeen = false; m_showDelay = 0.0f; }
    }
    // ---- map: the digits choose a place ----
    if (in.keyPressed(Key::Tab) && !m_talk.active()) m_showMap = !m_showMap;
    if (m_talk.active()) m_showMap = false;
    if (m_showMap) {
        for (int i = 0; i < (int)m_map.places.size() && i < 9; ++i)
            if (in.keyPressed('1' + i)) { travelTo(i); return; }
        const int places = (int)m_map.places.size();
        if (in.keyPressed(Key::Up)) m_mapChoice = (m_mapChoice + places - 1) % places;
        if (in.keyPressed(Key::Down)) m_mapChoice = (m_mapChoice + 1) % places;
        if (in.keyPressed(Key::Enter)) { travelTo(m_mapChoice); return; }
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
    if (in.keyPressed('K')) {
        m_seasons.next();
        static const char* const text[4] = {"Spring: the trees are in blossom", "Summer", "Autumn: the leaves turn red and gold", "Winter: snow is falling"};
        m_ctx.player.notify(text[(int)m_seasons.current()], 3.0f);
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
    m_ride->steer((in.keyDown('W') ? 1.0f : 0.0f) - (in.keyDown('S') ? 1.0f : 0.0f), (in.keyDown('D') ? 1.0f : 0.0f) - (in.keyDown('A') ? 1.0f : 0.0f));
    m_rideYaw = clampf(m_rideYaw + in.mouseDeltaX() * cfg.mouseSensitivity, -160.0f, 160.0f);
    // a head cannot look into its own collar, least of all over the shoulder
    const float lowest = lerpf(-50.0f, -20.0f, smoothstep(50.0f, 120.0f, std::fabs(m_rideYaw)));
    m_ridePitch = clampf(m_ridePitch - in.mouseDeltaY() * cfg.mouseSensitivity, lowest, 80.0f);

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
    if (m_ride) m_ride->playerLeaves();
    m_modeBeforeRide = m_mode == CameraMode::Ride ? CameraMode::Walk : m_mode;
    m_mode = CameraMode::Ride;
    m_ride = ride;
    m_seat = seat;
    m_rideYaw = 0.0f;
    m_ridePitch = ride->riderFit(seat).barRadius > 0.0f ? -14.0f : 0.0f;     // the hands are in view
    m_ctx.playerIsRiding = true;
    if (FerrisWheel* f = dynamic_cast<FerrisWheel*>(ride)) {
        f->selectedCabin = seat;
        f->riddenCabin = seat;
    }
    if (ride->state() == RideState::Stopped) ride->requestStart();
    ride->playerEnters(seat);
    m_ctx.player.notify("Enjoy the " + ride->name() + "!  (Q = leave the ride)", 3.5f);
    stampRidePass(*ride);
    updateRideCamera();
}

void Application::leaveRide() {
    if (!m_ride) return;
    m_ride->playerLeaves();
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

// ============================================= can toss, map, photo, show ===

void Application::playCanToss() {
    const int price = (int)cfg.priceCanToss;
    if (m_ctx.player.balance < price) { m_ctx.player.notify("Not enough credits! Top up at the park entrance.", 3.0f); return; }
    m_ctx.player.balance -= price;
    ++m_ctx.player.chimes;
    m_park->canToss().start();
    m_prizeGiven = false;
    m_throwReady = false;
    m_gameResult.clear();
    if (m_mode != CameraMode::Play) {
        m_mode = CameraMode::Play;
        vec3 d = m_park->canToss().target() - (m_park->canToss().standPoint() + vec3(0.0f, cfg.playerEyeHeight, 0.0f));
        m_standYaw = degrees(std::atan2(d.z, d.x));                   // direction of the cans
        m_yaw = m_standYaw + clampf(wrapf(m_yaw - m_standYaw + 180.0f, 360.0f) - 180.0f, -30.0f, 30.0f);
        m_pitch = clampf(m_pitch, -20.0f, 20.0f);
        m_walkAmount = 0.0f;
    }
}

void Application::leaveCanToss() {
    m_park->canToss().reset();
    m_mode = CameraMode::Walk;
    if (m_ctx.player.teddies > 0 && m_ctx.player.teddyInHand) m_ctx.player.notify("V: put the teddy bear into your bag", 3.5f);
}

void Application::updateCanToss(float dt) {
    Platform& in = m_platform;
    CanToss& game = m_park->canToss();
    m_feet = game.standPoint();
    m_feet.y = m_park->collision().groundHeight(m_feet.x, m_feet.z);
    const vec3 eye = m_feet + vec3(0.0f, cfg.playerEyeHeight, 0.0f);
    m_camera.position += (eye - m_camera.position) * (1.0f - std::exp(-7.0f * dt));
    m_yaw = clampf(m_yaw + in.mouseDeltaX() * cfg.mouseSensitivity * 0.7f, m_standYaw - 32.0f, m_standYaw + 32.0f);
    m_pitch = clampf(m_pitch - in.mouseDeltaY() * cfg.mouseSensitivity * 0.7f, -30.0f, 30.0f);
    m_camera.forward = Camera::directionFromYawPitch(m_yaw, m_pitch);
    m_camera.up = vec3(0.0f, 1.0f, 0.0f);

    const bool button = in.keyDown(Key::LeftMouse) || in.keyDown(Key::Space);
    if (!button) m_throwReady = true;
    if (m_throwReady) game.aim(button, m_camera.position, m_camera.forward, dt);
    else game.cancelAim();

    if (game.phase() == CanToss::Phase::Finished && !m_prizeGiven) {
        m_prizeGiven = true;
        PlayerState& p = m_ctx.player;
        const int down = game.cansDown();
        p.bestThrow = maxi(p.bestThrow, down);
        if (down == CanToss::CANS) {
            ++p.teddies;
            p.balance += 100;
            ++p.chimes;
            p.teddyInHand = true;
            m_gameResult = std::string("ALL CANS OFF! You win a ") + Teddy::colorName(p.teddies - 1) + " teddy bear and 100 credits!";
        } else if (down >= 7) {
            p.balance += 30;
            ++p.chimes;
            m_gameResult = "Well done! You win 30 credits.";
        } else {
            m_gameResult = "Good try! 7 cans off the table win a small prize.";
        }
    }
}

void Application::updateFireworks(float dt) {
    Fireworks& show = m_park->fireworks();
    const float night = m_dayNight.nightFactor();
    if (night < 0.4f) { m_showSeen = false; m_showDelay = 7.0f; if (show.running()) show.stop(); }
    if (night < 0.98f || m_showSeen || show.running()) return;
    m_showDelay -= dt;                                                // one show every evening
    if (m_showDelay > 0.0f) return;
    show.start();
    m_showSeen = true;
    m_ctx.player.notify("FIREWORKS! Look at the sky behind the train", 5.0f);
}

// Every ride gives one stamp; a full pass is worth a present.
void Application::stampRidePass(const Ride& ride) {
    PlayerState& p = m_ctx.player;
    if (!p.stamps.insert(ride.name()).second) return;
    const int all = (int)m_park->rides().size(), done = (int)p.stamps.size();
    char text[120];
    if (done < all) {
        std::snprintf(text, sizeof(text), "%s: new stamp on your ride pass (%d of %d)", ride.name().c_str(), done, all);
    } else if (!p.passRewarded) {
        p.passRewarded = true;
        p.balance += 500;
        ++p.chimes;
        std::snprintf(text, sizeof(text), "RIDE PASS COMPLETE! You tried everything and win 500 credits!");
    } else {
        return;
    }
    p.notify(text, 5.0f);
}

// The hand that holds the string: in front of the player on the left
void Application::updateBalloon() {
    Balloons& b = m_park->balloons();
    b.visible = m_mode != CameraMode::Ride && !outOfBody();                 // it waits at the entrance of the ride
    if (m_mode == CameraMode::Fly || m_mode == CameraMode::Ride || outOfBody()) return;
    const vec3 flat = normalize(vec3(m_camera.forward.x, 0.0f, m_camera.forward.z) + vec3(1e-4f, 0.0f, 0.0f)), right(-flat.z, 0.0f, flat.x);
    b.setHand(m_camera.position + flat * 1.05f - right * 0.80f - vec3(0.0f, 0.82f, 0.0f));
    if (b.held() && !m_talk.active() && m_platform.keyPressed('B')) {
        b.letGo();
        m_ctx.player.notify("There it goes!", 2.0f);
    }
}

// Every click takes a handful out of the box or a sip from the cup.
void Application::updatePopcorn(float dt) {
    const bool free = (m_mode == CameraMode::Walk || m_mode == CameraMode::Sit) && !m_showMap;      // hands are needed in the rides
    float& fill = m_ctx.player.snack;
    const bool soda = m_ctx.player.soda;
    if (free && m_platform.leftClicked() && !m_clickUsed) {
        Crowd& crowd = m_park->crowd();
        const int bin = fill == 0.0f && m_hands.idle() ? crowd.binNear(m_camera.position, 2.6f) : -1;
        if (bin >= 0) {
            crowd.throwBox(m_hands.boxPosition(m_camera), bin, soda);
            m_hands.letGo();
            fill = -1.0f;
            m_ctx.player.notify("Thank you for keeping the park clean!", 2.5f);
        } else if (fill == 0.0f && m_hands.idle()) {
            m_ctx.player.notify(std::string(soda ? "The cup" : "The box") + " is empty. Go to a litter bin and click to throw it away.", 3.5f);
        } else {
            m_hands.eat();
        }
    }
    m_clickUsed = false;
    // the bear: in the right hand, V puts it into the bag and takes it out again
    PlayerState& p = m_ctx.player;
    if (free && p.teddies > 0 && !m_talk.active() && m_platform.keyPressed('V')) {
        p.teddyInHand = !p.teddyInHand;
        p.notify(p.teddyInHand ? "Here is your teddy bear again" : "The teddy bear is in your bag.  V: take it out", 2.5f);
    }
    const bool won = m_mode == CameraMode::Play && m_park->canToss().phase() == CanToss::Phase::Finished;
    const int bear = p.teddies > 0 ? (p.teddies - 1) % Teddy::COLORS : -1;
    if (m_hands.update(dt, fill, soda, free, bear, p.teddyInHand && (free || won))) m_ctx.player.notify(std::string("All gone! Click next to a litter bin to throw the ") + (soda ? "cup" : "box") + " away.", 4.5f);
}

void Application::travelTo(int place) {
    const ParkMap::Place& p = m_map.places[place];
    if (m_mode == CameraMode::Ride) leaveRide();
    if (m_mode == CameraMode::Play) leaveCanToss();
    m_park->parachutes().end();
    m_ctx.playerIsRiding = false;
    m_camera.up = vec3(0.0f, 1.0f, 0.0f);
    m_mode = CameraMode::Walk;
    m_feet = m_park->collision().resolve(p.arrival, cfg.playerRadius, p.arrival.y);
    m_yaw = p.yaw;
    m_pitch = 4.0f;
    m_walkAmount = 0.0f;
    m_showMap = false;
    m_ctx.player.notify(p.name, 2.0f);
}

// Called after the scene is finished and before the display is drawn over it.
void Application::takePhoto() {
    m_photoWanted = false;
    const int w = m_platform.width(), h = m_platform.height();
    std::vector<unsigned char> pixels((size_t)((w * 3 + 3) / 4 * 4) * h);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, w, h, GL_BGR, GL_UNSIGNED_BYTE, &pixels[0]);
    std::string path = savePhoto(w, h, pixels);
    if (path.empty()) { m_ctx.player.notify("The photo could not be saved", 3.0f); return; }
    std::printf("[app] photo saved: %s\n", path.c_str());
    m_photoFlash = 1.0f;
    m_ctx.player.notify("Photo saved: photos/" + path.substr(path.find_last_of('/') + 1), 3.0f);
}

// ============================================== other people, parachute ===

int Application::groupSize(int group) const {
    const Crowd& c = m_park->crowd();
    return group == 0 ? c.walkerCount() : (group == 1 ? c.riderCount() : (group == 2 ? (int)Parachutes::GUESTS : (int)Balloons::HOT_AIR_COUNT));
}

void Application::follow(int group, int who) {
    if (groupSize(group) == 0) return;
    if (m_mode != CameraMode::Follow) m_fromBehind = false;
    m_mode = CameraMode::Follow;
    m_group = group;
    m_who[group] = (who % groupSize(group) + groupSize(group)) % groupSize(group);
    m_rideYaw = 0.0f;
    m_ridePitch = group == 3 ? -18.0f : 0.0f;                         // the park lies below
    m_followStarts = true;
    m_ctx.playerIsRiding = true;                                      // nobody looks at the camera or steps aside
    m_showMap = false;
    updateFollow(0.0f);
}

void Application::leaveFollow() {
    if (m_park->parachutes().playerFlies()) { m_mode = CameraMode::Chute; m_rideYaw = 0.0f; m_ridePitch = -12.0f; m_followStarts = true; return; }
    m_mode = CameraMode::Walk;
    m_ctx.playerIsRiding = false;
    m_camera.up = vec3(0.0f, 1.0f, 0.0f);
    m_walkAmount = 0.0f;
}

// Eyes: the camera moves with the head bone of the person. Behind: it circles around the person.
void Application::updateFollow(float dt) {
    Platform& in = m_platform;
    Parachutes& chutes = m_park->parachutes();
    if (chutes.playerLanded()) {                                      // the own parachute came down in the meantime
        m_feet = m_park->collision().resolve(chutes.position(Parachutes::PLAYER) - vec3(0.0f, 0.8f, 0.0f), cfg.playerRadius, 0.0f);
        m_feet.y = m_park->collision().groundHeight(m_feet.x, m_feet.z);
        chutes.end();
        m_ctx.player.notify("Your parachute has landed.  Q: go on from there", 3.5f);
    } else if (chutes.playerFlies()) chutes.steer(0.0f, 0.0f);

    const Crowd& crowd = m_park->crowd();
    const int who = m_who[m_group];
    Crowd::Eyes e;
    float reach = 2.7f;
    if (m_group == 3) {                                               // a place at the edge of the basket
        const Balloons& balloons = m_park->balloons();
        const mat4 basket = balloons.basket(who);
        e.head = balloons.basketView(who);
        e.chest = transformPoint(basket, vec3(0.0f, 9.0f, 0.0f));
        e.yaw = std::atan2(basket.translation().x, basket.translation().z);
        e.rides = true;
        reach = 30.0f;
        m_followName = "HOT-AIR BALLOON " + std::to_string(who + 1);
    } else if (m_group == 2) {
        const mat4 hips = chutes.hips(who);
        e.head = chutes.head(who);
        e.chest = transformPoint(hips, vec3(0.0f, 1.6f, 0.0f));
        e.yaw = chutes.yaw(who);
        e.rides = true;
        reach = 11.0f;
        m_followName = "PARACHUTIST " + std::to_string(who + 1);
    } else if (m_group == 1) {
        e = crowd.riderEyes(who);
        reach = 4.0f;
        m_followName = "SOMEBODY ON THE " + e.where;
    } else {
        e = crowd.walkerEyes(who);
        m_followName = Conversation::nameOf(crowd.visitor(who)) + (e.where.empty() ? "" : " " + e.where);
    }
    const bool free = m_fromBehind || m_group == 3;                   // in the basket one can turn around
    m_rideYaw += in.mouseDeltaX() * cfg.mouseSensitivity;
    m_rideYaw = free ? wrapf(m_rideYaw + 180.0f, 360.0f) - 180.0f : clampf(m_rideYaw, -75.0f, 75.0f);
    m_ridePitch = clampf(m_ridePitch - in.mouseDeltaY() * cfg.mouseSensitivity, free ? -75.0f : -58.0f, m_fromBehind ? 40.0f : (m_group == 3 ? 85.0f : 70.0f));
    const float y = radians(m_rideYaw), p = radians(m_ridePitch);
    const vec3 local(std::sin(y) * std::cos(p), std::sin(p), -std::cos(y) * std::cos(p));

    const mat4 frame = m_fromBehind ? rotateY(e.yaw) : e.head;
    vec3 view = normalize(transformVector(frame, local)), up = !m_fromBehind && e.rides ? normalize(transformVector(e.head, vec3(0.0f, 1.0f, 0.0f))) : vec3(0.0f, 1.0f, 0.0f);
    // the glances of a person are quick: the view follows them more calmly
    const float calm = m_followStarts ? 1.0f : 1.0f - std::exp(-(e.rides ? 25.0f : 5.0f) * dt);
    m_followView = normalize(m_followView + (view - m_followView) * calm + vec3(1e-5f, 0.0f, 0.0f));
    m_followUp = normalize(m_followUp + (up - m_followUp) * calm);
    m_camera.forward = m_followView;
    m_camera.up = m_followUp;
    if (!m_fromBehind) {
        m_camera.position = transformPoint(e.head, vec3(0.0f, 0.0f, -0.105f));        // just in front of the face
    } else {
        // from the shoulders back until something is in the way
        const vec3 from = e.chest + vec3(0.0f, 0.45f, 0.0f);
        vec3 at = from;
        for (float d = 0.0f; d <= reach; d += 0.1f) {
            const vec3 next = from - m_followView * d;
            if (next.y < 0.25f || (m_group == 0 && d > 0.4f && horizontalDistance(m_park->collision().resolve(next, 0.18f, next.y, 1), next) > 0.01f)) break;
            at = next;
        }
        m_camera.position = m_followStarts || m_group != 0 ? at : m_camera.position + (at - m_camera.position) * (1.0f - std::exp(-14.0f * dt));
    }
    m_followStarts = false;
}

// Out of a balloon high above the park; two seconds later the canopy opens. Somebody who is in
// one of the hot-air balloons jumps out of that one.
void Application::jumpWithParachute() {
    const bool basket = m_mode == CameraMode::Follow && m_group == 3;
    vec3 from(clampf(0.4f * m_feet.x, -25.0f, 20.0f), 112.0f, clampf(0.4f * m_feet.z + 42.0f, 20.0f, 70.0f));
    float yaw = 0.0f;
    if (basket) {
        const mat4 M = m_park->balloons().basket(m_who[3]);
        from = transformPoint(M, vec3(0.0f, 1.2f, -2.2f));
        yaw = std::atan2(M.translation().x, M.translation().z);       // towards the park
    }
    m_park->parachutes().jump(from, yaw);
    m_mode = CameraMode::Chute;
    m_ctx.playerIsRiding = true;
    m_fromBehind = false;
    m_rideYaw = 0.0f;
    m_ridePitch = -28.0f;
    m_followStarts = true;
    m_showMap = false;
    m_ctx.player.notify("You jump out of the balloon ... the parachute opens by itself!", 3.5f);
}

void Application::updateChute(float dt) {
    Platform& in = m_platform;
    Parachutes& chutes = m_park->parachutes();
    if (chutes.playerLanded() || !chutes.playerFlies()) {
        const vec3 p = chutes.position(Parachutes::PLAYER);
        m_feet = m_park->collision().resolve(vec3(p.x, 0.0f, p.z), cfg.playerRadius, 0.0f);
        m_feet.y = m_park->collision().groundHeight(m_feet.x, m_feet.z);
        const float speed = chutes.speed(Parachutes::PLAYER);
        chutes.end();
        m_yaw = degrees(std::atan2(m_camera.forward.z, m_camera.forward.x));
        m_pitch = 0.0f;
        m_mode = CameraMode::Walk;
        m_ctx.playerIsRiding = false;
        m_camera.up = vec3(0.0f, 1.0f, 0.0f);
        ++m_sound.steps;
        m_ctx.player.notify(speed < 4.6f ? "A perfect, soft landing!" : "Landed!  Tip: S just above the ground slows you down.", 4.0f);
        return;
    }
    chutes.steer((in.keyDown('W') ? 1.0f : 0.0f) - (in.keyDown('S') ? 1.0f : 0.0f), (in.keyDown('D') ? 1.0f : 0.0f) - (in.keyDown('A') ? 1.0f : 0.0f));
    const mat4 hips = chutes.hips(Parachutes::PLAYER);
    m_rideYaw += in.mouseDeltaX() * cfg.mouseSensitivity;
    m_rideYaw = m_fromBehind ? wrapf(m_rideYaw + 180.0f, 360.0f) - 180.0f : clampf(m_rideYaw, -150.0f, 150.0f);
    const float lowest = m_fromBehind ? -80.0f : lerpf(-52.0f, -20.0f, smoothstep(50.0f, 120.0f, std::fabs(m_rideYaw)));
    m_ridePitch = clampf(m_ridePitch - in.mouseDeltaY() * cfg.mouseSensitivity, lowest, m_fromBehind ? 40.0f : 85.0f);
    const float y = radians(m_rideYaw), p = radians(m_ridePitch);
    const vec3 local(std::sin(y) * std::cos(p), std::sin(p), -std::cos(y) * std::cos(p));
    if (m_fromBehind) {
        m_camera.forward = normalize(transformVector(rotateY(chutes.yaw(Parachutes::PLAYER)), local));
        m_camera.up = vec3(0.0f, 1.0f, 0.0f);
        m_camera.position = hips.translation() + vec3(0.0f, 2.6f, 0.0f) - m_camera.forward * 11.0f;
        m_camera.position.y = maxf(m_camera.position.y, 0.4f);
    } else {
        m_camera.forward = normalize(transformVector(hips, local));
        m_camera.up = normalize(transformVector(hips, vec3(0.0f, 1.0f, 0.0f)));
        m_camera.position = transformPoint(hips, vec3(0.0f, PersonModel::HIP_TO_EYE, -0.05f));
    }
}

// ========================================================= conversations ===

ParkKnowledge Application::parkKnowledge() const {
    ParkKnowledge k;
    k.rides = m_park->rides();
    k.popcornShop = m_park->popcornShopPosition();
    k.entrance = vec3(0.0f, 0.0f, 46.0f);
    k.checkIn = vec3(10.5f, 0.0f, 48.5f);
    k.fountain = m_park->fountainPosition();
    k.canToss = m_park->canToss().counter();
    k.canTossPrice = (int)cfg.priceCanToss;
    k.balloons = m_park->balloons().counter();
    k.balloonPrice = (int)cfg.priceBalloon;
    k.fireworks = m_park->fireworks().running();
    k.popcornPrice = (int)cfg.pricePopcorn;
    k.sodaPrice = (int)cfg.priceSoda;
    k.credits = m_ctx.player.balance;
    k.ticketsOwned = m_ctx.player.totalTickets();
    k.night = m_dayNight.isNight();
    k.season = m_seasons.current();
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

    if (outOfBody()) {
        if (m_showMap) return;                                        // the arrows belong to the map
        if (in.keyPressed('L') || in.keyPressed('C')) { m_fromBehind = !m_fromBehind; m_rideYaw = 0.0f; m_ridePitch = m_fromBehind ? -12.0f : (m_mode == CameraMode::Follow && m_group == 3 ? -18.0f : 0.0f); m_followStarts = true; }
        const int sideways = in.keyPressed(Key::Right) ? 1 : (in.keyPressed(Key::Left) ? -1 : 0);
        const int group = in.keyPressed(Key::Down) ? 1 : (in.keyPressed(Key::Up) ? GROUPS - 1 : 0);
        if (m_mode == CameraMode::Chute) {
            if (in.keyPressed('O')) follow(3, m_who[3]);
            else if (sideways != 0) follow(2, sideways > 0 ? 0 : Parachutes::GUESTS - 1);
            else if (in.keyPressed('Q')) {                            // no patience: at once to the ground below
                m_feet = m_park->parachutes().position(Parachutes::PLAYER);
                m_feet = m_park->collision().resolve(vec3(m_feet.x, 0.0f, m_feet.z), cfg.playerRadius, 0.0f);
                m_feet.y = m_park->collision().groundHeight(m_feet.x, m_feet.z);
                m_yaw = degrees(std::atan2(m_camera.forward.z, m_camera.forward.x));
                m_pitch = 0.0f;
                m_park->parachutes().end();
                leaveFollow();
            }
            return;
        }
        if (in.keyPressed('Q')) leaveFollow();
        else if (in.keyPressed('O') && m_group != 3) follow(3, m_who[3]);
        else if (sideways != 0) { const bool behind = m_fromBehind; follow(m_group, m_who[m_group] + sideways); m_fromBehind = behind; }
        else if (group != 0) {
            int g = (m_group + group) % GROUPS;
            if (groupSize(g) == 0) g = (g + group) % GROUPS;
            const bool behind = m_fromBehind;
            follow(g, m_who[g]);
            m_fromBehind = behind;
        } else if (in.keyPressed('J') && !m_park->parachutes().playerFlies()) jumpWithParachute();
        return;
    }

    if (m_mode == CameraMode::Play) {
        if (in.keyPressed('Q')) leaveCanToss();
        else if (in.keyPressed('E') && m_park->canToss().phase() == CanToss::Phase::Finished) playCanToss();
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
    if (in.keyPressed('L')) {                                         // the person in front of the player, or whoever is closest
        const Crowd& crowd = m_park->crowd();
        int who = m_park->crowd().personInView(m_camera.position, m_camera.forward, 30.0f);
        if (who < 0 || who >= crowd.walkerCount()) {
            who = 0;
            for (int i = 1; i < crowd.walkerCount(); ++i)
                if (distance(crowd.walkerPosition(i), m_camera.position) < distance(crowd.walkerPosition(who), m_camera.position)) who = i;
        }
        if (crowd.walkerCount() > 0) follow(0, who); else follow(1, 0);
        return;
    }
    if (in.keyPressed('J')) { jumpWithParachute(); return; }
    if (in.keyPressed('O')) { follow(3, m_who[3]); return; }
    if (in.keyPressed('E')) {
        if (m_personInView >= 0) { talkTo(m_personInView); return; }
        interactions.primary();
    }
    if (in.keyPressed('F')) interactions.secondary();
    if (in.keyPressed('X')) interactions.extra();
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
    const vec4 season = m_seasons.weights();
    s.birds = (1.0f - night) * (1.0f + 0.3f * season.x - 0.35f * season.z - 0.85f * season.w);
    s.crickets = night * (1.0f - 0.5f * season.x - 0.4f * season.z - season.w);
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
    float rush = m_mode == CameraMode::Ride || (outOfBody() && speed < 60.0f) ? clampf(speed / 20.0f, 0.0f, 1.3f) : 0.0f;
    if (m_mode == CameraMode::Chute || (m_mode == CameraMode::Follow && m_group == 2)) rush = maxf(rush, 0.45f);
    if (m_mode == CameraMode::Follow && m_group == 3) rush = 0.20f + (m_fromBehind ? 0.25f : 0.60f) * smoothstep(0.2f, 1.0f, m_park->balloons().burner(m_who[3]));     // the burner roars
    s.rush = rush * rush;

    s.stepOnStone = m_park->isPaved(m_feet.x, m_feet.z);
    s.chimes = m_ctx.player.chimes;
    const std::vector<vec3>& bursts = m_park->fireworks().heard();
    if (!bursts.empty() && !m_paused) { ++s.bangs; s.bang = hear(bursts[0], 90.0f, 600.0f, 0.55f); }
    s.clanks = m_park->canToss().impacts();
    s.clank = m_park->canToss().impactStrength() * clampf(1.3f - 0.08f * distance(ear, m_park->canToss().target()), 0.0f, 1.0f);
    const BumperCars* cars = m_park->bumperCars();
    if (cars->bumps() != s.bumps) s.bump = hear(cars->bumpPosition(), 7.0f, 40.0f, cars->bumpStrength());
    s.bumps = cars->bumps();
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
        const vec4 season = m_seasons.weights();
        m_dayNight.apply(m_lighting, 1.0f - 0.06f * season.x - 0.28f * season.z - 0.42f * season.w);
        m_seasons.apply(m_lighting);
        m_renderer.season = season;
        m_lighting.ambient += m_park->fireworks().flash() * m_dayNight.nightFactor();     // bursts light up the park
        float night = m_dayNight.nightFactor();
        m_park->collectLights(m_allPointLights, m_allSpotLights, night);
        m_lighting.lampCutoff = selectPointLights(m_allPointLights, m_camera.position, m_lighting.pointLights);
        selectSpotLights(m_allSpotLights, m_camera.position, m_lighting.spotLights);
        m_lighting.totalPointLights = (int)m_allPointLights.size();
        m_lighting.lightSpace = ShadowMap::computeLightSpace(m_lighting.sunDirection, vec3(0.0f, 0.0f, -5.0f), cfg.shadowArea);
        m_lighting.nearLightSpace = ShadowMap::computeNearLightSpace(m_lighting.sunDirection, m_camera.position, m_camera.forward, cfg.shadowNearArea, m_renderer.nearShadowSize());

        m_renderer.time = m_time;

        // ---- pass 1: shadow maps (depth from the sun): whole park, then the surroundings of the viewer ----
        const bool rides = m_mode == CameraMode::Ride && m_ride;
        m_park->parachutes().headless = m_mode == CameraMode::Chute && !m_fromBehind;
        m_renderer.beginShadowPass(m_lighting.lightSpace);
        m_park->draw(m_renderer);
        if (rides) m_hands.drawRiding(m_renderer, *m_ride, m_seat);
        m_park->drawParachutes(m_renderer, m_hands);
        m_renderer.beginShadowPass(m_lighting.nearLightSpace, true);
        m_park->draw(m_renderer);
        if (rides) m_hands.drawRiding(m_renderer, *m_ride, m_seat);
        m_park->drawParachutes(m_renderer, m_hands);
        m_renderer.endShadowPass(w, h);

        // ---- pass 2: lit scene + sky from the camera ----
        m_renderer.resetStats();
        m_post.begin(w, h);                        // off-screen when post-processing is enabled
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        mat4 view = m_camera.viewMatrix();          // V
        mat4 projection = m_camera.projectionMatrix(); // P
        m_renderer.beginScenePass(view, projection, m_camera.position, m_lighting);
        m_park->draw(m_renderer);
        if (rides) m_hands.drawRiding(m_renderer, *m_ride, m_seat);
        m_park->drawParachutes(m_renderer, m_hands);
        m_hands.draw(m_renderer, m_camera, m_park->crowd().popcorn(), m_stride, m_walkAmount);
        m_renderer.drawSky(view, projection, m_camera.position, m_lighting);   // after the objects, most of it is hidden
        m_park->drawTransparent(m_renderer);
        m_renderer.endScenePass();

        // ---- pass 3: ambient occlusion and glow (post-processing) ----
        m_post.end(m_renderer.emptyVAO(), projection, m_camera.nearPlane, m_camera.farPlane, night);
        if (m_photoWanted) takePhoto();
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
    in.season = m_seasons.name();
    in.lightingMode = m_dayNight.isNight() ? "NIGHT" : "DAY";
    in.cameraMode = m_mode == CameraMode::Walk ? "WALK" : (m_mode == CameraMode::Fly ? "FREE FLY" : (m_mode == CameraMode::Sit ? "SITTING" : (m_mode == CameraMode::Play ? "CAN TOSS" : (m_mode == CameraMode::Follow ? "FOLLOW" : (m_mode == CameraMode::Chute ? "PARACHUTE" : "RIDE")))));
    in.balance = m_ctx.player.balance;
    in.tickets = m_ctx.player.totalTickets();
    in.teddies = m_ctx.player.teddies;
    in.soda = m_ctx.player.soda;
    in.snack = m_ctx.player.snack > 0.0f ? (int)std::ceil(m_ctx.player.snack / (in.soda ? PlayerHands::SIP : PlayerHands::BITE) - 0.1f) : 0;
    in.ridesTaken = (int)m_ctx.player.stamps.size();
    in.ridesTotal = (int)m_park->rides().size();
    in.photoFlash = m_photoFlash;
    if (m_showMap && !m_talk.active()) {
        in.map = &m_map;
        in.mapChoice = m_mapChoice;
        in.stamps = &m_ctx.player.stamps;
        in.mapPlayer = m_mode == CameraMode::Walk ? m_feet : m_camera.position;
        in.mapView = m_camera.forward;
    }
    in.message = m_ctx.player.message;
    in.messageAlpha = clampf(m_ctx.player.messageTimer, 0.0f, 1.0f);
    std::snprintf(buf, sizeof(buf), "%d (%s)", m_rayTracer.bounces(), m_rayTracer.shadows() ? "shadows on" : "shadows off");
    in.rayTraceInfo = buf;

    // ---- prompt ----
    const Interactable* focus = m_park->interactions().focus();
    if (m_mode == CameraMode::Ride && m_ride) {
        const std::string keys = m_ride->controlHint();
        in.prompt = "Riding the " + m_ride->name() + "\n" + (keys.empty() ? "" : keys + "   ") + "Mouse: look around   F: start / stop   Q: leave the ride";
        if (dynamic_cast<FerrisWheel*>(m_ride)) {
            std::snprintf(buf, sizeof(buf), "\nCabin #%d   LEFT / RIGHT: switch to another cabin", m_seat + 1);
            in.prompt += buf;
        }
    } else if (m_mode == CameraMode::Follow && m_group == 3) {
        std::snprintf(buf, sizeof(buf), "%s    Height: %.0f m\n", m_followName.c_str(), m_park->balloons().basket(m_who[3]).translation().y);
        in.prompt = std::string(buf) + "LEFT / RIGHT: next balloon   J: jump out with a parachute   Mouse: look around\n" + (m_fromBehind ? "L: back into the basket" : "L: look from outside") + "   UP / DOWN: other people   Q: back to yourself";
    } else if (m_mode == CameraMode::Follow) {
        in.prompt = std::string(m_fromBehind ? "Following " : "Through the eyes of ") + m_followName + "\nLEFT / RIGHT: next person   UP / DOWN: walkers, riders, parachutists, balloons\n"
                  + (m_fromBehind ? "L: look through the eyes" : "L: look from behind") + "   Mouse: look around   Q: back to yourself";
    } else if (m_mode == CameraMode::Chute) {
        const Parachutes& chutes = m_park->parachutes();
        const vec3 at = chutes.position(Parachutes::PLAYER);
        std::snprintf(buf, sizeof(buf), "PARACHUTE    Height: %.0f m    Speed: %.0f km/h\n", maxf(0.0f, at.y - 0.8f), 3.6f * chutes.speed(Parachutes::PLAYER));
        in.prompt = std::string(buf) + "A / D: turn   W: faster   S: brake (for a soft landing)   L: view\nLEFT / RIGHT: with the eyes of the other parachutists   Q: land now";
    } else if (m_mode == CameraMode::Play) {
        const CanToss& game = m_park->canToss();
        std::snprintf(buf, sizeof(buf), "CAN TOSS    Cans off: %d / %d    Balls left: %d    Best: %d\n", game.cansDown(), (int)CanToss::CANS,
                      game.ballsLeft(), maxi(m_ctx.player.bestThrow, game.cansDown()));
        in.prompt = buf;
        if (game.phase() == CanToss::Phase::Finished) {
            std::snprintf(buf, sizeof(buf), "\nE: play again (%d credits)   Q: leave", (int)cfg.priceCanToss);
            in.prompt += m_gameResult + buf;
        } else {
            in.prompt += "Hold the mouse button, let go at the mark   (all cans off the table!)   Q: leave";
        }
        in.aiming = game.aiming();
        in.power = game.power();
        in.idealPower = CanToss::idealPower();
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
        if (m_mode == CameraMode::Walk && m_personInView < m_park->crowd().walkerCount()) in.prompt += "   L: see with their eyes";
        if (m_mode == CameraMode::Sit) in.prompt += "   Q: stand up";
    } else if (m_mode == CameraMode::Sit) {
        if (m_seated >= 1.0f) in.prompt = "Sitting on the bench\nMouse: look around   E: stand up";
    } else if (focus && focus->prompt) {
        in.prompt = focus->prompt();
    }

    // ---- ride info: the ride being ridden, else the closest ride ----
    Ride* ride = m_ride ? m_ride : outOfBody() ? nullptr : m_park->nearestRide(m_mode == CameraMode::Fly ? m_camera.position : m_feet, 32.0f);
    if (focus && focus->ride && !m_ride && !outOfBody()) ride = focus->ride;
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
        } else if (const DropTower* d = dynamic_cast<const DropTower*>(ride)) {
            std::snprintf(buf, sizeof(buf), "Height : %.0f m\nWeight : %.1f G\nPhase : %s", d->height(), d->weight(), d->phaseName());
            in.rideExtra = buf;
        } else if (const BumperCars* b = dynamic_cast<const BumperCars*>(ride)) {
            if (m_ride) { std::snprintf(buf, sizeof(buf), "Bumps : %d", b->hits()); in.rideExtra = buf; }
        } else if (const TrainRide* t = dynamic_cast<const TrainRide*>(ride)) {
            std::snprintf(buf, sizeof(buf), "Laps left : %d", t->lapsRemaining());
            in.rideExtra = buf;
        }
    }

    // ---- debug ----
    in.fps = m_fps;
    in.frameMs = m_frameMs;
    in.cameraPos = m_camera.position;
    in.yaw = m_mode == CameraMode::Ride || outOfBody() ? m_rideYaw : m_yaw;
    in.pitch = m_mode == CameraMode::Ride || outOfBody() ? m_ridePitch : m_pitch;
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
