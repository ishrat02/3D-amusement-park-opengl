// =============================================================================
//  surface.glsl  -  PROCEDURAL SURFACE DETAIL (fragment stage)
// -----------------------------------------------------------------------------
//  No image textures are used: every pattern is a mathematical function of the
//  surface coordinates q (in metres), which are stored per vertex and therefore
//  move together with the object.  surfaceDetail() returns
//      tint   : factor for the base colour (average close to 1)
//      height : small height field in metres, used for bump mapping
//      gloss  : factor for the specular coefficient k_s
//
//  Phong shading uses all three.  Gouraud shading can only use the tint, because
//  its lighting was already computed at the vertices - bumps need a normal per
//  pixel.
//
//  Anti-aliasing: procedural patterns have no mip-maps, so every layer is faded
//  to its average when one pixel covers more than about half of its features.
//
//  The type numbers match enum class SurfaceType in src/gfx/Material.h.
// =============================================================================

#define SURF_PLAIN    0
#define SURF_GRASS    1
#define SURF_CONCRETE 2
#define SURF_PAVING   3
#define SURF_WOOD     4
#define SURF_PLANKS   5
#define SURF_BARK     6
#define SURF_METAL    7
#define SURF_PAINT    8
#define SURF_FOLIAGE  9
#define SURF_FABRIC   10
#define SURF_ASPHALT  11
#define SURF_GRANULAR 12
#define SURF_STONE    13
#define SURF_WATER    14
#define SURF_GLASS    15
#define SURF_FLAG     16   // moves in the wind, see motion.glsl
#define SURF_DROPLET  17   // flying drop, see motion.glsl; 17-20 are transparent, see waterOpacity()
#define SURF_WATERFALL 18
#define SURF_FOAM     19
#define SURF_STREAM   20   // unbroken water above a nozzle
#define SURF_SKIN     21
#define SURF_HAIR     22   // q.xz run across the strands, q.y along them
#define SURF_CLOTH    23   // clothes; surfaceVariant chooses the pattern:
#define CLOTH_STRIPES 1
#define CLOTH_CHECKS  2
#define CLOTH_DENIM   3
#define CLOTH_KNIT    4
#define SURF_LEAF     24   // q.x = -1..1 across the leaf, q.y = 0..1 along it, q.z = random
#define SURF_BRANCH   25   // bark of a tree that sways
#define SURF_BLADE    27   // blade of grass, q = (x, z of the root, height 0..1), see growBlade()
#define SURF_PLUSH    29   // short fur of toys
#define SURF_LED      28   // coloured lamps that play a light show, see ledColor()
#define SURF_FLAKE    30   // snowflake, falling leaf or petal, see driftFlake()
#define SURF_SPARK    26   // firework, moved by motion.glsl, drawn with additive blending

// Extra number per vertex (colour channel a) of cloth and hair, set by the fragment shader:
// cloth = pattern, hair = height above the scalp 0..1 (negative: closed surface).
float surfaceVariant = 0.0;

uniform float uSurfaceDetail;   // 0 = plain colours, 1 = full pattern
uniform float uSurfaceBump;     // scale of the bump height

// ---- hash and value noise ---------------------------------------------------
float hash13(vec3 p) {
    p = fract(p * 0.1031);
    p += dot(p, p.zyx + 31.32);
    return fract((p.x + p.y) * p.z);
}

float valueNoise(vec3 p) {
    vec3 i = floor(p), f = fract(p);
    vec3 u = f * f * (3.0 - 2.0 * f);
    vec2 e = vec2(0.0, 1.0);
    return mix(mix(mix(hash13(i + e.xxx), hash13(i + e.yxx), u.x),
                   mix(hash13(i + e.xyx), hash13(i + e.yyx), u.x), u.y),
               mix(mix(hash13(i + e.xxy), hash13(i + e.yxy), u.x),
                   mix(hash13(i + e.xyy), hash13(i + e.yyy), u.x), u.y), u.z);
}

// Visibility of a pattern whose features are 'size' metres wide when one pixel
// covers 'px' metres: 1 = resolved, 0 = too fine (would only flicker).
float resolved(float size, float px) { return 1.0 - smoothstep(0.35, 1.0, px / size); }

