#include "ui/HUD.h"
#include <cstdio>
#include <cstring>
#include "park/Park.h"
#include "ui/TextRenderer.h"

namespace {
const vec4 PANEL(0.02f, 0.03f, 0.06f, 0.62f);
const vec4 WHITE(1.0f, 1.0f, 1.0f, 1.0f);
const vec4 DIM(0.78f, 0.82f, 0.9f, 1.0f);
const vec4 GOLD(1.0f, 0.82f, 0.3f, 1.0f);
const vec4 GREEN(0.45f, 1.0f, 0.55f, 1.0f);
const vec4 CYAN(0.45f, 0.85f, 1.0f, 1.0f);

int countLines(const std::string& s) {
    int n = 1;
    for (size_t i = 0; i < s.size(); ++i) if (s[i] == '\n') ++n;
    return n;
}

// Inserts line breaks between words so that no line is longer than 'letters'. The number of
// characters stays the same, so a text can be shown letter by letter without moving.
std::string wrapText(std::string s, int letters) {
    int lineStart = 0, space = -1;
    for (int i = 0; i < (int)s.size(); ++i) {
        if (s[i] == ' ') space = i;
        if (i - lineStart >= letters && space > lineStart) { s[space] = '\n'; lineStart = space + 1; }
    }
    return s;
}

// Panel with a list of lines; returns the panel height
float panel(TextRenderer& t, float x, float y, const std::string& title, const std::string& body,
            float scale, const vec4& titleColor, float minWidth = 0.0f) {
    float pad = 4.0f * scale;
    float w = maxf(maxf(t.textWidth(title, scale), t.textWidth(body, scale)), minWidth) + pad * 2.0f;
    float lines = (title.empty() ? 0.0f : 1.4f) + (body.empty() ? 0.0f : (float)countLines(body));
    float h = lines * t.lineHeight(scale) + pad * 2.0f - 3.0f * scale;
    t.rect(x, y, w, h, PANEL);
    t.rect(x, y, w, 1.0f * scale, vec4(titleColor.x, titleColor.y, titleColor.z, 0.9f));
    float ty = y + pad;
    if (!title.empty()) {
        t.textShadowed(x + pad, ty, title, titleColor, scale);
        ty += t.lineHeight(scale) * 1.4f;
    }
    if (!body.empty()) t.text(x + pad, ty, body, DIM, scale);
    return h;
}
}

