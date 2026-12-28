// C++ parity oracle for Code/BF2/Sound and Code/BF2/Sound/SoundEngine.
// Runs the exact C++ formulas/state machines from Code/BF2/Sound on the same recorded
// vehicle rides and soldier walks as blood/pkg/sound/parity_main.blood, printing exact
// IEEE-754 hex bit patterns and tick-exact sound events.
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "Code/BF2/Platform/MsvcRand.h"
#include "Code/BF2/Math/Vec3.h"
#include "Code/BF2/Math/Mat4.h"

using dice::hfe::Vec3;
using dice::hfe::Mat4;

static uint32_t fbits(float v) {
    uint32_t u = 0;
    std::memcpy(&u, &v, sizeof(u));
    return u;
}

static inline Vec3 mkv(float x, float y, float z) { Vec3 v; v.x = x; v.y = y; v.z = z; return v; }
static inline float lenSq(const Vec3& v) { return v.x * v.x + v.y * v.y + v.z * v.z; }
static inline float len(const Vec3& v) { return std::sqrt(lenSq(v)); }
static inline Vec3 addv(const Vec3& a, const Vec3& b) { return mkv(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline Vec3 subv(const Vec3& a, const Vec3& b) { return mkv(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline Vec3 scalev(const Vec3& a, float s) { return mkv(a.x * s, a.y * s, a.z * s); }
static inline Vec3 crossv(const Vec3& a, const Vec3& b) {
    return mkv(b.z * a.y - b.y * a.z, b.x * a.z - a.x * b.z, a.x * b.y - b.x * a.y);
}
static inline float clampf(float value, float low, float high) {
    float v = value;
    if (value >= high) v = high;
    if (v < low) return low;
    return v;
}
static inline float clamp01(float v) {
    if (v < 0.0f) return 0.0f;
    if (v > 1.0f) return 1.0f;
    return v;
}
static inline int normalizeIfNeeded(Vec3& v) {
    const float ls = lenSq(v);
    if (std::fabs(ls - 1.0f) >= FLT_EPSILON) {
        if (std::fabs(ls) < FLT_EPSILON) {
            v = mkv(0.0f, 0.0f, 0.0f);
            return -20001;
        }
        const float inv = 1.0f / std::sqrt(ls);
        v.x *= inv; v.y *= inv; v.z *= inv;
    }
    return 0;
}

// Code/BF2/Math/Math.cpp smooth_in_out (client 32-bit path)
static float smooth_in_out(float current, float target, float* velocity, float smoothTime, float dt) {
    const float omega = 2.0f / smoothTime;
    const float x = omega * dt;
    const float expv = 1.0f / (1.0f + x + 0.47999999f * x * x + 0.235f * x * x * x);
    float change = current - target;
    if (std::fabs(change) < 0.000099999997f) change = 0.0f;
    const float temp = (*velocity + omega * change) * dt;
    *velocity = (*velocity - omega * temp) * expv;
    if (std::fabs(*velocity) < 0.000099999997f) *velocity = 0.0f;
    return target + (change + temp) * expv;
}

// Code/BF2/Game/Objects/Fx/ParticleTemplate.cpp Random::getRaw
struct EngineRandom {
    unsigned int m_seed = 0x759DC150u;
    static inline unsigned int lehmerStep(unsigned int x, unsigned int factor) {
        const unsigned int lo = (x & 0xFFFFu) * factor;
        const int hi = (static_cast<int>(x) >> 16) * static_cast<int>(factor);
        const int carry = static_cast<int>(lo >> 16) + hi;
        unsigned int r = (lo & 0xFFFFu)
                       + ((static_cast<unsigned int>(carry) & 0x7FFFu) << 16)
                       + static_cast<unsigned int>(carry >> 15);
        const int reduced = static_cast<int>(r - 0x7FFFFFFFu);
        return reduced < 0 ? r : static_cast<unsigned int>(reduced);
    }
    unsigned int getRaw() {
        m_seed = lehmerStep(m_seed, 24112u);
        m_seed = lehmerStep(m_seed, 26143u);
        return m_seed;
    }
};

// Code/BF2/Sound/SoundEngine/SoundEvaluator.cpp
struct EnvelopePoint { float x, yMin, yMax; };
struct SoundEvaluator {
    float m_xMin, m_xMax, m_yMin, m_yMax;
    bool m_randomize;
    std::vector<EnvelopePoint> m_points;
    std::vector<float> m_values;
    SoundEvaluator(float xMin, float xMax, float yMin, float yMax, bool randomize,
                   unsigned int count, const EnvelopePoint* pts)
        : m_xMin(xMin), m_xMax(xMax), m_yMin(yMin), m_yMax(yMax), m_randomize(randomize),
          m_points(pts, pts + count) { rebuild(); }
    void rebuild() {
        if (m_xMin > m_xMax) std::swap(m_xMin, m_xMax);
        if (m_yMin > m_yMax) std::swap(m_yMin, m_yMax);
        for (auto& p : m_points) {
            if (p.x < m_xMin) p.x = m_xMin; else if (p.x > m_xMax) p.x = m_xMax;
            if (p.yMin < m_yMin) p.yMin = m_yMin; else if (p.yMin > m_yMax) p.yMin = m_yMax;
            if (p.yMax < m_yMin) p.yMax = m_yMin; else if (p.yMax > m_yMax) p.yMax = m_yMax;
        }
        std::sort(m_points.begin(), m_points.end(),
                  [](const EnvelopePoint& a, const EnvelopePoint& b) { return a.x < b.x; });
        const int rows = m_randomize ? 64 : 1;
        m_values.assign(rows * m_points.size(), 0.0f);
        for (unsigned int i = 0; i < m_points.size(); ++i) m_values[i] = m_points[i].yMin;
        for (int row = 1; row < rows; ++row) {
            for (unsigned int i = 0; i < m_points.size(); ++i) {
                const float r = (float)bf2crt::rand() * 0.000030518509f;
                m_values[i + row * m_points.size()] = (m_points[i].yMax - m_points[i].yMin) * r + m_points[i].yMin;
            }
        }
    }
    float getValue(float x, int sample) const {
        const unsigned int count = (unsigned int)m_points.size();
        if (count == 0) return m_yMax;
        const int row = m_randomize ? (sample & 0x3F) : 0;
        const float* values = &m_values[row * count];
        const EnvelopePoint* points = &m_points[0];
        if (x <= points[0].x) return values[0];
        if (x >= points[count - 1].x) return values[count - 1];
        unsigned int i = 1;
        if (count <= 1) return values[0];
        while (!(x < points[i].x)) {
            if (++i >= count) return values[0];
        }
        const float x1 = points[i].x, x0 = points[i - 1].x, span = x1 - x0, y1 = values[i];
        if (std::fabs(span) > FLT_EPSILON) {
            const float y0 = values[i - 1];
            return (x - x0) / span * (y1 - y0) + y0;
        }
        return y1;
    }
};

// Code/BF2/Sound/SoundEngine/Sound.cpp + SoundObjectTemplate.cpp
struct SoundTemplate {
    int m_loopCount = 1;
    float m_minDistance = 1.0f, m_halfVolumeDistance = 0.0f, m_maxDistance = 0.0f, m_rolloff = 0.0f;
    bool m_is3d = true;
    float m_volume = 1.0f, m_pitch = 1.0f, m_reverbLevel = 1.0f, m_radius = 0.0f, m_globalEffectLevel = 1.0f;
    float rawVol = 1.0f, rawPitch = 1.0f, rawMin = 1.0f, rawHalf = 0.0f, rawRev = 1.0f, rawRad = 0.0f;
    float mulVol = 1.0f, mulPitch = 1.0f, mulMin = 1.0f, mulHalf = 1.0f, mulRev = 1.0f, mulRad = 1.0f;
    const SoundEvaluator* volEv = nullptr;
    const SoundEvaluator* pitchEv = nullptr;
    float maxDistCutoff = 0.02f;

    void recomputeDistances() {
        if (m_minDistance < 0.01f) m_minDistance = 0.01f;
        if (!(m_minDistance + 0.01f < m_halfVolumeDistance)) {
            m_halfVolumeDistance = 0.0f;
            m_rolloff = 1.0f;
        } else {
            const float v = m_volume * 0.51187199f;
            if (!(v > 1.1920929e-7f)) m_rolloff = 1.0f;
            else m_rolloff = m_minDistance / (m_halfVolumeDistance - m_minDistance) * (1.0f / v - 1.0f);
        }
        m_maxDistance = (1.0f / (maxDistCutoff * m_rolloff) - 1.0f / m_rolloff + 1.0f) * m_minDistance;
    }
    void setVolume(float v) { rawVol = v; m_volume = clamp01(v * mulVol); recomputeDistances(); }
    void setPitch(float p) { rawPitch = p; float s = p * mulPitch; m_pitch = s >= 0.01f ? s : 0.01f; }
    void setMinDistance(float d) { rawMin = d; m_minDistance = d * mulMin; recomputeDistances(); }
    void setHalfVolumeDistance(float v) {
        rawHalf = v;
        float forwarded = v;
        if (std::fabs(v) <= 0.00000011920929f) forwarded = (rawMin * mulMin) * 2.0f;
        m_halfVolumeDistance = forwarded * mulHalf;
        recomputeDistances();
    }
    void setReverbLevel(float r) { rawRev = r; m_reverbLevel = clamp01(r * mulRev); }
    void setRadius(float r) { rawRad = r; float s = r * mulRad; m_radius = s < 0.0f ? 0.0f : s; }
    void tweak(float v, float p, float md, float hv, float rv, float sr) {
        mulPitch = p; mulVol = v; mulRev = rv; mulMin = md; mulHalf = hv; mulRad = sr;
        setVolume(rawVol); setPitch(rawPitch); setMinDistance(rawMin);
        setHalfVolumeDistance(rawHalf); setReverbLevel(rawRev); setRadius(rawRad);
    }
};

int main() {
    bf2crt::srand(12345u);
    EngineRandom erng;

    // 1. SoundTemplate + SoundEvaluator
    EnvelopePoint volPts[3] = {{0.0f, 0.2f, 0.3f}, {0.5f, 0.7f, 0.85f}, {1.0f, 1.0f, 1.0f}};
    EnvelopePoint pitchPts[3] = {{0.0f, 0.7f, 0.75f}, {0.6f, 1.1f, 1.2f}, {1.0f, 1.6f, 1.8f}};
    SoundEvaluator volEv(0.0f, 1.0f, 0.0f, 1.0f, true, 3, volPts);
    SoundEvaluator pitchEv(0.0f, 1.0f, 0.1f, 3.0f, false, 3, pitchPts);

    SoundTemplate tmpl;
    tmpl.recomputeDistances();
    tmpl.setVolume(0.85f);
    tmpl.setPitch(1.05f);
    tmpl.setMinDistance(3.0f);
    tmpl.setHalfVolumeDistance(18.0f);
    tmpl.setRadius(1.5f);
    tmpl.volEv = &volEv;
    tmpl.pitchEv = &pitchEv;
    tmpl.tweak(0.9f, 1.0f, 1.2f, 1.1f, 0.8f, 1.0f);
    std::printf("TMPL %u %u %u %u\n",
                fbits(tmpl.m_minDistance), fbits(tmpl.m_halfVolumeDistance),
                fbits(tmpl.m_rolloff), fbits(tmpl.m_maxDistance));

    // 2. Recorded vehicle ride: 120 ticks
    bool esPlaying[4] = {true, true, true, true};
    unsigned int esFlags0 = 0x200u;
    std::printf("RIDE_START %u %u\n", 15u, esFlags0);

    float esLoad = 0.0f, esNoiseRpm = 0.0f, esAudioRpm = 0.0f, esSwayTime = 0.0f, esAudioVel = 0.0f;
    int esNoiseCd = 0, esLastGear = 0;
    float esScale[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    float esValues[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    const float swayFreqFirst = 80.0f, swayFreqLast = 35.0f;
    const float swayAmpFirst = 0.05f, swayAmpLast = 0.01f;
    const float swayTimeFirst = 0.7f, swayTimeLast = 0.7f;
    const float matTweak = 10.0f, rpmWheel = 0.06f, smoothTime = 0.1f;

    bool wheelPlaying = false;
    float wheelVal = 0.0f;

    unsigned int obsLastRay = 0u, obsPacked = 0u;
    float prevObs = 0.0f;
    int reverbPresetRoom = -800, reverbCurrentRoom = -800;
    bool windPlaying = false, windOn = true;
    float windFactor = 25.0f, windParam = 0.0f;

    struct VG { float vol = 1.0f, cur = 1.0f, tgt = 1.0f; } groups[8];
    bool muteStates[4] = {false, false, false, false};
    float engGroupVol[8] = {1,1,1,1,1,1,1,1};
    const float gain3d = 1.0f;

    for (int tick = 0; tick < 120; ++tick) {
        const float tf = (float)tick;
        const bool engineOn = tick < 105;
        const float throttle = tick < 40 ? 1.0f : (tick < 70 ? 0.6f : (tick < 105 ? 0.25f : 0.0f));
        const int gearIn = tick < 25 ? 1 : (tick < 55 ? 2 : (tick < 85 ? 3 : 2));
        float rpmSrc = tick < 50 ? (0.15f + tf * 0.015f)
                                 : (tick < 90 ? (0.9f - (tf - 50.0f) * 0.01f)
                                              : (0.5f - (tf - 90.0f) * 0.015f));
        if (rpmSrc < 0.0f) rpmSrc = 0.0f;
        const int mat = (tick >= 30 && tick < 45) ? -1 : ((tick >= 45 && tick < 55) ? -2 : 1);
        const Vec3 vel = mkv(tf * 0.25f, 0.0f, 2.0f);
        const float wallT = tf * 0.033333335f;

        // EngineSound::update (newStyleAudio = true)
        const float targetLoad = engineOn ? throttle : 0.0f;
        float delta = targetLoad - esLoad;
        if (delta < -0.2f) delta = -0.2f; else if (delta > 0.2f) delta = 0.2f;
        esLoad += delta;
        float r1 = 1.0f - esLoad; if (r1 < 0.0f) r1 = 0.0f; else if (r1 > 1.0f) r1 = 1.0f;
        esScale[1] = r1;
        float r2 = esLoad; if (r2 < 0.0f) r2 = 0.0f; else if (r2 > 1.0f) r2 = 1.0f;
        esScale[2] = r2;

        // updateAudioRpm
        const float rpm = std::fabs(rpmSrc);
        if (!engineOn || throttle == 0.0f) {
            esNoiseRpm = 0.0f;
        } else if (esNoiseCd <= 0) {
            const float amount = (0.1f * matTweak) * (6.5f / (rpm * 5.0f + 1.0f)) * rpmWheel;
            const float speedSq = lenSq(vel);
            const float low = amount * -0.30000001f;
            const float noiseDraw = static_cast<float>(((erng.getRaw() >> 7) | 1u) + 1u);
            esNoiseRpm = (amount - low) * noiseDraw * 0.000000059604645f + low;
            const float delayDraw = static_cast<float>(((erng.getRaw() >> 7) | 1u) + 1u);
            esNoiseCd = static_cast<int>((std::sqrt(speedSq) * 0.033333335f * 23.0f + 2.0f)
                                         * delayDraw * 0.000000059604645f);
            if (mat < 0 && mat != -2) esNoiseRpm += 0.30000001f;
        }
        --esNoiseCd;

        // updateSwayEffect
        const int gear = gearIn > 0 ? gearIn : 1;
        const int oldGear = esLastGear;
        int gearShiftPlayed = 0;
        if (gear != oldGear) {
            const float factor = static_cast<float>(gear - 1) * 0.2f;
            esLastGear = gear;
            esSwayTime = swayTimeFirst + factor * (swayTimeLast - swayTimeFirst);
            gearShiftPlayed = 1;
        } else {
            esSwayTime -= 0.033333335f;
        }
        float sway = 0.0f;
        if (esSwayTime >= 0.0f) {
            const float gv = static_cast<float>(gear);
            float amp = (swayAmpFirst + (swayAmpLast - swayAmpFirst) * gv) * esSwayTime;
            if (oldGear > gear) amp *= 0.5f;
            else amp *= engineOn ? 1.0f : 0.0f;
            const float freq = swayFreqFirst + (swayFreqLast - swayFreqFirst) * gv;
            const float phase = std::fmod(wallT, 6.2831855f) * 0.85000002f * freq;
            sway = std::sin(phase) * amp;
        }
        const float targetRpm = sway + esNoiseRpm + rpm;
        if (std::fabs(targetRpm - esAudioRpm) < 0.001f) {
            esAudioRpm = targetRpm;
            esAudioVel = 0.0f;
        } else {
            esAudioRpm = smooth_in_out(esAudioRpm, targetRpm, &esAudioVel, smoothTime, 0.033333335f);
        }
        float val = esAudioRpm / 1.1f;
        if (val < 0.0f) val = 0.0f; else if (val > 1.0f) val = 1.0f;
        if (std::fabs(val) < 0.000099999997f) val = 0.0f;
        esValues[0] = esValues[1] = esValues[2] = val;

        // WheelSound::update
        const float rotSpeed = tick < 10 ? (tf * 0.12f)
                                         : (tick < 95 ? (1.2f + (tf - 10.0f) * 0.15f)
                                                      : ((120.0f - tf) * 0.02f));
        float wv = std::fabs(0.057295777f * rotSpeed);
        if (wv < 0.0f) wv = 0.0f; else if (wv > 1.0f) wv = 1.0f;
        wheelVal = wv;
        int wcode = 0;
        if (wheelPlaying) {
            if (wheelVal < 0.02f) { wheelPlaying = false; wcode = 2; }
        } else if (wheelVal > 0.050000001f) {
            wheelPlaying = true; wcode = 1;
        }

        // Distance delay, culling, air absorption, obstruction
        const Vec3 srcPos = mkv(2.0f + tf * 0.8f, 1.5f, 0.0f);
        const Vec3 listenerPos = mkv(0.0f, 1.5f, 0.0f);
        const float dist = len(subv(srcPos, listenerPos));
        int delay = 0;
        if (dist > 5.0f) {
            const float scaled = (dist - 5.0f) * 1.0f * 0.002915452f;
            delay = (int)std::floor((double)(scaled * 30.0f));
        }
        int cull = 0;
        if (dist >= 5.0f && dist > tmpl.m_minDistance) {
            if (tmpl.m_maxDistance <= dist) cull = 1;
            else if (tmpl.m_volume / ((dist - tmpl.m_minDistance) * tmpl.m_rolloff / tmpl.m_minDistance + 1.0f) < 0.003f) cull = 1;
        }
        float air = 0.0f;
        if (dist > 15.0f) {
            if (dist >= 30.0f) air = 0.9f;
            else air = 0.9f * (dist - 15.0f) / (30.0f - 15.0f);
        }

        // BfSound::evaluate obstruction
        const bool blocked = tick >= 40 && tick < 80;
        float rawObs = 0.0f;
        {
            Vec3 d0 = subv(srcPos, listenerPos);
            float rad = tmpl.m_radius <= 0.0f ? 0.05f : tmpl.m_radius;
            const float odist = std::sqrt(lenSq(d0)) - rad - 0.2f;
            if (odist > 0.0f) {
                if (obsPacked && (obsPacked >> 16)) {
                    obsPacked = (((obsPacked >> 16) - 1) << 16) | (obsPacked & 0xFFFFu);
                    rawObs = static_cast<float>(obsPacked & 0xFFFFu) * 1.5259022e-05f;
                } else {
                    obsPacked = 0;
                    Vec3 n = d0; normalizeIfNeeded(n);
                    Vec3 from0 = addv(listenerPos, scalev(n, 0.2f));
                    const bool near = odist <= 40.0f;
                    const unsigned int rc = near ? 3u : 1u;
                    const unsigned int start = obsLastRay;
                    unsigned int i = rc > 1u ? start : 0u;
                    const unsigned int end = start + rc;
                    for (; i < end; ++i) {
                        unsigned int ray = i % rc;
                        if (!blocked) { obsLastRay = ray; break; }
                    }
                    if (i == end) {
                        const float bdist = len(subv(mkv(5.0f, 1.5f, 0.0f), from0));
                        const float invR = 1.0f / 2.0f;
                        const float rem = (odist - bdist) * invR;
                        const float a1 = std::atan2(bdist * invR, 1.0f);
                        const float a2 = std::atan2(rem, 1.0f);
                        rawObs = clampf((1.0f - (a1 + a2) * 0.31830987f) * 0.8f, 0.0f, 1.0f);
                    }
                    float dd = odist >= 1000.0f ? 1000.0f : odist;
                    unsigned int frames = static_cast<unsigned int>(static_cast<int>(std::exp(dd * 0.01f + 1.0f)));
                    if (frames > 15u) frames = 15u;
                    obsPacked = (frames << 16) | (static_cast<unsigned int>(static_cast<int>(rawObs * 65535.0f)) & 0xFFFFu);
                }
            }
        }
        float obs = prevObs;
        float od = rawObs - obs;
        if (od >= 0.1f) od = 0.1f;
        if (!(od >= -0.1f)) od = -0.1f;
        obs = (obs + od) * tmpl.m_globalEffectLevel;
        prevObs = obs;
        const float obsGain = clamp01(1.0f - 0.85f * (0.0f + obs));

        // Reverb 3-ray probe + setRoomLevel
        const bool indoors = tick >= 50 && tick < 85;
        float lrev = 0.0f;
        if (indoors) {
            const float c1 = 5.5f - 1.5f;
            const float c = (6.0f - 1.5f + c1) * 0.5f;
            const float h = clampf(1.5f - 0.0f + c, 0.0f, 15.0f);
            lrev = 0.5f * h / ((1.0f - 0.98f) * 15.0f + 0.98f * h);
        }
        int mb = !(lrev > 0.0000099999997f) ? -10000 : static_cast<int>(std::log10(lrev) * 2000.0f);
        int room = reverbPresetRoom + mb;
        if (room < -10000) room = -10000; else if (room > 0) room = 0;
        reverbCurrentRoom = room;

        // Wind
        windParam = clampf(len(vel) / windFactor, 0.0f, 1.0f);
        int windAct = 0;
        if (windOn != windPlaying) { windPlaying = windOn; windAct = windOn ? 1 : -1; }

        // Rpm1 volume & pitch
        const int rowS = (int)std::floor(esValues[1]) + tick;
        const float rpm1Vol = engGroupVol[0] * (volEv.getValue(esValues[1], rowS) * esScale[1] * tmpl.m_volume);
        float rpm1Pitch = pitchEv.getValue(esValues[1], rowS) * tmpl.m_pitch;
        if (rpm1Pitch >= 2.0f) rpm1Pitch = 2.0f;
        if (!(rpm1Pitch >= 0.3f)) rpm1Pitch = 0.3f;
        const float finalGain = clamp01(rpm1Vol * gain3d) * obsGain;

        std::printf("RIDE %d %d %d %d %d %d %d %u %u %u %u %u %u %u %u %u\n",
                    tick, gearShiftPlayed, wcode, delay, cull, reverbCurrentRoom, windAct,
                    fbits(val), fbits(rpm1Vol), fbits(rpm1Pitch), fbits(finalGain),
                    fbits(wheelVal), fbits(air), fbits(rawObs), fbits(lrev), fbits(windParam));
    }

    // 3. Recorded soldier walk + swim + ladder + voice ducking + music + triggers: 90 ticks
    int ssSlots[9] = {-1, -1, -1, -1, 40, 41, 42, 43, 44};
    int ssLastMat = -1;
    bool ssPhaseLatch = true;

    int mpState = 0;
    bool mpPlaying = false, mpRunning = false, mpFading = false;
    float mpFade = 1.0f, mpFadeSecs = 0.0f, mpGain = 0.0f;
    int mpFadeMs = 0, mpVolMilli = 0;
    std::string mpFile;

    struct Zone { int id; Vec3 pos; float minDist; float radius; };
    std::vector<Zone> zones = {{10, mkv(0,0,0), 50.0f, 0.0f}, {20, mkv(10,0,0), 15.0f, 5.0f}};
    std::sort(zones.begin(), zones.end(), [](const Zone& a, const Zone& b) { return b.minDist < a.minDist; });
    float smoothVal = 1.0f;
    const float smoothSpd = 0.08f;

    bool tinActive = false;
    int tinStart = 0, tinEnd = -1;
    float tinVol = 0.0f, tinT = 0.0f, tinLevel = 0.0f, tinFadeAt = 0.0f;
    SoundEvaluator* tinEv = nullptr;

    for (int tick = 0; tick < 90; ++tick) {
        const float tf = (float)tick;
        const float animT = (float)(tick % 10) * 0.1f;
        const int pose = tick < 25 ? 0 : (tick < 40 ? 1 : (tick < 55 ? 2 : (tick < 70 ? 0 : 3)));
        const bool sprinting = (tick >= 8 && tick < 25) || (tick >= 80 && tick < 90);
        const bool onLadder = tick >= 55 && tick < 70;
        const int mat = tick < 15 ? 10 : (tick < 30 ? 20 : (tick < 55 ? 30 : 40));
        int mslots[4];
        if (onLadder) { mslots[0]=600; mslots[1]=601; mslots[2]=602; mslots[3]=603; }
        else if (mat == 10) { mslots[0]=100; mslots[1]=-1; mslots[2]=-2; mslots[3]=-1; }
        else { mslots[0]=mat*10; mslots[1]=mat*10+1; mslots[2]=mat*10+2; mslots[3]=mat*10+3; }
        const Vec3 spd = (tick >= 75 && tick < 80) ? mkv(0.02f, 0.0f, 0.0f) : mkv(3.5f, 0.0f, 0.0f);

        int startedWind = 0;
        if (tick < 5 && !((tick < 3 ? 0.0f : 0.5f) > FLT_EPSILON)) startedWind = 1;
        const float speedMag = len(spd);
        const int effMat = onLadder ? 6600 : mat;
        if (effMat != ssLastMat) {
            for (int i = 0; i < 4; ++i) ssSlots[i] = -1;
            ssLastMat = effMat;
            for (int i = 0; i < 4; ++i) {
                if (mslots[i] >= 0) ssSlots[i] = mslots[i];
                else if (mslots[i] == -2) ssSlots[i] = -1;
                else if (i != 0) ssSlots[i] = ssSlots[0];
            }
        }
        const bool phase = 0.5f * 1.0f > animT;
        int playedSlot = -1, outMat = -1;
        float posX = 0.0f;
        if (speedMag >= 0.1f) {
            if (phase != ssPhaseLatch) {
                outMat = effMat;
                int si = -1;
                if (pose == 0) si = sprinting ? 3 : 0;
                else if (pose == 1) si = 1;
                else if (pose == 2) si = 2;
                else if (pose == 3) si = sprinting ? 7 : 6;
                if (si >= 0 && ssSlots[si] >= 0) {
                    playedSlot = si;
                    if (pose == 3) posX = ssPhaseLatch ? -0.05f : 0.05f;
                }
            }
        } else if (pose == 3 && phase != ssPhaseLatch && ssSlots[8] >= 0) {
            playedSlot = 8;
            posX = ssPhaseLatch ? -0.05f : 0.05f;
        }
        ssPhaseLatch = phase;

        // Voice message ducking
        if (tick >= 20 && tick < 35) muteStates[3] = true;
        const bool s0 = muteStates[0], s1 = muteStates[1], s2 = muteStates[2], s3 = muteStates[3];
        groups[0].tgt = (s2 || s1) ? 0.0f : s3 ? 0.125f : s0 ? 0.25f : 1.0f;
        groups[1].tgt = s1 ? 0.0f : s0 ? 0.25f : 1.0f;
        groups[2].tgt = (s2 || s1) ? 0.0f : s0 ? 0.25f : 1.0f;
        groups[3].tgt = s1 ? 0.0f : s0 ? 0.25f : 1.0f;
        for (int g = 0; g < 8; ++g) {
            float cur = groups[g].cur, tgt = groups[g].tgt;
            if (cur <= tgt) {
                if (cur < tgt) { float nx = cur + 0.06666667f; if (tgt < nx) nx = tgt; groups[g].cur = nx; }
            } else {
                float nx = cur - 0.06666667f; if (tgt >= nx) nx = tgt; groups[g].cur = nx;
            }
            engGroupVol[g] = clamp01(groups[g].vol * groups[g].cur);
        }
        muteStates[3] = false; muteStates[0] = false;

        // Music transitions
        auto stopMusic = [&](float f) {
            if (mpRunning) {
                if (f > 0.0f) mpFadeMs = (int)(f * 1000.0f);
                else { mpRunning = false; mpFading = false; mpFade = 1.0f; mpFadeSecs = 0.0f; mpFadeMs = 0; mpGain = 0.0f; }
            }
            mpPlaying = false;
        };
        auto startTrack = [&](const char* name, int newState) {
            stopMusic(0.0f);
            mpFile = name;
            mpPlaying = true;
            mpVolMilli = (int)(engGroupVol[1] * 1000.0f);
            mpRunning = true; mpFading = false; mpFade = 1.0f; mpFadeSecs = 0.0f; mpFadeMs = 0;
            mpGain = (float)mpVolMilli * 0.001f;
            mpState = newState;
        };
        if (tick == 5) startTrack("menu.ogg", 1);
        else if (tick == 30) { stopMusic(0.0f); startTrack("gaza.ogg", 2); }
        else if (tick == 60) { stopMusic(5.0f); mpState = 0; }
        if (mpRunning) {
            if (mpFading) {
                mpFade -= 0.0099999998f / mpFadeSecs;
                if (mpFade <= 0.0f) { mpRunning = false; mpFading = false; mpGain = 0.0f; }
            } else if (mpFadeMs > 0) {
                mpFading = true;
                mpFadeSecs = (float)mpFadeMs * 0.001f;
            }
            if (mpRunning) mpGain = (float)mpVolMilli * 0.001f * mpFade;
        }

        // Trigger zone + ambient smoother + tinnitus
        const Vec3 lpos = mkv(tf * 0.5f, 1.0f, 0.0f);
        int tid = -1;
        for (int i = (int)zones.size() - 1; i >= 0; --i) {
            const float dx = lpos.x - zones[i].pos.x, dy = lpos.y - zones[i].pos.y, dz = lpos.z - zones[i].pos.z;
            const float r = zones[i].minDist;
            if (r * r > dz * dz + dy * dy + dx * dx) {
                if (zones[i].radius == 0.0f || zones[i].radius >= std::fabs(zones[i].pos.y - lpos.y)) {
                    tid = zones[i].id;
                    break;
                }
            }
        }
        const float tfade = (tid == -1) ? 1.0f : 4.0f;
        const float smTgt = (tick >= 40 && tick < 60) ? 0.98f : 0.0f;
        {
            const float gap = smTgt - smoothVal;
            if (std::fabs(gap) >= 0.0000099999997f && (gap > 0.0f || gap < 0.0f)) {
                float mv = 1.0f * smoothSpd * gap;
                if (gap <= 0.0f) { if (!(gap < mv)) mv = gap; }
                else { if (gap < mv) mv = gap; }
                smoothVal += mv;
                if (std::fabs(smoothVal) < 0.001f) smoothVal = 0.0f;
            }
        }
        if (tick == 10) {
            const float attack = 0.5f, hold = 1.0f, rel = 1.0f, vol = 0.8f;
            const float ae = attack + hold, tot = rel + ae, inv = 1.0f / tot;
            EnvelopePoint pts[4] = {{0.0f,0.0f,0.0f},{inv*attack,1.0f,0.0f},{inv*ae,1.0f,0.0f},{1.0f,0.0f,0.0f}};
            delete tinEv;
            tinEv = new SoundEvaluator(0.0f, 1.0f, 0.0f, 1.0f, false, 4, pts);
            int frames = (int)(tot * 30.0f); if (frames < 20) frames = 20;
            tinActive = true; tinStart = tick; tinEnd = tick + frames; tinVol = vol; tinT = 0.0f; tinLevel = 0.0f; tinFadeAt = -1.0f;
        }
        if (tinEnd >= 0) {
            const float t = (float)((double)(tick - tinStart) / (double)(tinEnd - tinStart));
            tinT = t;
            if (tinFadeAt >= 0.0f && t > tinFadeAt) tinT = tinFadeAt;
            const float v = tinEv->getValue(tinT, 0);
            tinLevel = v * tinVol;
            if (v <= FLT_EPSILON && tick > tinStart) { tinActive = false; tinEnd = -1; tinLevel = 0.0f; }
        }

        std::printf("WALK %d %d %d %d %u %u %u %d %u %d %u %u %u\n",
                    tick, playedSlot, outMat, startedWind, fbits(posX),
                    fbits(engGroupVol[0]), fbits(engGroupVol[2]), mpState, fbits(mpGain),
                    tid, fbits(tfade), fbits(smoothVal), fbits(tinLevel));
    }
    delete tinEv;
    return 0;
}