// Noise in [-1, 1] with 'freq' features per metre along each axis.
float layer(vec3 q, vec3 freq, float px) {
    float w = resolved(1.0 / max(freq.x, max(freq.y, freq.z)), px);
    return w > 0.0 ? w * (2.0 * valueNoise(q * freq) - 1.0) : 0.0;
}

// Rotated copy of the coordinates: hides the axis-aligned lattice of the noise
// when several layers are added on top of each other.
const mat3 ROTATE = mat3( 0.00,  0.80,  0.60,
                         -0.80,  0.36, -0.48,
                         -0.60, -0.48,  0.64);

// Joints are only a few pixels wide: their bump must fade out earlier than their
// colour, otherwise the per-pixel normals turn them into dotted lines.
float grooveDepth(float width, float px) { return 1.0 - smoothstep(0.12, 0.40, px / width); }

// 1 inside a stripe of width w that repeats with this period, soft at the edges
float stripe(float x, float period, float w, float px) {
    float d = abs(fract(x / period) - 0.5) * period;
    return mix(w / period, 1.0 - smoothstep(0.5 * w - 0.5 * px, 0.5 * w + 0.5 * px + 0.0004, d), resolved(period * 0.5, px));
}

// Hair is a stack of shells: a point of a shell exists only where a strand reaches that
// height. Strands have different lengths, so the hair ends in soft points.
bool hairGap(vec3 q, float px) {
    if (surfaceVariant <= 0.0) return false;                     // scalp or simplified hair
    float locks   = valueNoise(q * vec3(110.0, 7.0, 110.0));
    float strands = valueNoise(q * vec3(430.0, 16.0, 430.0));
    float fine    = valueNoise(q * vec3(1100.0, 30.0, 1100.0));
    strands = mix(strands, fine, 0.45 * resolved(0.0010, px));
    strands = mix(0.5, strands, resolved(0.0024, px));
    return surfaceVariant > (0.55 + 0.45 * locks) * smoothstep(0.12, 0.72, strands) * 1.25;
}

// ---- running-bond tiles (paving, stone blocks) --------------------------------
// Returns the joint mask (1 in the joint); id = random number of the tile.
float tiles(vec2 uv, vec2 size, float jointWidth, float px, out float id) {
    float row = floor(uv.y / size.y);
    uv.x += 0.5 * size.x * mod(row, 2.0);
    vec2 cell = vec2(floor(uv.x / size.x), row);
    vec2 inTile = uv - cell * size;
    vec2 edge = min(inTile, size - inTile);              // distance to the tile border
    float d = min(edge.x, edge.y);
    id = 2.0 * hash13(vec3(cell, 7.0)) - 1.0;
    float w = 0.5 * jointWidth;
    float joint = 1.0 - smoothstep(w, w + max(px, 0.004), d);
    return joint * min(1.0, 2.0 * w / max(px, 0.0001)) * resolved(size.y, px);
}

// Wood grain: q.x runs along the fibres, which makes the noise long and thin.
void woodGrain(vec3 q, float px, out float tone, out float height) {
    float warp  = layer(q, vec3(0.8, 5.0, 5.0), px);
    float bands = layer(q + vec3(0.0, warp * 0.05, 0.0), vec3(0.7, 28.0, 28.0), px);
    float fibre = layer(q, vec3(5.0, 170.0, 170.0), px);
    tone = 0.10 * warp + 0.20 * bands + 0.13 * fibre;
    height = 0.0006 * bands + 0.0004 * fibre;
}