void HUD::draw(TextRenderer& t, const HudInfo& in) const {
    const float W = (float)in.screenWidth, H = (float)in.screenHeight;
    const float s = maxf(2.0f, std::floor(H / 450.0f));    // pixel-font scale
    const float small = maxf(1.0f, s - 1.0f);
    const float margin = 6.0f * s;

    // ---------------- ray tracing mode ----------------
    if (in.rayTracing) {
        panel(t, margin, margin, "RAY TRACING DEMO",
              "One ray per pixel:  P(t) = O + t D\n"
              "Sphere/plane intersection, Phong shading,\n"
              "shadow rays and recursive reflections\n\n"
              "Mouse  orbit camera     Wheel  zoom\n"
              "B  bounces (" + in.rayTraceInfo + ")\n"
              "T  shadows on/off       R  back to the park",
              small, GOLD);
        return;
    }

    // ---------------- controls (top-left) ----------------
    if (in.showHelp) {
        panel(t, margin, margin, "AMUSEMENT PARK",
              "WASD   move          SHIFT  run\n"
              "Mouse  look          Wheel  field of view\n"
              "E      use/sit/talk  F      start / stop ride\n"
              "Q      leave ride    LEFT/RIGHT  select cabin\n"
              "1      Gouraud       2      Phong shading\n"
              "N      day / night   C      walk / fly camera\n"
              "R      ray tracing   F1     debug / demo info\n"
              "F5     reload config F11    fullscreen\n"
              "TAB    map of park   P      take a photo\n"
              "G      fireworks     B      let balloon fly\n"
              "CLICK  eat / drink   V      teddy in hand / bag\n"
              "L      other people's eyes   J  parachute jump\n"
              "O      view from a hot-air balloon\n"
              "M      sound on/off  H      hide help\n"
              "K      next season   ESC    pause / menu",
              small, GOLD);
    } else {
        t.textShadowed(margin, margin, "H - show controls", DIM, small);
    }

    // ---------------- status (top-right) ----------------
    char status[256];
    std::snprintf(status, sizeof(status),
                  "Shading : %s\nLighting: %s\nSeason  : %s\nCamera  : %s\nCredits : %d\nTickets : %d",
                  in.shadingMode, in.lightingMode, in.season, in.cameraMode, in.balance, in.tickets);
    if (in.ridesTaken > 0) {
        size_t used = std::strlen(status);
        std::snprintf(status + used, sizeof(status) - used, "\nRide pass: %d of %d", in.ridesTaken, in.ridesTotal);
    }
    if (in.snack > 0) {
        size_t used = std::strlen(status);
        std::snprintf(status + used, sizeof(status) - used, in.soda ? "\nSoda    : %d sips" : "\nPopcorn : %d bites", in.snack);
    }
    if (in.teddies > 0) {
        size_t used = std::strlen(status);
        std::snprintf(status + used, sizeof(status) - used, "\nTeddies : %d", in.teddies);
    }
    float statusW = t.textWidth("Lighting: NIGHT    ", small) + 8.0f * small;
    float statusH = panel(t, W - statusW - margin, margin, "STATUS", status, small, CYAN, statusW - 8.0f * small);

    if (in.hasRide) {
        std::string body = "State : " + in.rideState + "\nSpeed : " + in.rideSpeed;
        if (!in.rideExtra.empty()) body += "\n" + in.rideExtra;
        panel(t, W - statusW - margin, margin + statusH + 4.0f * small, in.rideName, body, small, GREEN,
              statusW - 8.0f * small);
    }

    // ---------------- crosshair ----------------
    if (!in.paused) {
        t.rect(W * 0.5f - 1.0f * s, H * 0.5f - 1.0f * s, 2.0f * s, 2.0f * s, vec4(1, 1, 1, 0.7f));
    }

    // ---------------- power of the throw ----------------
    if (in.aiming && !in.paused) {
        const float w = 110.0f * s, h = 7.0f * s, x = (W - w) * 0.5f, y = H * 0.5f + 40.0f * s;
        const float off = std::fabs(in.power - in.idealPower);
        const vec4 color = off < 0.07f ? GREEN : (in.power < in.idealPower ? CYAN : vec4(1.0f, 0.45f, 0.35f, 1.0f));
        t.rect(x - 2.0f * s, y - 2.0f * s, w + 4.0f * s, h + 4.0f * s, PANEL);
        t.rect(x, y, w * in.power, h, color);
        t.rect(x + w * in.idealPower - 1.0f * s, y - 4.0f * s, 2.0f * s, h + 8.0f * s, WHITE);
    }

    // ---------------- interaction prompt (bottom centre) ----------------
    float bottom = H - margin;
    if (!in.prompt.empty() && !in.paused) {
        float pad = 5.0f * s;
        float w = t.textWidth(in.prompt, s) + pad * 2.0f;
        float h = countLines(in.prompt) * t.lineHeight(s) + pad * 2.0f - 3.0f * s;
        float x = (W - w) * 0.5f, y = bottom - h - 10.0f * s;
        t.rect(x, y, w, h, PANEL);
        t.rect(x, y + h - 1.0f * s, w, 1.0f * s, vec4(GOLD.x, GOLD.y, GOLD.z, 0.9f));
        t.textShadowed(x + pad, y + pad, in.prompt, WHITE, s);
        bottom = y;
    }

    // ---------------- conversation ----------------
    if (in.talking && !in.paused) {
        const float pad = 6.0f * s, line = t.lineHeight(s);
        const int letters = (int)clampf((W * 0.92f - 2.0f * pad) / (6.0f * s), 24.0f, 64.0f);
        const std::string all = wrapText(in.speech, letters);
        const bool asked = !in.playerLine.empty();
        const float w = letters * 6.0f * s + pad * 2.0f, rows = (float)maxi(2, countLines(all));
        const float choices = in.replies.empty() ? 0.0f : (in.typing ? 1.6f : in.replies.size() + 2.0f);      // + typing + leaving
        const float h = pad * 2.0f + line * ((asked ? 1.2f : 0.0f) + 1.4f + rows + 0.6f + choices + 0.2f) + t.lineHeight(small);
        const float x = (W - w) * 0.5f, y = bottom - h;
        t.rect(x, y, w, h, vec4(PANEL.x, PANEL.y, PANEL.z, 0.80f));
        t.rect(x, y, w, 1.0f * s, vec4(GOLD.x, GOLD.y, GOLD.z, 0.9f));
        float ty = y + pad;
        if (asked) {
            std::string you = "You: " + in.playerLine;
            if ((int)you.size() > letters) you = you.substr(0, (size_t)letters - 3) + "...";
            t.text(x + pad, ty, you, CYAN, s);
            ty += line * 1.2f;
        }
        t.textShadowed(x + pad, ty, in.speaker, GOLD, s);
        ty += line * 1.4f;
        t.text(x + pad, ty, all.substr(0, (size_t)in.visibleLetters), WHITE, s);
        ty += line * (rows + 0.6f);
        const char* keys = "";
        if (in.typing) {
            // text field; a long question scrolls to the left
            const size_t room = (size_t)letters - 4;
            std::string shown = in.question.size() > room ? in.question.substr(in.question.size() - room) : in.question;
            t.rect(x + pad * 0.5f, ty - 2.5f * s, w - pad, line * 1.15f, vec4(0.0f, 0.0f, 0.0f, 0.65f));
            t.rect(x + pad * 0.5f, ty - 2.5f * s + line * 1.15f, w - pad, 1.0f * s, CYAN);
            t.text(x + pad, ty, "> " + shown + (in.cursorVisible ? "_" : ""), WHITE, s);
            keys = "Type your question   ENTER: ask   ESC: back";
        } else if (!in.replies.empty()) {
            // The replies are there from the first moment: choosing one interrupts the visitor.
            const float fade = in.speechFinished ? 1.0f : 0.65f;
            for (size_t i = 0; i < in.replies.size(); ++i) {
                const bool selected = (int)i == in.selectedReply;
                if (selected) t.rect(x + pad * 0.5f, ty - 2.0f * s, w - pad, line, vec4(CYAN.x, CYAN.y, CYAN.z, 0.20f * fade));
                char number[8];
                std::snprintf(number, sizeof(number), "%d  ", (int)i + 1);
                const vec4& c = selected ? CYAN : DIM;
                t.text(x + pad, ty, number + in.replies[i], vec4(c.x, c.y, c.z, fade), s);
                ty += line;
            }
            t.text(x + pad, ty, "T  Ask something else (type it)", vec4(GREEN.x, GREEN.y, GREEN.z, fade), s);
            ty += line;
            t.text(x + pad, ty, "Q  Stop talking", vec4(GOLD.x, GOLD.y, GOLD.z, fade), s);
            keys = in.speechFinished ? "UP / DOWN and E also choose an answer" : "E: show everything   any other choice interrupts";
        }
        t.text(x + pad, y + h - pad - 4.0f * small, keys, vec4(DIM.x, DIM.y, DIM.z, 0.7f), small);
        bottom = y;
    }

    // ---------------- flash message ----------------
    if (in.messageAlpha > 0.0f && !in.message.empty()) {
        float scale = s + 1.0f;
        float w = t.textWidth(in.message, scale);
        float y = bottom - t.lineHeight(scale) - 8.0f * s;
        vec4 c(GOLD.x, GOLD.y, GOLD.z, in.messageAlpha);
        t.rect((W - w) * 0.5f - 6.0f * s, y - 4.0f * s, w + 12.0f * s, t.lineHeight(scale) + 4.0f * s,
               vec4(0, 0, 0, 0.5f * in.messageAlpha));
        t.textShadowed((W - w) * 0.5f, y, in.message, c, scale);
    }

    // ---------------- debug / demo panel (F1) ----------------
    if (in.showDebug) {
        char buf[1024];
        std::snprintf(buf, sizeof(buf),
                      "FPS            %.0f  (%.2f ms)\n"
                      "Camera pos     %.1f  %.1f  %.1f\n"
                      "Yaw / pitch    %.1f / %.1f deg\n"
                      "Projection     FOV %.0f  near %.2f  far %.0f\n"
                      "Shading        %s\n"
                      "Lighting       %s   point %d/%d   spot %d\n"
                      "Draw calls     %d   culled cells %d\n"
                      "Triangles      %u   static verts %u\n"
                      "Selected       %s",
                      in.fps, in.frameMs, in.cameraPos.x, in.cameraPos.y, in.cameraPos.z, in.yaw, in.pitch,
                      in.fov, in.nearPlane, in.farPlane, in.shadingMode, in.lightingMode,
                      in.pointLights, in.totalPointLights, in.spotLights, in.drawCalls, in.culledCells,
                      in.triangles, in.staticVertices,
                      in.selectedObject.empty() ? "-" : in.selectedObject.c_str());
        std::string body(buf);
        if (in.hasRide) body += "\nRide           " + in.rideName + "  " + in.rideState + "  " + in.rideSpeed;
        float h = (float)(countLines(body) + 1.4f) * t.lineHeight(small) + 5.0f * small;
        panel(t, margin, H - h - margin, "DEBUG / DEMO MODE", body, small, GREEN);
    }

    if (in.map && !in.paused) drawMap(t, in, s);
    if (in.photoFlash > 0.0f) t.rect(0, 0, W, H, vec4(1.0f, 1.0f, 1.0f, 0.8f * in.photoFlash * in.photoFlash));

    // ---------------- pause menu ----------------
    if (in.paused) {
        t.rect(0, 0, W, H, vec4(0, 0, 0, 0.55f));
        float scale = s * 2.0f;
        std::string title = "PAUSED";
        t.textShadowed((W - t.textWidth(title, scale)) * 0.5f, H * 0.32f, title, GOLD, scale);
        std::string lines = "ESC or click   resume\nX              quit the program";
        t.textShadowed((W - t.textWidth(lines, s)) * 0.5f, H * 0.32f + 14.0f * scale, lines, WHITE, s);
    }
}

