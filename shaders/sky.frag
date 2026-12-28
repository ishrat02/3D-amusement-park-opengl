#version 330 core
// =============================================================================
//  Procedural sky: gradient + sun/moon disc + drifting clouds + stars at night.
//  For every pixel the view ray is reconstructed with the inverse of P*V.
// =============================================================================
in vec2 vNdc;
out vec4 FragColor;

uniform mat4  uInvViewProj;
uniform vec3  uCameraPos;
uniform vec3  uSunDirection;
uniform vec3  uSkyZenith;
uniform vec3  uSkyHorizon;
uniform float uNight;
uniform float uTime;
uniform float uExposure;

#include "sky_common.glsl"

vec3 toneMap(vec3 c) {
    c *= uExposure;
    c = (c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14);
    return pow(clamp(c, 0.0, 1.0), vec3(1.0 / 2.2));
}

void main() {
    vec4 farPoint = uInvViewProj * vec4(vNdc, 1.0, 1.0);
    vec3 dir = normalize(farPoint.xyz / farPoint.w - uCameraPos);

    vec3 sunDir = normalize(uSunDirection);
    vec3 color = skyGradient(dir, sunDir, uSkyZenith, uSkyHorizon, uNight);

    // sun (day) or moon (night) disc
    float s = max(dot(dir, sunDir), 0.0);
    vec3 sunColor = mix(vec3(1.0, 0.92, 0.75) * 12.0, vec3(0.8, 0.85, 1.0) * 3.0, uNight);
    float discSize = mix(2500.0, 4000.0, uNight);
    float disc = pow(s, discSize);
    color += sunColor * disc;
    float glow = disc * mix(1.0, 0.12, uNight);            // alpha: the sun and moon discs shine (bloom)

    // stars: one possible star per cell of a 3D grid on the unit sphere, with its
    // own position, brightness and twinkling; clouds are drawn over them
    if (uNight > 0.01 && dir.y > 0.0) {
        vec3 grid = dir * 170.0;
        vec3 cell = floor(grid);
        float h = skyHash(cell.xy + cell.z * 17.0);
        if (h > 0.980) {
            float h2 = skyHash(cell.yz + cell.x * 31.0), h3 = skyHash(cell.zx + cell.y * 13.0);
            vec3 center = 0.5 + 0.5 * (vec3(h2, h3, fract(h2 + h3 * 7.0)) - 0.5);
            float d = length(grid - cell - center);
            float brightness = 0.25 + 2.2 * pow(h3, 5.0);
            float twinkle = 0.8 + 0.2 * sin(uTime * (2.0 + 3.0 * h2) + h2 * 50.0);
            vec3 tone = mix(vec3(1.0, 0.86, 0.72), vec3(0.78, 0.88, 1.0), h2);
            float radius = 0.16 + 0.12 * h3;
            color += tone * brightness * twinkle * (1.0 - smoothstep(0.25 * radius, radius, d))
                   * uNight * smoothstep(0.0, 0.25, dir.y);
        }
    }

    vec4 clouds = skyClouds(dir, uNight, uTime, 5);
    color = mix(color, clouds.rgb, clouds.a * 0.85);
    glow *= 1.0 - clouds.a;

    FragColor = vec4(toneMap(color), glow);
}