void surfaceDetail(int type, vec3 q, float px, out vec3 tint, out float height, out float gloss) {
    tint = vec3(1.0);
    height = 0.0;
    gloss = 1.0;
    if (type == SURF_PLAIN || type == SURF_FLAKE || (type >= SURF_WATER && type <= SURF_STREAM) || uSurfaceDetail <= 0.0) return;

    if (type == SURF_GRASS) {
        float patches = layer(q, vec3(0.22), px) * 0.6 + layer(q, vec3(1.3), px) * 0.4;
        float tufts   = layer(ROTATE * q, vec3(9.0), px);
        float blades  = layer(q, vec3(55.0), px);
        float tone = 0.22 * patches + 0.20 * tufts + 0.26 * blades - 0.16;
        // dry patches are yellowish, lush ones bluish green
        tint = (1.0 + tone) * mix(vec3(0.90, 0.94, 1.05), vec3(1.20, 0.94, 1.05), 0.5 + 0.5 * patches);
        height = 0.010 * tufts + 0.0025 * blades;
        tint *= vec3(1.0) + uSeason.x * vec3(-0.02, 0.10, -0.16) + uSeason.z * vec3(0.30, 0.00, -0.22) + uSeason.w * vec3(0.10, -0.12, -0.05);
    } else if (type == SURF_BLADE) {
        // the same patches as the ground below; dark between the roots, light at the tips
        vec3 g = vec3(q.x, 0.0, q.y);
        float patches = layer(g, vec3(0.22), 0.0) * 0.6 + layer(g, vec3(1.3), 0.0) * 0.4;
        float tufts   = layer(ROTATE * g, vec3(9.0), 0.0);
        tint = (1.0 + 0.22 * patches + 0.14 * tufts) * mix(vec3(0.90, 0.94, 1.05), vec3(1.20, 0.94, 1.05), 0.5 + 0.5 * patches);
        tint *= mix(0.50, 1.32, q.z);
    } else if (type == SURF_CONCRETE) {
        float stains = layer(q, vec3(0.9), px) * 0.6 + layer(q, vec3(3.7), px) * 0.4;
        float grain  = layer(q, vec3(70.0), px);
        float pits   = smoothstep(0.50, 0.85, layer(ROTATE * q, vec3(55.0), px));
        tint = vec3(1.0 + 0.13 * stains + 0.09 * grain - 0.18 * pits);
        height = 0.0004 * grain - 0.0010 * pits;
        gloss = 1.0 + 0.4 * stains;
    } else if (type == SURF_PAVING) {
        float id;
        float joint = tiles(q.xy, vec2(0.60, 0.40), 0.014, px, id);
        float keep  = resolved(0.40, px);
        float dirt  = layer(q, vec3(0.5, 0.5, 0.0), px);
        float grain = layer(q, vec3(60.0, 60.0, 0.0), px);
        vec3 stoneTone = 1.0 + keep * id * vec3(0.10, 0.12, 0.15);     // every slab slightly different
        tint = stoneTone * (1.0 + 0.08 * dirt + 0.08 * grain);
        tint = mix(tint, vec3(0.50, 0.48, 0.44), joint);
        height = 0.0005 * grain * (1.0 - joint) - 0.005 * joint * grooveDepth(0.014, px);
    } else if (type == SURF_STONE) {
        float id;
        float joint = tiles(q.xy, vec2(0.90, 0.45), 0.022, px, id);
        float keep  = resolved(0.45, px);
        float rough = layer(q + vec3(0.0, 0.0, id * 9.0), vec3(8.0), px);
        float grain = layer(q, vec3(50.0), px);
        tint = (1.0 + keep * id * vec3(0.10, 0.12, 0.14)) * (1.0 + 0.10 * rough + 0.08 * grain);
        tint = mix(tint, vec3(0.55), joint);
        height = (0.004 * rough + 0.0006 * grain) * (1.0 - joint) - 0.010 * joint * grooveDepth(0.022, px);
    } else if (type == SURF_WOOD) {
        float tone;
        woodGrain(q, px, tone, height);
        tint = 1.0 + tone * vec3(0.9, 1.05, 1.2);
        gloss = 1.0 + tone;
    } else if (type == SURF_PLANKS) {
        // boards run along q.x and lie side by side along q.y, with staggered ends
        const float WIDTH = 0.18, LENGTH = 2.6;
        float board = floor(q.y / WIDTH);
        float shift = hash13(vec3(board, 3.0, 5.0)) * LENGTH;
        float piece = floor((q.x + shift) / LENGTH);
        float id = 2.0 * hash13(vec3(board, piece, 11.0)) - 1.0;
        vec2 inBoard = vec2(q.x + shift - piece * LENGTH, q.y - board * WIDTH);
        vec2 edge = min(inBoard, vec2(LENGTH, WIDTH) - inBoard);
        float gap = 1.0 - smoothstep(0.004, 0.004 + max(px, 0.003), min(edge.x, edge.y));
        gap *= min(1.0, 0.008 / max(px, 0.0001)) * resolved(WIDTH, px);
        float tone;
        woodGrain(vec3(q.x, q.y, id * 13.0), px, tone, height);
        tint = (1.0 + tone * vec3(0.9, 1.05, 1.2)) * (1.0 + 0.14 * id * resolved(WIDTH, px));
        tint = mix(tint, vec3(0.22), gap);
        height = height * (1.0 - gap) - 0.004 * gap * grooveDepth(0.008, px);
    } else if (type == SURF_LEAF) {
        // pale midrib and side veins, visible from nearby
        float rib = (1.0 - smoothstep(0.03, 0.13, abs(q.x))) * resolved(0.25, px);
        float veins = sin((q.y - 0.35 * abs(q.x)) * 44.0) * resolved(0.10, px);
        tint = vec3(1.0 + 0.40 * rib + 0.07 * veins);
        gloss = 0.8 + 0.4 * fract(q.z);
    } else if (type == SURF_BARK || type == SURF_BRANCH) {
        float ridges = layer(q, vec3(2.5, 17.0, 17.0), px);
        float cracks = layer(q, vec3(9.0, 48.0, 48.0), px);
        tint = vec3(1.0 + 0.34 * ridges + 0.20 * cracks);
        height = 0.012 * ridges + 0.003 * cracks;
    } else if (type == SURF_METAL) {
        // faint brushing along the part and smudges that vary the shine
        float brushed = layer(q, vec3(4.0, 120.0, 120.0), px);
        float smudges = layer(q, vec3(3.0), px);
        tint = vec3(1.0 + 0.05 * brushed + 0.05 * smudges);
        gloss = 1.0 + 0.12 * brushed + 0.18 * smudges;
    } else if (type == SURF_PAINT) {
        float weather = layer(q, vec3(0.8), px) * 0.6 + layer(q, vec3(4.0), px) * 0.4;
        float brush   = layer(q, vec3(45.0), px);
        tint = vec3(1.0 + 0.09 * weather + 0.025 * brush);
        gloss = 1.0 + 0.35 * weather;
        height = 0.00012 * brush;
    } else if (type == SURF_FOLIAGE) {
        float clumps = layer(ROTATE * q, vec3(4.5), px);
        float leaves = 0.6 * layer(q, vec3(15.0), px) + 0.5 * layer(ROTATE * q, vec3(29.0), px);
        float tone = 0.26 * clumps + 0.36 * leaves;
        tint = (1.0 + tone) * mix(vec3(0.90, 1.0, 0.95), vec3(1.12, 1.0, 0.90), 0.5 + 0.5 * leaves);
        height = 0.045 * clumps + 0.015 * leaves;
    } else if (type == SURF_FABRIC) {
        float folds = layer(q, vec3(2.5), px);
        float weave = sin(q.x * 900.0) * sin(q.y * 900.0 + q.z * 900.0) * resolved(0.007, px);
        tint = vec3(1.0 + 0.07 * folds + 0.10 * weave);
        height = 0.006 * folds;
    } else if (type == SURF_PLUSH) {
        float clumps = layer(q, vec3(48.0), px);
        float tufts  = layer(ROTATE * q, vec3(230.0), px);
        float fibres = layer(q, vec3(640.0), px);
        tint = vec3(1.0 + 0.09 * clumps + 0.17 * tufts + 0.12 * fibres);
        height = 0.00035 * clumps + 0.00022 * tufts + 0.00010 * fibres;
    } else if (type == SURF_SKIN) {
        float blotches = 0.6 * layer(q, vec3(28.0), px) + 0.4 * layer(ROTATE * q, vec3(75.0), px);
        float pores    = layer(q, vec3(900.0), px);
        tint = 1.0 + blotches * vec3(0.015, 0.035, 0.035) + 0.02 * pores;
        height = 0.00003 * pores;
        gloss = 1.0 + 0.3 * blotches;
    } else if (type == SURF_CLOTH) {
        int kind = int(surfaceVariant + 0.5);
        // the cloth hangs in soft creases, mostly upright ones
        float creases = 0.65 * layer(q, vec3(19.0, 6.0, 19.0), px) + 0.35 * layer(ROTATE * q, vec3(24.0, 17.0, 24.0), px);
        float worn = layer(q, vec3(9.0), px);
        height = (kind == CLOTH_KNIT ? 0.0040 : 0.0056) * creases;
        tint = vec3(1.0 + 0.04 * worn + 0.10 * creases);
        float around = abs(q.x) - abs(q.z);                       // way around the body
        if (kind == CLOTH_DENIM) {
            // twill: fine diagonal lines, pale where it is worn (front of the thighs, knees)
            float twill = sin((q.y + around) * 3400.0) * resolved(0.0010, px);
            float slub  = layer(q, vec3(210.0, 14.0, 210.0), px);
            float pale  = smoothstep(0.02, 0.09, -q.z) * exp(-pow((q.y + 0.27) / 0.17, 2.0));
            tint *= 1.0 + 0.16 * twill + 0.15 * slub + pale * vec3(0.42, 0.36, 0.28);
            height += 0.00010 * twill + 0.00010 * slub;
        } else if (kind == CLOTH_KNIT) {
            float ribs = sin(around * 1000.0) * resolved(0.0016, px);
            float row  = sin(q.y * 1100.0) * resolved(0.0014, px);
            tint *= 1.0 + 0.06 * ribs + 0.03 * row;
            height += 0.00022 * ribs + 0.00008 * row;
        } else {
            float yarn = layer(q, vec3(600.0, 1500.0, 600.0), px);
            tint *= 1.0 + 0.10 * yarn;
            height += 0.00010 * yarn;
            if (kind == CLOTH_STRIPES)
                tint *= mix(vec3(1.0), vec3(0.16, 0.20, 0.32), stripe(q.y, 0.036, 0.011, px));
            if (kind == CLOTH_CHECKS) {
                vec3 dark = vec3(0.34, 0.36, 0.44);
                tint *= mix(vec3(1.0), dark, 0.75 * stripe(q.y, 0.064, 0.026, px));
                tint *= mix(vec3(1.0), dark, 0.75 * stripe(around, 0.064, 0.026, px));
                tint *= mix(vec3(1.0), vec3(1.7, 1.5, 1.1), 0.7 * max(stripe(q.y + 0.032, 0.064, 0.004, px), stripe(around + 0.032, 0.064, 0.004, px)));
                // button band in front
                if (q.z < 0.0 && abs(q.x) < 0.03) {
                    float edge = exp(-pow((abs(q.x) - 0.014) / 0.0012, 2.0)) * resolved(0.004, px);
                    float button = length(vec2(q.x, (fract(q.y / 0.085) - 0.5) * 0.085));
                    tint *= 1.0 - 0.45 * edge;
                    tint = mix(tint, vec3(1.5), (1.0 - smoothstep(0.0045, 0.0055, button)) * resolved(0.006, px));
                }
            }
        }
    } else if (type == SURF_HAIR) {
        float locks   = layer(q, vec3(90.0, 5.0, 90.0), px);
        float strands = layer(q, vec3(520.0, 9.0, 520.0), px);
        // the light does not reach the roots
        float depth = mix(0.42, 1.18, clamp(abs(surfaceVariant), 0.0, 1.0));
        tint = vec3(depth * (1.0 + 0.24 * locks + 0.30 * strands));
        height = surfaceVariant > 0.0 ? 0.0 : 0.0007 * locks;
    } else if (type == SURF_ASPHALT) {
        float patches = layer(q, vec3(0.35), px);
        float stones  = 0.35 * layer(ROTATE * q, vec3(22.0), px) + 0.8 * layer(q, vec3(75.0), px);
        tint = vec3(1.0 + 0.14 * patches + 0.38 * stones);
        height = 0.0010 * stones;
        gloss = 1.0 + 0.5 * stones;
    } else if (type == SURF_GRANULAR) {      // soil, gravel
        float lumps  = layer(q, vec3(14.0), px);
        float grains = layer(q, vec3(42.0), px);
        tint = vec3(1.0 + 0.20 * lumps + 0.30 * grains);
        height = 0.010 * lumps + 0.004 * grains;
    }
    tint = mix(vec3(1.0), max(tint, vec3(0.0)), uSurfaceDetail);
    gloss = mix(1.0, max(gloss, 0.0), uSurfaceDetail);
    height *= uSurfaceBump;
}

