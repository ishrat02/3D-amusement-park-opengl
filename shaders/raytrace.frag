#version 330 core
// =============================================================================
//  RAY TRACING DEMO (Whitted-style ray tracer, one primary ray per pixel)
// -----------------------------------------------------------------------------
//  Ray equation          P(t) = O + t * D
//  Sphere intersection   |O + tD - C|^2 = r^2
//                        t^2 + 2 (D.(O-C)) t + (|O-C|^2 - r^2) = 0
//                        t = -b -/+ sqrt(b^2 - c)      (b = D.(O-C), c = |O-C|^2 - r^2)
//  Plane (y = 0)         t = -O.y / D.y
//  Shading               Phong model (ambient + diffuse + specular)
//  Shadows               shadow ray from hit point toward the light
//  Reflection            R = D - 2 (D.N) N, traced iteratively (uMaxBounces)
// =============================================================================
in vec2 vNdc;
out vec4 FragColor;

uniform vec3  uCamPos;
uniform vec3  uCamRight;
uniform vec3  uCamUp;
uniform vec3  uCamForward;
uniform float uTanHalfFov;
uniform float uAspect;
uniform float uTime;
uniform int   uMaxBounces;
uniform int   uShadows;

const int NUM_SPHERES = 12;
vec4 spheres[NUM_SPHERES];     // xyz = centre, w = radius
vec4 sphereMat[NUM_SPHERES];   // rgb = colour,  a = reflectivity
vec3 lightPos;

void buildScene() {
    // mirror sphere, red plastic, gold metal, blue glossy
    spheres[0] = vec4(0.0, 1.5, 0.0, 1.5);   sphereMat[0] = vec4(0.92, 0.92, 0.95, 0.85);
    spheres[1] = vec4(-3.2, 1.0, 1.2, 1.0);  sphereMat[1] = vec4(0.85, 0.10, 0.10, 0.08);
    spheres[2] = vec4(3.2, 1.0, 1.0, 1.0);   sphereMat[2] = vec4(1.00, 0.75, 0.25, 0.45);
    spheres[3] = vec4(1.4, 0.55, 3.0, 0.55); sphereMat[3] = vec4(0.15, 0.35, 0.95, 0.20);
    // a miniature "Ferris wheel" made of 8 spheres rotating with time
    for (int i = 0; i < 8; ++i) {
        float a = uTime * 0.5 + float(i) * 6.2831853 / 8.0;
        spheres[4 + i] = vec4(cos(a) * 2.2, 3.0 + sin(a) * 2.2, -4.0, 0.38);
        vec3 c = 0.5 + 0.5 * cos(vec3(0.0, 2.1, 4.2) + float(i) * 0.8);
        sphereMat[4 + i] = vec4(c, 0.15);
    }
    lightPos = vec3(6.0 * cos(uTime * 0.4), 7.0, 6.0 * sin(uTime * 0.4) + 2.0);
}

// Returns the distance t of the closest intersection (or -1) and its index.
// index -1 = ground plane
float intersectScene(vec3 O, vec3 D, out int hitIndex) {
    float tBest = 1e20;
    hitIndex = -2;
    for (int i = 0; i < NUM_SPHERES; ++i) {
        vec3 oc = O - spheres[i].xyz;
        float b = dot(oc, D);
        float c = dot(oc, oc) - spheres[i].w * spheres[i].w;
        float disc = b * b - c;
        if (disc < 0.0) continue;                // ray misses the sphere
        float sq = sqrt(disc);
        float t = -b - sq;                       // nearer root
        if (t < 0.001) t = -b + sq;              // origin inside sphere
        if (t > 0.001 && t < tBest) { tBest = t; hitIndex = i; }
    }
    if (D.y < -1e-5) {                           // ground plane y = 0
        float t = -O.y / D.y;
        if (t > 0.001 && t < tBest) { tBest = t; hitIndex = -1; }
    }
    return hitIndex == -2 ? -1.0 : tBest;
}

vec3 skyColor(vec3 D) {
    float t = clamp(D.y * 0.5 + 0.5, 0.0, 1.0);
    return mix(vec3(0.85, 0.80, 0.75), vec3(0.25, 0.45, 0.85), t);
}

void main() {
    buildScene();

    // ---- primary ray through this pixel (pinhole camera) ----
    vec3 O = uCamPos;
    vec3 D = normalize(uCamForward
                       + vNdc.x * uTanHalfFov * uAspect * uCamRight
                       + vNdc.y * uTanHalfFov * uCamUp);

    vec3 color = vec3(0.0);
    vec3 throughput = vec3(1.0);

    for (int bounce = 0; bounce <= 6; ++bounce) {
        if (bounce > uMaxBounces) break;
        int idx;
        float t = intersectScene(O, D, idx);
        if (t < 0.0) { color += throughput * skyColor(D); break; }

        vec3 P = O + t * D;                      // P(t) = O + tD
        vec3 N, albedo;
        float reflectivity, shininess;
        if (idx == -1) {
            N = vec3(0.0, 1.0, 0.0);
            float checker = mod(floor(P.x) + floor(P.z), 2.0);
            albedo = mix(vec3(0.85), vec3(0.18), checker);
            reflectivity = 0.18;
            shininess = 32.0;
        } else {
            N = normalize(P - spheres[idx].xyz);
            albedo = sphereMat[idx].rgb;
            reflectivity = sphereMat[idx].a;
            shininess = 96.0;
        }

        // ---- Phong lighting at the hit point ----
        vec3 L = normalize(lightPos - P);
        float distToLight = length(lightPos - P);
        float shadow = 1.0;
        if (uShadows == 1) {
            int sIdx;
            float ts = intersectScene(P + N * 0.002, L, sIdx);   // shadow ray
            if (ts > 0.0 && ts < distToLight) shadow = 0.0;
        }
        vec3 V = -D;
        vec3 R = reflect(-L, N);
        vec3 ambient = 0.12 * albedo;
        vec3 diffuse = 0.9 * albedo * max(dot(N, L), 0.0);
        vec3 specular = vec3(0.8) * pow(max(dot(R, V), 0.0), shininess);
        vec3 local = ambient + shadow * (diffuse + specular);

        // last allowed bounce: keep the full local colour (no further reflection)
        if (bounce == uMaxBounces) { color += throughput * local; break; }

        color += throughput * (1.0 - reflectivity) * local;
        throughput *= reflectivity * albedo + (1.0 - albedo) * reflectivity * 0.3;
        if (max(throughput.r, max(throughput.g, throughput.b)) < 0.01) break;

        // ---- reflected ray ----
        O = P + N * 0.002;
        D = reflect(D, N);
    }

    color *= 1.8;                            // exposure
    color = color / (1.0 + color);           // simple Reinhard tone mapping + gamma
    FragColor = vec4(pow(color, vec3(1.0 / 2.2)), 1.0);
}
