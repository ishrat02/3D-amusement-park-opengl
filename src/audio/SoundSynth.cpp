#include "audio/SoundSynth.h"

namespace {
const float DT = 1.0f / SoundSynth::RATE;

float lowPassFactor(float hz)  { return 1.0f - std::exp(-TWO_PI * hz * DT); }
float bandPassFactor(float hz) { return 2.0f * std::sin(PI * hz * DT); }
float decay(float t, float seconds) { return std::exp(-t / seconds); }

// Advances a phase (0..1) and returns the sine
float sine(float& phase, float hz) {
    phase += hz * DT;
    phase -= std::floor(phase);
    return std::sin(TWO_PI * phase);
}
} // namespace

float SoundSynth::noise() {              // xorshift random generator
    m_seed ^= m_seed << 13;
    m_seed ^= m_seed >> 17;
    m_seed ^= m_seed << 5;
    return (float)m_seed * (2.0f / 4294967296.0f) - 1.0f;
}

void SoundSynth::startBird(Bird& b) {
    b.time = 0.0f;
    b.notes = 2 + (int)(random() * 5.0f);
    b.length = 0.05f + 0.09f * random();
    b.gap = 0.04f + 0.08f * random();
    b.from = 2400.0f + 2200.0f * random();
    b.to = b.from * (0.72f + 0.65f * random());
    b.pan = random();
    b.volume = 0.25f + 0.75f * random() * random();
}