// Moving water surface: the height field is a sum of noise layers that drift in
// different directions; its gradient gives the normal of the ripples.
float rippleHeight(vec2 p, float time) {
    return 0.55 * valueNoise(vec3(p * 2.6 + vec2(0.35, 0.22) * time, time * 0.55))
         + 0.30 * valueNoise(vec3(p.yx * 5.3 - vec2(0.31, 0.52) * time, time * 0.9))
         + 0.15 * valueNoise(vec3(p * 11.0 + vec2(-0.8, 0.6) * time, time * 1.4));
}
vec3 waterNormal(vec3 N, vec2 p, float time, float px) {
    const float E = 0.03;
    float h = rippleHeight(p, time);
    vec2 slope = vec2(rippleHeight(p + vec2(E, 0.0), time) - h, rippleHeight(p + vec2(0.0, E), time) - h) / E;
    slope *= 0.060 * mix(0.25, 1.0, resolved(0.20, px));
    return normalize(N - vec3(slope.x, 0.0, slope.y));
}

// Opacity of moving water and foam (drawn transparent).
//   waterfall: q = (length along the rim in metres, time since leaving the rim, 0)
//   drop     : q = (-1..1 across, -1..1 along the streak, opacity)
//   stream   : q = (-1..1 across, time since leaving the nozzle, opacity)
//   foam     : q = (length along the ring, distance from the landing point, width)
//              or  (x, z, -radius) for a round patch
float waterOpacity(int type, vec3 q, float time) {
    if (type == SURF_FLAKE) {
        if (q.z > 0.0) return q.z * (1.0 - smoothstep(0.25, 1.0, length(q.xy)));                    // snow: soft disc
        return -q.z * (1.0 - smoothstep(0.80, 1.0, length(q.xy * vec2(1.0, 1.55 + 0.45 * q.x))));   // leaf, petal
    }
    if (type == SURF_DROPLET) return q.z * (1.0 - q.x * q.x) * (1.0 - q.y * q.y);
    if (type == SURF_STREAM) {
        // clear in the middle, brighter near the edges where it bends the light
        float x = abs(q.x);
        float edge = smoothstep(0.30, 0.80, x) * (1.0 - smoothstep(0.80, 1.0, x));
        float glint = smoothstep(0.55, 0.80, valueNoise(vec3(q.x * 1.5, (time - q.y) * 16.0, 3.0)));
        // further on it is torn into pieces, which travel with the water
        float pieces = 0.6 * valueNoise(vec3(q.x * 1.2, (time - q.y) * 19.0, 7.0)) + 0.4 * valueNoise(vec3(q.x * 2.5, (time - q.y) * 43.0, 8.0));
        float torn = smoothstep(0.20, 0.95, q.y);
        float whole = smoothstep(0.75 * torn - 0.25, 0.75 * torn + 0.10, pieces);
        return q.z * (0.18 * (1.0 - x * x) + 0.42 * edge + 0.35 * glint * (1.0 - x * x)) * whole;
    }
    if (type == SURF_WATERFALL) {
        // The pattern moves with the water: a drop that left the rim at the moment
        // (time - q.y) keeps its noise value. The sheet is closed at the rim and tears
        // into strands on the way down.
        float born = time - q.y;
        float strands = valueNoise(vec3(q.x * 13.0, born * 3.5, 2.0));
        float fine    = valueNoise(vec3(q.x * 42.0, born * 11.0, 9.0));
        float pulse   = valueNoise(vec3(q.x * 2.2, born * 2.0, 5.0));
        float n = 0.55 * strands + 0.30 * fine + 0.15 * pulse;
        float torn = smoothstep(0.02, 0.45, q.y);
        float cover = smoothstep(0.52 * torn, 0.52 * torn + 0.22, n);
        return cover * mix(0.50, 0.78, fine) * mix(0.75, 1.0, torn);
    }
    // foam: bubbles near the landing point, thin rings running away from it
    float away = q.z < 0.0 ? length(q.xy) : abs(q.y);
    float d = away / abs(q.z);
    float bubbles = 0.6 * valueNoise(vec3(q.xy * 16.0, time * 3.0)) + 0.4 * valueNoise(vec3(q.xy * 41.0, time * 5.0));
    float boiling = smoothstep(0.25 + 0.55 * d, 0.60 + 0.55 * d, bubbles);
    float wobble = 0.05 * valueNoise(vec3(q.x * 3.0, time, 1.0));
    float rings = smoothstep(0.75, 1.0, sin((away + wobble) * 55.0 - time * 14.0)) * 0.16;
    return clamp(0.80 * boiling + rings, 0.0, 1.0) * (1.0 - smoothstep(0.55, 1.0, d));
}

