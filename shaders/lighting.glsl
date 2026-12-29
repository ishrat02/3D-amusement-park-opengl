// =============================================================================
//  lighting.glsl  -  THE PHONG ILLUMINATION MODEL (shared code)
// -----------------------------------------------------------------------------
//  This single function set is used by BOTH shading techniques:
//
//    GOURAUD shading : gouraud.vert calls computeLighting() once PER VERTEX,
//                      the resulting colour is interpolated across the triangle.
//    PHONG shading   : phong.frag calls computeLighting() once PER FRAGMENT
//                      (pixel) using the interpolated normal and position.
//
//  For every light:
//      I_ambient  = k_a * I_a(N)                   (times the surface colour)
//      I_diffuse  = k_d * I_l * max(N . L, 0)      (times the surface colour)
//      I_specular = k_s * I_l * max(R . V, 0)^n    with R = reflect(-L, N)
//      I = I_ambient + sum over lights (I_diffuse + I_specular) * attenuation
// =============================================================================

#define MAX_POINT_LIGHTS 16
#define MAX_SPOT_LIGHTS 4

struct PointLight {
    vec3  position;
    vec3  color;          // colour * intensity  (I_l)
    float radius;         // range of the light
};

struct SpotLight {
    vec3  position;
    vec3  direction;
    vec3  color;
    float radius;
    float innerCos;       // cos(inner cone angle)
    float outerCos;       // cos(outer cone angle)
};

uniform vec3  uViewPos;          // camera position (for V)
uniform vec3  uSunDirection;     // unit vector toward the sun / moon
uniform vec3  uSunColor;         // I_l of the directional light
uniform vec3  uAmbientLight;     // I_a
uniform int   uNumPointLights;
uniform PointLight uPointLights[MAX_POINT_LIGHTS];
uniform int   uNumSpotLights;
uniform SpotLight  uSpotLights[MAX_SPOT_LIGHTS];
uniform sampler2D uLampMap;      // light of all street lamps on the ground, seen from above
uniform vec4  uLampRect;         // smallest x and z, 1 / size
uniform vec4  uLampFade;         // distance at which the list of point lights ends, width of the transition, strength
uniform float uSpecularScale;    // global k_s multiplier  (config)
uniform float uShininessScale;   // global n multiplier    (config)

// Colours are authored in sRGB; lighting maths must happen in linear space.
vec3 srgbToLinear(vec3 c) { return pow(c, vec3(2.2)); }

// Diffuse + specular contribution of ONE light (Phong reflection model)
vec3 phongDiffuseSpecular(vec3 N, vec3 L, vec3 V, vec3 lightColor,
                          vec3 albedo, float kd, float ks, float shininess) {
    float NdotL = max(dot(N, L), 0.0);
    vec3 diffuse = kd * albedo * lightColor * NdotL;              // k_d I_l max(N.L,0)

    vec3 R = reflect(-L, N);                                      // mirror direction of L
    float RdotV = max(dot(R, V), 0.0);
    float spec = (NdotL > 0.0) ? pow(RdotV, shininess) : 0.0;     // no highlight on the dark side
    vec3 specular = ks * lightColor * spec;                       // k_s I_l max(R.V,0)^n

    return diffuse + specular;
}

// Distance attenuation  att = 1 / (k_c + k_l d + k_q d^2), multiplied by a
// smooth window so the light reaches exactly zero at its radius.
float distanceAttenuation(float d, float radius) {
    float kl = 4.5 / radius;
    float kq = 75.0 / (radius * radius);
    float att = 1.0 / (1.0 + kl * d + kq * d * d);
    float x = d / radius;
    float window = clamp(1.0 - x * x * x * x, 0.0, 1.0);
    return att * window * window;
}

struct LightingResult {
    vec3 ambient;   // k_a I_a
    vec3 sun;       // directional light (shadowed later by the shadow map)
    vec3 local;     // point + spot lights
};

// P = world position, N = unit normal, albedo = linear surface colour,
// material = (k_a, k_d, k_s, n)
// Leaves are thin: sunlight from behind shines through them, yellower than the light they
// reflect, and strongest when one looks towards the sun.
vec3 leafGlow(vec3 P, vec3 N, vec3 albedo, float kd) {
    vec3 L = normalize(uSunDirection);
    float behind = max(0.35 - dot(N, L), 0.0) / 1.35;
    float towards = max(dot(normalize(P - uViewPos), L), 0.0);
    return kd * albedo * uSunColor * behind * (0.45 + 0.55 * towards * towards) * vec3(0.95, 1.0, 0.45);
}

LightingResult computeLighting(vec3 P, vec3 N, vec3 albedo, vec4 material) {
    float ka = material.x;
    float kd = material.y;
    float ks = material.z * uSpecularScale;
    float shininess = max(material.w * uShininessScale, 1.0);

    vec3 V = normalize(uViewPos - P);

    LightingResult r;

    // ---- ambient ----  (hemisphere: surfaces facing up see the bright bluish sky,
    // surfaces facing down see the darker, warmer ground)
    vec3 hemisphere = mix(vec3(0.62, 0.56, 0.46), vec3(1.08, 1.12, 1.18), 0.5 + 0.5 * N.y);
    r.ambient = ka * uAmbientLight * hemisphere * albedo;

    // ---- directional (sun / moon) ----
    r.sun = phongDiffuseSpecular(N, normalize(uSunDirection), V, uSunColor, albedo, kd, ks, shininess);

    // ---- point lights ----
    r.local = vec3(0.0);
    for (int i = 0; i < MAX_POINT_LIGHTS; ++i) {
        if (i >= uNumPointLights) break;
        vec3 toLight = uPointLights[i].position - P;
        float d = length(toLight);
        if (d >= uPointLights[i].radius) continue;
        vec3 L = toLight / max(d, 0.0001);
        float att = distanceAttenuation(d, uPointLights[i].radius);
        r.local += att * phongDiffuseSpecular(N, L, V, uPointLights[i].color, albedo, kd, ks, shininess);
    }

    // ---- lamps too far away for the list ----  (they fade out there while they fade in here)
    if (uLampFade.z > 0.0) {
        float share = 1.0 - clamp((uLampFade.x - length(uViewPos - P)) / uLampFade.y, 0.0, 1.0);
        if (share > 0.0) {
            vec3 lamps = textureLod(uLampMap, (P.xz - uLampRect.xy) * uLampRect.zw, 0.0).rgb;
            float low = 1.0 - smoothstep(1.8, 4.5, P.y);                          // the map is valid close to the ground
            r.local += share * low * uLampFade.z * (0.2 + 0.8 * max(N.y, 0.0)) * kd * albedo * lamps;
        }
    }

    // ---- spot lights ----
    for (int i = 0; i < MAX_SPOT_LIGHTS; ++i) {
        if (i >= uNumSpotLights) break;
        vec3 toLight = uSpotLights[i].position - P;
        float d = length(toLight);
        if (d >= uSpotLights[i].radius) continue;
        vec3 L = toLight / max(d, 0.0001);
        // angle between the spot axis and the direction to the surface point
        float cosTheta = dot(-L, normalize(uSpotLights[i].direction));
        float cone = smoothstep(uSpotLights[i].outerCos, uSpotLights[i].innerCos, cosTheta);
        if (cone <= 0.0) continue;
        float att = distanceAttenuation(d, uSpotLights[i].radius) * cone;
        r.local += att * phongDiffuseSpecular(N, L, V, uSpotLights[i].color, albedo, kd, ks, shininess);
    }
    return r;
}