void SoundSynth::render(short* stereo, int frames, const SoundScene& target) {
    if (m_first) {
        m_first = false;
        m_steps = target.steps; m_whistles = target.whistles; m_chimes = target.chimes;
        m_bangs = target.bangs; m_clanks = target.clanks; m_bumps = target.bumps;
    }
    if (target.bumps != m_bumps) { m_bumps = target.bumps; m_bumpTime = 0.0f; m_bumpVolume = target.bump; }
    // ---- events since the last block ----
    if (target.steps != m_steps) { m_steps = target.steps; m_stepTime = 0.0f; m_stepVolume = 0.6f + 0.4f * random(); }
    if (target.whistles != m_whistles) { m_whistles = target.whistles; m_whistleTime = 0.0f; }
    if (target.chimes != m_chimes) { m_chimes = target.chimes; m_chimeTime = 0.0f; }

    if (target.bangs != m_bangs) {
        m_bangs = target.bangs;
        Bang& b = m_bang[m_bangs % 6];
        b.time = 0.0f;
        b.volume = target.bang;
    }
    if (target.clanks != m_clanks) {
        m_clanks = target.clanks;
        m_clankTime = 0.0f;
        m_clankVolume = target.clank;
        m_clankPitch = 0.85f + 0.35f * random();
    }

    const float THUMP = lowPassFactor(190.0f), DEEP = lowPassFactor(38.0f);
    const float SMOOTH = lowPassFactor(6.0f), BUMP = lowPassFactor(260.0f);
    const float WIND = lowPassFactor(260.0f), GUST = lowPassFactor(0.25f), RUSH = lowPassFactor(420.0f);
    const float WATER_LOW = lowPassFactor(1700.0f), WATER_HIGH = lowPassFactor(450.0f);
    const float RUMBLE = lowPassFactor(210.0f), SUBSONIC = lowPassFactor(55.0f), ROAR = bandPassFactor(420.0f), CATCH = bandPassFactor(1900.0f);
    const float WHOOSH = bandPassFactor(330.0f), CHUFF = bandPassFactor(520.0f);
    const float STEP_STONE = lowPassFactor(1500.0f), STEP_GRASS = lowPassFactor(900.0f), STEP_HIGH = lowPassFactor(280.0f);

    SoundScene& s = m_now;
    for (int n = 0; n < frames; ++n) {
        m_time += DT;
        if (m_time > 1000.0f) m_time -= 1000.0f;

        // ---- volumes follow the target smoothly (jumps would be heard as clicks) ----
        auto follow = [&](float& value, float wanted) { value += SMOOTH * (wanted - value); };
        auto followEars = [&](Ears& value, const Ears& wanted) { follow(value.left, wanted.left); follow(value.right, wanted.right); };
        follow(s.master, target.master);
        follow(s.wind, target.wind);
        follow(s.rush, target.rush);
        follow(s.birds, target.birds);
        follow(s.crickets, target.crickets);
        followEars(s.fountain, target.fountain);
        followEars(s.coaster, target.coaster);
        followEars(s.train, target.train);
        followEars(s.pirate, target.pirate);
        follow(s.coasterSpeed, target.coasterSpeed);
        follow(s.trainSpeed, target.trainSpeed);

        float left = 0.0f, right = 0.0f;
        auto add = [&](float value, const Ears& e) { left += value * e.left; right += value * e.right; };
        auto pan = [&](float value, float p) { left += value * (1.0f - 0.8f * p); right += value * (0.2f + 0.8f * p); };

        // ---- wind: dark noise, slowly changing strength ----
        float gust = clampf(0.55f + 22.0f * m_windGust.run(noise(), GUST) * 6.0f, 0.15f, 1.3f);
        pan(0.22f * s.wind * gust * gust * m_windLow2.run(m_windLow.run(noise(), WIND), WIND), 0.5f);
        pan(0.8f * s.rush * m_rushLow2.run(m_rushLow.run(noise(), RUSH), RUSH), 0.5f);

        // ---- birds: short whistles gliding from one pitch to another ----
        for (int i = 0; i < 3; ++i) {
            Bird& b = m_birds[i];
            float period = b.length + b.gap;
            if (b.time > b.notes * period) {
                if (s.birds > 0.02f && random() < 0.22f * DT) startBird(b);
                continue;
            }
            float t = std::fmod(b.time, period) / b.length;
            if (t < 1.0f) pan(0.10f * s.birds * b.volume * std::sin(PI * t) * sine(b.phase, lerpf(b.from, b.to, t)), b.pan);
            b.time += DT;
        }
        // ---- crickets: a high tone in groups of three pulses ----
        if (s.crickets > 0.001f) {
            for (int i = 0; i < 2; ++i) {
                float t = std::fmod(m_time * (i ? 1.45f : 1.7f), 1.0f);
                float pulse = t < 0.30f ? std::sin(PI * t * 10.0f) : 0.0f;
                pan(0.030f * s.crickets * pulse * pulse * sine(m_cricket[i], i ? 4150.0f : 4480.0f), i ? 0.15f : 0.9f);
            }
        }

        // ---- fountain: bright noise + single drops ----
        if (s.fountain.left + s.fountain.right > 0.001f) {
            float water = m_waterLow2.run(m_waterLow.run(noise(), WATER_LOW), WATER_LOW);
            water -= m_waterHigh.run(water, WATER_HIGH);
            if (random() < 45.0f * DT) { m_dropVolume = 0.35f * random(); m_dropStep = 700.0f + 1900.0f * random(); }
            m_dropVolume *= 0.9975f;
            m_dropStep *= 1.00012f;
            add(0.22f * water + 0.22f * m_dropVolume * sine(m_dropPhase, m_dropStep), s.fountain);
        }

        // ---- roller coaster: rumbling, rail joints, chain lift ----
        if (s.coaster.left + s.coaster.right > 0.001f) {
            float v = s.coasterSpeed, fast = clampf(v / 20.0f, 0.0f, 1.4f);
            float white = noise();
            // (what lies below 55 Hz is removed: small loudspeakers cannot play it)
            float rumble = m_rumble2.run(m_rumble.run(white, RUMBLE), RUMBLE);
            rumble -= m_subsonic.run(rumble, SUBSONIC);
            float value = 2.4f * fast * rumble + 0.10f * fast * fast * m_roar.run(white, ROAR, 0.6f);
            m_jointDistance += v * DT;
            if (m_jointDistance > 2.4f) { m_jointDistance -= 2.4f; m_jointVolume = 0.35f * minf(fast * 2.0f, 1.0f); }
            m_jointVolume *= 0.9965f;
            value += m_jointVolume * white * 0.5f;
            if (target.coasterClimbs) {
                m_catchTime += DT;
                if (m_catchTime > 0.13f) { m_catchTime = 0.0f; m_catchVolume = 1.0f; }
            }
            m_catchVolume *= 0.9972f;
            value += 0.22f * m_catchBand.run(m_catchVolume * white, CATCH, 0.12f);
            add(value, s.coaster);
        }

        // ---- pirate ship: air pushed aside by the hull ----
        if (s.pirate.left + s.pirate.right > 0.001f) add(0.35f * m_whoosh.run(noise(), WHOOSH, 0.7f), s.pirate);

        // ---- train: four puffs of steam per turn of the wheel, rumbling, whistle ----
        if (s.train.left + s.train.right > 0.001f) {
            m_chuffDistance += s.trainSpeed * DT;
            if (m_chuffDistance > 0.85f) { m_chuffDistance -= 0.85f; m_chuffVolume = 1.0f; }
            m_chuffVolume *= 0.99972f;
            float value = 0.40f * m_chuff.run(m_chuffVolume * noise(), CHUFF, 0.9f)
                        + 2.2f * minf(s.trainSpeed / 6.0f, 1.0f) * m_trainRumble.run(noise(), RUMBLE) * 0.5f;
            if (m_whistleTime < 1.5f) {
                float e = minf(m_whistleTime * 12.0f, 1.0f) * minf((1.5f - m_whistleTime) * 5.0f, 1.0f);
                float bend = 1.0f - 0.05f * decay(m_whistleTime, 0.08f);
                value += e * (0.10f * sine(m_whistlePhase[0], 622.0f * bend) + 0.09f * sine(m_whistlePhase[1], 740.0f * bend)
                            + 0.08f * sine(m_whistlePhase[2], 932.0f * bend) + 0.02f * noise());
            }
            add(value, s.train);
        }
        m_whistleTime += DT;

        // ---- footsteps: a soft scuff that swells and fades, no hard impact ----
        if (m_stepTime < 0.4f) {
            float a = target.stepOnStone ? STEP_STONE : STEP_GRASS;
            float scuff = m_stepLow2.run(m_stepLow.run(noise(), a), a);
            scuff -= m_stepHigh.run(scuff, STEP_HIGH);           // without the low part that sounds like a knock
            float swell = minf(m_stepTime / 0.018f, 1.0f);
            float value = 0.18f * m_stepVolume * swell * swell * decay(m_stepTime, target.stepOnStone ? 0.035f : 0.055f) * scuff;
            pan(value, m_steps % 2 ? 0.42f : 0.58f);
            m_stepTime += DT;
        }
        // ---- fireworks: a dull thump far away, then the crackling of the sparks ----
        for (int i = 0; i < 6; ++i) {
            Bang& b = m_bang[i];
            if (b.time > 2.4f) continue;
            float thump = b.low2.run(b.low.run(noise(), THUMP), THUMP);
            thump -= b.sub.run(thump, DEEP);
            float value = 3.2f * thump * minf(b.time / 0.012f, 1.0f) * (decay(b.time, 0.16f) + 0.25f * decay(b.time, 0.6f));
            if (b.time > 0.35f && random() < 70.0f * DT) b.crackle = random();
            b.crackle *= 0.988f;
            value += 0.05f * b.crackle * noise() * decay(b.time, 0.8f);
            add(value, b.volume);
            b.time += DT;
        }
        // ---- can: short ringing of thin metal (tones that do not fit together) ----
        if (m_clankTime < 0.5f) {
            float value = 0.5f * sine(m_clankPhase[0], 1130.0f * m_clankPitch) * decay(m_clankTime, 0.050f)
                        + 0.4f * sine(m_clankPhase[1], 2370.0f * m_clankPitch) * decay(m_clankTime, 0.035f)
                        + 0.3f * sine(m_clankPhase[2], 3890.0f * m_clankPitch) * decay(m_clankTime, 0.022f)
                        + 0.5f * noise() * decay(m_clankTime, 0.008f);
            pan(0.10f * m_clankVolume * minf(m_clankTime * 900.0f, 1.0f) * value, 0.5f);
            m_clankTime += DT;
        }
        // ---- bumper cars: rubber against rubber, soft and dull ----
        if (m_bumpTime < 0.5f) {
            float value = m_bumpLow2.run(m_bumpLow.run(noise(), BUMP), BUMP);
            value -= m_bumpSub.run(value, SUBSONIC);
            float swell = minf(m_bumpTime / 0.014f, 1.0f);
            add(0.55f * swell * swell * decay(m_bumpTime, 0.060f) * value, m_bumpVolume);
            m_bumpTime += DT;
        }
        // ---- chime: two bell tones ----
        if (m_chimeTime < 1.6f) {
            float t2 = m_chimeTime - 0.11f;
            float value = 0.09f * sine(m_chimePhase[0], 1319.0f) * decay(m_chimeTime, 0.22f) * minf(m_chimeTime * 400.0f, 1.0f);
            if (t2 > 0.0f) value += 0.09f * sine(m_chimePhase[1], 1760.0f) * decay(t2, 0.35f) * minf(t2 * 400.0f, 1.0f);
            pan(value, 0.5f);
            m_chimeTime += DT;
        }

        // soft limiting: x / (1 + |x|) never exceeds 1
        left *= 1.5f * s.master;
        right *= 1.5f * s.master;
        stereo[2 * n]     = (short)(32000.0f * left / (1.0f + std::fabs(left)));
        stereo[2 * n + 1] = (short)(32000.0f * right / (1.0f + std::fabs(right)));
    }
}