// Firework: q = (across, along the trail, brightness). White-hot head, coloured trail.
// rgb is added to the image, a = strength of the glow around it.
vec4 sparkLight(vec3 q, vec3 color) {
    float across = 1.0 - q.x * q.x, along = 0.5 + 0.5 * q.y;
    float light = 1.7 * q.z * across * along * along;
    vec3 c = mix(color, vec3(1.0), 0.55 * across * smoothstep(0.75, 1.0, along));
    return vec4(c * light, 0.75 * light);
}

// Light show: every lamp knows its place, the colour is a function of place and time.
// q.z = 1 wheel (q.x = angle 0..1, q.y = distance from the hub 0..1)    2 coaster (q.x = metres along the track)
//       3 tower (q.x = height 0..1, q.y = corner 0..1)                  4 canopy (as the wheel)
vec3 hue(float h) {
    vec3 c = clamp(abs(fract(h + vec3(0.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
    return c * c + 0.02;
}
float runner(float x, float tail) { return pow(1.0 - fract(x), tail); }      // bright head, fading tail

vec3 ledColor(vec3 q, float time) {
    const float ACT = 9.0;                                                   // seconds per figure
    float act = floor(time / ACT), t = time - act * ACT;
    float curtain = smoothstep(0.0, 0.7, t) * (1.0 - smoothstep(ACT - 0.7, ACT, t)); // dark between two figures
    float sparkle = hash13(vec3(q.xy * 97.0, 3.0));
    vec3 c;
    if (q.z < 1.5 || q.z > 3.5) {
        float figure = mod(act + (q.z > 3.5 ? 2.0 : 0.0), 4.0);
        if (figure < 0.5) c = hue(q.x + 0.45 * q.y - 0.12 * time);           // turning rainbow spiral
        else if (figure < 1.5) {                                             // rings from the hub to the rim
            float x = 1.6 * q.y - 0.55 * time;
            c = hue(0.13 * floor(x) + 0.5) * (0.06 + runner(-x, 1.6));
        } else if (figure < 2.5) {                                           // star with six rays
            float ray = smoothstep(0.35, 0.65, abs(fract(q.x * 6.0 + 0.10 * time) * 2.0 - 1.0));
            c = mix(vec3(1.0, 0.05, 0.30), vec3(1.0, 0.62, 0.12), ray) * mix(0.35, 1.0, ray);
        } else {                                                             // twinkling stars on blue
            float glint = pow(0.5 + 0.5 * sin(time * (1.5 + 2.0 * sparkle) + 40.0 * sparkle), 8.0);
            c = mix(vec3(0.03, 0.12, 0.75), vec3(1.0, 0.88, 0.62), glint);
        }
        c *= curtain;
    } else if (q.z < 2.5) {                                                  // comets chase each other
        c = hue(0.55 + 0.17 * sin(q.x * 0.021 - 0.25 * time)) * (0.13 + 1.1 * runner(time * 0.35 - q.x / 28.0, 5.0));
    } else {                                                                 // the tower fills up, then the light falls
        float beat = mod(time, 7.0), level = beat < 5.0 ? beat / 5.0 : 1.0 - (beat - 5.0) * (beat - 5.0) / 1.7;
        float lit = 1.0 - smoothstep(-0.015, 0.015, q.x - level), head = exp(-900.0 * (q.x - level) * (q.x - level));
        c = mix(vec3(0.02, 0.22, 1.0), vec3(0.50, 0.03, 1.0), q.x) * (0.05 + 0.75 * lit) + vec3(1.0, 0.9, 0.8) * head;
    }
    return c + 0.012;
}

// SEASONS: what lies on a surface - fallen leaves in autumn, snow in winter.
// Returns the colour (linear) and in a how much of the surface it covers. n = normal of the geometry.
uniform float uSnow;                                     // 1 = the object stands still and collects snow
vec4 seasonLayer(int type, vec3 P, vec3 n, vec3 eye, float px, inout float height, inout float gloss) {
    if (uSnow <= 0.0 || (uSeason.z <= 0.0 && uSeason.w <= 0.0)) return vec4(0.0);
    if ((type >= SURF_WATER && type <= SURF_CLOTH) || type >= SURF_SPARK) return vec4(0.0);
    if (n.y < 0.30 || dot(n, eye - P) < 0.0) return vec4(0.0);                                      // steep, or seen from below
    bool path = type == SURF_PAVING || type == SURF_ASPHALT;
    vec4 layer4 = vec4(0.0);
    if (uSeason.z > 0.0 && n.y > 0.85 && P.y < 0.6 && (type == SURF_GRASS || path || type == SURF_CONCRETE)) {
        float density = uSeason.z * (type == SURF_GRASS ? 0.85 : 0.10);
        vec2 cell = floor(P.xz / LEAF_CELL), q = P.xz - (cell + 0.5) * LEAF_CELL;
        float leaf = fallenLeaf(cell, density), fine = resolved(0.045, px);
        if (leaf >= 0.0 && openSky(P) > 0.5) {
            float a = leaf * 40.0;
            q += 0.028 * vec2(sin(a * 3.0), cos(a * 5.0));
            q = vec2(q.x * cos(a) - q.y * sin(a), q.x * sin(a) + q.y * cos(a)) / vec2(0.042, 0.026);
            float shape = 1.0 - smoothstep(0.85, 1.0 + 20.0 * px, length(q * vec2(1.0, 1.0 + 0.5 * q.x)));
            vec3 c = autumnLeaf(leaf) * (1.0 - 0.25 * (1.0 - smoothstep(0.05, 0.16, abs(q.y))));
            layer4 = vec4(pow(c, vec3(2.2)), mix(0.16, shape, fine));
        }
    }
    if (uSeason.w > 0.0) {
        float drift = 0.60 * valueNoise(P * 0.55) + 0.28 * valueNoise(ROTATE * P * 2.3) + 0.12 * valueNoise(ROTATE * (ROTATE * P) * 7.0);
        float amount = uSeason.w * smoothstep(0.38, 0.70, n.y + 0.22 * (drift - 0.5));
        if (path) amount *= 0.50;                                                                   // swept
        else if (P.y < 1.8 && n.y > 0.9 && (type == SURF_PLANKS || type == SURF_CONCRETE || type == SURF_METAL || type == SURF_WOOD)) amount *= 0.72;
        if (type == SURF_LEAF || type == SURF_FOLIAGE) amount *= 0.86;
        if (amount > 0.0) amount *= openSky(P);
        float cover = smoothstep(0.0, 0.16, 1.20 * amount - drift - 0.07 * layer(ROTATE * P, vec3(23.0), px) - 0.05 * layer(P.zxy, vec3(61.0), px));
        float bumps = layer(ROTATE * P, vec3(5.0), px), grains = layer(ROTATE * P, vec3(95.0), px);
        vec3 snow = vec3(0.74, 0.78, 0.85) * (1.0 + 0.05 * bumps + 0.05 * grains);
        float sparkle = hash13(floor(P * 210.0));
        snow *= 1.0 + 1.4 * step(0.992, sparkle) * resolved(0.006, px);
        layer4 = vec4(mix(layer4.rgb, snow, cover), max(layer4.a, cover));
        height = mix(height, 0.010 * bumps + 0.0010 * grains, cover) + 0.012 * cover;
        gloss *= 1.0 - 0.7 * cover;
    }
    return layer4;
}

// Size of one pixel on the surface (metres).
float pixelFootprint(vec3 q) { return max(length(dFdx(q)), length(dFdy(q))); }

// Direction along the surface in which f grows (f = any interpolated number)
vec3 surfaceGradient(vec3 N, vec3 P, float f) {
    vec3 dpx = dFdx(P), dpy = dFdy(P);
    vec3 r1 = cross(dpy, N), r2 = cross(N, dpx);
    return sign(dot(dpx, r1)) * (dFdx(f) * r1 + dFdy(f) * r2);
}

// BUMP MAPPING without tangent vectors (Mikkelsen 2010): the screen-space
// derivatives of the position and of the height give the surface gradient, and
// the normal is tilted against it:   N' = normalize(|det| N - grad h)
vec3 bumpNormal(vec3 N, vec3 P, float height) {
    vec3 dpx = dFdx(P), dpy = dFdy(P);
    float dhx = dFdx(height), dhy = dFdy(height);
    vec3 r1 = cross(dpy, N), r2 = cross(N, dpx);
    float det = dot(dpx, r1);
    vec3 grad = sign(det) * (dhx * r1 + dhy * r2);
    vec3 n = abs(det) * N - grad;
    float len = length(n);
    return len > 1e-12 ? n / len : N;
}
