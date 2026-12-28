#include "ui/HUD.h"
#include <cstdio>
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
              "E      interact      F      start / stop ride\n"
              "Q      leave ride    LEFT/RIGHT  select cabin\n"
              "1      Gouraud       2      Phong shading\n"
              "N      day / night   C      walk / fly camera\n"
              "R      ray tracing   F1     debug / demo info\n"
              "F5     reload config F11    fullscreen\n"
              "M      sound on/off  H      hide help\n"
              "ESC    pause / menu",
              small, GOLD);
    } else {
        t.textShadowed(margin, margin, "H - show controls", DIM, small);
    }

    // ---------------- status (top-right) ----------------
    char status[256];
    std::snprintf(status, sizeof(status),
                  "Shading : %s\nLighting: %s\nCamera  : %s\nCredits : %d\nTickets : %d",
                  in.shadingMode, in.lightingMode, in.cameraMode, in.balance, in.tickets);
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