// Plan of the park seen from above; north is up. World x, z -> screen by one scale and shift.
void HUD::drawMap(TextRenderer& t, const HudInfo& in, float s) const {
    const ParkMap& m = *in.map;
    const float W = (float)in.screenWidth, H = (float)in.screenHeight;
    const float sizeX = m.fence.z - m.fence.x, sizeZ = m.fence.w - m.fence.y;
    const float line = t.lineHeight(s), pad = 6.0f * s, listW = 26.0f * 6.0f * s;
    const float k = minf((H * 0.80f - 3.0f * line) / sizeZ, (W * 0.94f - listW - 3.0f * pad) / sizeX);
    const float w = sizeX * k + listW + 3.0f * pad, h = sizeZ * k + 2.0f * pad + 1.8f * line;
    const float x0 = (W - w) * 0.5f, y0 = maxf((H - h) * 0.5f - 4.0f * line, pad), mx = x0 + pad, my = y0 + pad + 1.8f * line;
    auto px = [&](float x) { return mx + (x - m.fence.x) * k; };
    auto py = [&](float z) { return my + (z - m.fence.y) * k; };
    auto dot = [&](const vec3& p, float size, const vec4& c) { t.rect(px(p.x) - size * 0.5f, py(p.z) - size * 0.5f, size, size, c); };

    t.rect(x0, y0, w, h, vec4(0.02f, 0.03f, 0.06f, 0.90f));
    t.rect(x0, y0, w, 1.0f * s, GOLD);
    t.textShadowed(x0 + pad, y0 + pad, "MAP OF THE PARK", GOLD, s);
    t.text(x0 + w - pad - t.textWidth("TAB: close", s), y0 + pad, "TAB: close", DIM, s);

    t.rect(px(m.fence.x), py(m.fence.y), sizeX * k, sizeZ * k, vec4(0.16f, 0.34f, 0.15f, 1.0f));
    for (size_t i = 0; i < m.paths.size(); ++i) {
        const vec4& r = m.paths[i];
        float bottom = minf(r.w, m.fence.w);
        if (bottom > r.y) t.rect(px(r.x), py(r.y), (r.z - r.x) * k, (bottom - r.y) * k, vec4(0.66f, 0.62f, 0.54f, 1.0f));
    }
    dot(m.fountain, 9.0f * k, vec4(0.80f, 0.42f, 0.30f, 1.0f));
    dot(m.fountain, 6.0f * k, vec4(0.35f, 0.65f, 0.90f, 1.0f));
    for (size_t i = 0; i < m.railway.size(); ++i) dot(m.railway[i], 2.0f * s, vec4(0.42f, 0.30f, 0.22f, 1.0f));
    for (size_t i = 0; i < m.coaster.size(); ++i) dot(m.coaster[i], 2.0f * s, vec4(0.25f, 0.80f, 0.90f, 1.0f));

    const float listX = mx + sizeX * k + pad;
    t.text(listX, my, "Number, or UP / DOWN\nand ENTER, to go there:", DIM, s);
    const float row = line * minf(1.35f, (sizeZ * k / line - 6.0f) / maxf((float)m.places.size(), 1.0f));
    for (size_t i = 0; i < m.places.size(); ++i) {
        const bool selected = (int)i == in.mapChoice;
        char number[4];
        std::snprintf(number, sizeof(number), "%d", (int)i + 1);
        const float x = clampf(px(m.places[i].position.x), mx + 6.0f * s, mx + sizeX * k - 6.0f * s);
        const float y = clampf(py(m.places[i].position.z), my + 7.0f * s, my + sizeZ * k - 7.0f * s);
        const float half = i < 9 ? 5.0f * s : 8.0f * s, ly = my + 2.8f * line + row * i;
        const vec4 back = selected ? GOLD : vec4(0.05f, 0.07f, 0.14f, 0.92f), ink = selected ? vec4(0.05f, 0.07f, 0.14f, 1.0f) : GOLD;
        t.rect(x - half, y - 6.0f * s, 2.0f * half, 12.0f * s, back);
        t.text(x - (i < 9 ? 2.5f : 5.5f) * s, y - 3.5f * s, number, ink, s);
        if (selected) t.rect(listX - 2.0f * s, ly - 2.0f * s, listW, line, vec4(GOLD.x, GOLD.y, GOLD.z, 0.25f));
        t.text(listX, ly, number, GOLD, s);
        t.text(listX + 16.0f * s, ly, m.places[i].name, WHITE, s);
        if (in.stamps && in.stamps->count(m.places[i].name))              // stamp of the ride pass
            t.text(listX + listW - 14.0f * s, ly, "*", GREEN, s);
    }

    // the player: a red dot with a line in the direction of view
    vec3 p(clampf(in.mapPlayer.x, m.fence.x, m.fence.z), 0.0f, clampf(in.mapPlayer.z, m.fence.y, m.fence.w));
    vec3 view = normalize(vec3(in.mapView.x, 0.0f, in.mapView.z) + vec3(1e-4f, 0.0f, 0.0f));
    for (int i = 1; i <= 7; ++i) {
        const float size = (3.6f - 0.35f * i) * s;
        t.rect(px(p.x) + view.x * i * 2.0f * s - size * 0.5f, py(p.z) + view.z * i * 2.0f * s - size * 0.5f, size, size, vec4(1.0f, 0.55f, 0.50f, 1.0f));
    }
    dot(p, 7.0f * s, WHITE);
    dot(p, 5.0f * s, vec4(0.95f, 0.15f, 0.12f, 1.0f));
    const float ly = my + 2.8f * line + row * m.places.size() + 0.7f * line;
    t.rect(listX, ly, 5.0f * s, 5.0f * s, vec4(0.95f, 0.15f, 0.12f, 1.0f));
    t.text(listX + 16.0f * s, ly - 1.0f * s, "You are here", WHITE, s);
    t.text(listX, ly + 1.2f * line, "*", GREEN, s);
    t.text(listX + 16.0f * s, ly + 1.2f * line, "Ride taken", WHITE, s);
}
