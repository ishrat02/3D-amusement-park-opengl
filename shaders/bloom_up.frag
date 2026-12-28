#version 330 core
// =============================================================================
//  BLOOM step 2 - enlarge a level with a 3x3 tent filter (1 2 1 / 2 4 2 / 1 2 1).
//  The result is ADDED to the next larger level (blending), so level 0 finally
//  contains the sum of all blur widths.
// =============================================================================
in vec2 vUv;
out vec4 FragColor;

uniform sampler2D uSource;
uniform vec2 uTexel;

void main() {
    vec3 sum = 4.0 * texture(uSource, vUv).rgb;
    sum += 2.0 * (texture(uSource, vUv + vec2( uTexel.x, 0.0)).rgb + texture(uSource, vUv + vec2(-uTexel.x, 0.0)).rgb +
                  texture(uSource, vUv + vec2(0.0,  uTexel.y)).rgb + texture(uSource, vUv + vec2(0.0, -uTexel.y)).rgb);
    sum += texture(uSource, vUv + uTexel).rgb + texture(uSource, vUv - uTexel).rgb +
           texture(uSource, vUv + vec2(uTexel.x, -uTexel.y)).rgb + texture(uSource, vUv + vec2(-uTexel.x, uTexel.y)).rgb;
    FragColor = vec4(sum / 16.0, 1.0);
}
