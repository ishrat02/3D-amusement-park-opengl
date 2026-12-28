#version 330 core
// =============================================================================
//  POST-PROCESSING, last step:  image = scene * ambient visibility + glow
//  "Screen" blending  1 - (1 - scene)(1 - glow)  approaches white smoothly
//  instead of clipping.
// =============================================================================
in vec2 vUv;
out vec4 FragColor;

uniform sampler2D uScene;      // tone-mapped scene (sRGB), a = self-illumination
uniform sampler2D uGlow;       // linear glow, half resolution
uniform sampler2D uOcclusion;  // r = ambient visibility, half resolution
uniform float uGlowStrength;       // 0 = no glow
uniform float uOcclusionStrength;  // 0 = no ambient occlusion

void main() {
    vec4 pixel = texture(uScene, vUv);
    vec3 color = pow(pixel.rgb, vec3(2.2));
    if (uOcclusionStrength > 0.0) {
        float visibility = mix(1.0, texture(uOcclusion, vUv).r, uOcclusionStrength);
        // Only ambient light is blocked: bright (directly lit) and self-luminous
        // pixels are darkened less.
        float direct = dot(color, vec3(0.2126, 0.7152, 0.0722));
        visibility = mix(visibility, 1.0, clamp(0.40 * direct + 8.0 * pixel.a, 0.0, 1.0));
        color *= max(visibility, 0.0);
    }
    if (uGlowStrength > 0.0) {
        vec3 glow = 1.0 - exp(-texture(uGlow, vUv).rgb * uGlowStrength * 0.16);
        color = 1.0 - (1.0 - color) * (1.0 - glow);
    }
    // half a colour step of noise hides banding in the soft halos
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    FragColor = vec4(pow(color, vec3(1.0 / 2.2)) + (noise - 0.5) / 255.0, 1.0);
}
