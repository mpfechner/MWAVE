/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OASE) */
/* OASE's materials, traced pixel by pixel and kept as images at the resolution the screen needs:
 *   the face   LIGHT: brushed aluminium, a warm champagne silver - its grain running across, so the lamp's reflection
 *              stretches into soft vertical streaks and shows only where the metal is smoother; the fields printed
 *              into it in night indigo (the brushing still shows through the thin ink).
 *              DARK: black anodised aluminium - a fine bead-blasted satin, its sheen broad and low; the fields a shade
 *              deeper, a breath of blue in them.
 *              Both: fingerprints show in the sheen as oil does, hands polished it round the busy knobs, dust lies on it
 *              (between the parts - the parts are drawn later, over it).
 *   the knobs  a black knurled skirt with a cream cap, as on big analog polysynths: the skirt's ribs catch the lamp
 *              one by one, the cap a soft glossy dome; each knob a shade different, the busy ones polished and nicked,
 *              the cap a little yellowed; the still ones dusty.
 *   the keys   small round black buttons, slightly domed, in a collar. */
#include "Art.h"
#include <cmath>
#include <map>
#include <thread>

using juce::Colour;
using juce::Image;

namespace {
constexpr float PI = 3.14159265f;
inline juce::uint32 hash2(int x, int y, juce::uint32 seed)
{
    juce::uint32 h = (juce::uint32)x * 374761393u + (juce::uint32)y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
inline float hf(juce::uint32 h) { return (float)(h & 0xffffff) / 16777216.0f; }
float vnoise(float x, float y, juce::uint32 seed)
{
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - (float)xi, fy = y - (float)yi;
    fx = fx * fx * (3.0f - 2.0f * fx); fy = fy * fy * (3.0f - 2.0f * fy);
    float a = hf(hash2(xi, yi, seed)), b = hf(hash2(xi + 1, yi, seed)), c = hf(hash2(xi, yi + 1, seed)), d = hf(hash2(xi + 1, yi + 1, seed));
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
inline float smooth(float a, float b, float x) { float t = juce::jlimit(0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3 - 2 * t); }
inline juce::uint8 c8(float v) { return (juce::uint8)juce::jlimit(0, 255, (int)std::lround(v)); }
struct Rng {
    juce::uint32 s;
    explicit Rng(juce::uint32 seed) : s(seed | 1u) {}
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) / 16777216.0f; }
    float bi() { return next() * 2.0f - 1.0f; }
};
struct V3 { float x, y, z; };
inline V3 norm3(V3 a) { float l = std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); return { a.x / l, a.y / l, a.z / l }; }
inline float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
std::map<juce::uint64, Image> &cache() { static std::map<juce::uint64, Image> c; return c; }

/* a zone's signed distance (a rounded box): < 0 inside */
inline float zoneDist(const dr_art::Zone &z, float fx, float fy)
{
    float hx2 = z.r.getWidth() * 0.5f - z.radius, hy2 = z.r.getHeight() * 0.5f - z.radius;
    float qx = std::abs(fx - z.r.getCentreX()) - hx2, qy = std::abs(fy - z.r.getCentreY()) - hy2;
    float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
    return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - z.radius;
}
/* (smooth union of the fields: where two meet, they flow into each other in a soft waist) */
inline float smin(float a, float b, float k)
{
    float h = juce::jlimit(0.0f, 1.0f, 0.5f + 0.5f * (b - a) / k);
    return b + (a - b) * h - k * h * (1.0f - h);
}
} // namespace

namespace dr_art {

void releaseMaterialCaches() { cache().clear(); }

Image coat(int w, int h, float scale, int finish, juce::uint32 seed, Light L, const std::vector<juce::Rectangle<float>> &wear,
           const std::vector<Print> &prints, const std::vector<Zone> &zones, const std::atomic<bool> *abort, juce::Rectangle<float> part)
{
    const float px0 = part.isEmpty() ? 0.0f : part.getX(), py0 = part.isEmpty() ? 0.0f : part.getY();
    const int fullW = w, fullH = h;
    if (!part.isEmpty()) { w = (int)std::ceil(part.getWidth()); h = (int)std::ceil(part.getHeight()); }
    const int W = juce::jmax(1, (int)std::lround((float)w * scale)), H = juce::jmax(1, (int)std::lround((float)h * scale));
    Image img(Image::RGB, W, H, false);
    const bool dark = finish == 1;
    const Colour base = dark ? Colour(0xff1d1e21) : Colour(0xffc4c1b8);
    const float br = base.getFloatRed() * 255, bg = base.getFloatGreen() * 255, bb = base.getFloatBlue() * 255;
    const V3 lampP = { L.lx, L.ly, L.lz }, eyeP = { L.vx, L.vy, L.vz };
    const float lampD0 = L.lz;
    int threads = juce::jlimit(1, 16, (int)std::thread::hardware_concurrency());
    std::vector<std::vector<juce::PixelRGB>> out((size_t)threads);
    auto band = [&](int t) {
        int y0 = H * t / threads, y1 = H * (t + 1) / threads;
        auto &px = out[(size_t)t];
        px.resize((size_t)W * (size_t)(y1 - y0));
        const float e = 0.5f / scale;
        for (int y = y0; y < y1; y++) {
            if (abort && abort->load()) return;
            for (int x = 0; x < W; x++) {
                const float fx = px0 + ((float)x + 0.5f) / scale, fy = py0 + ((float)y + 0.5f) / scale;
                /* hands: polished round the busy controls */
                float pol = 0;
                for (auto &r : wear) {
                    if (fx < r.getX() - 40 || fx > r.getRight() + 40 || fy < r.getY() - 40 || fy > r.getBottom() + 40) continue;
                    float dx = std::max({ r.getX() - fx, 0.0f, fx - r.getRight() }), dy = std::max({ r.getY() - fy, 0.0f, fy - r.getBottom() });
                    pol = std::max(pol, 1.0f - smooth(0.0f, 40.0f, std::sqrt(dx * dx + dy * dy)));
                }
                if (pol > 0) pol *= 0.5f * vnoise(fx * 0.05f, fy * 0.05f, seed + 5) + 0.25f * vnoise(fx * 0.2f, fy * 0.2f, seed + 6);
                /* the printed fields (one shape: the fields flow into each other where they meet) */
                /* (a field's group: its distance the smooth union of its members; the groups apart) */
                float zd = 1e9f; const Zone *zone = nullptr;
                {
                    float gd[16]; for (auto &q : gd) q = 1e9f;
                    const Zone *gz[16] = {};
                    for (auto &z : zones) {
                        if (fx < z.r.getX() - 80 || fx > z.r.getRight() + 80 || fy < z.r.getY() - 80 || fy > z.r.getBottom() + 80) continue;
                        float d = zoneDist(z, fx, fy);
                        int gi = juce::jlimit(0, 15, z.group);
                        if (gz[gi] == nullptr || d < zoneDist(*gz[gi], fx, fy)) gz[gi] = &z;
                        gd[gi] = gd[gi] > 1e8f ? d : (z.blend > 0.0f ? smin(gd[gi], d, z.blend) : std::min(gd[gi], d));
                    }
                    for (int gi = 0; gi < 16; gi++) if (gz[gi] != nullptr && gd[gi] < zd) { zd = gd[gi]; zone = gz[gi]; }
                }
                float zin = zone ? juce::jlimit(0.0f, 1.0f, 0.5f - zd / (2.0f * e)) : 0.0f;
                /* the metal's surface: brushed (across) or bead-blasted */
                float h0, hx, hy, streak;
                if (!dark) {
                    auto brush = [&](float u, float v) {
                        return 0.5f * vnoise(u * 0.012f, v * 2.6f, seed) + 0.32f * vnoise(u * 0.03f, v * 7.9f, seed + 11)
                             + 0.18f * vnoise(u * 0.09f, v * 19.0f, seed + 17);
                    };
                    h0 = brush(fx, fy);
                    hx = (brush(fx + e, fy) - h0) / e; hy = (brush(fx, fy + e) - h0) / e;
                    streak = (vnoise(fx * 0.004f, fy * 1.1f, seed + 31) - 0.5f) * 0.07f + (vnoise(fx * 0.02f, fy * 5.0f, seed + 32) - 0.5f) * 0.04f;
                } else {
                    auto blast = [&](float u, float v) {
                        return 0.55f * vnoise(u * 2.1f, v * 2.1f, seed) + 0.45f * vnoise(u * 5.3f, v * 5.3f, seed + 13)
                             + 0.25f * vnoise(u * 0.02f, v * 3.0f, seed + 19);
                    };
                    h0 = blast(fx, fy);
                    hx = (blast(fx + e, fy) - h0) / e; hy = (blast(fx, fy + e) - h0) / e;
                    streak = (vnoise(fx * 0.006f, fy * 0.9f, seed + 31) - 0.5f) * 0.05f;
                }
                const float amp = (dark ? 0.035f : 0.05f) * (1.0f - 0.6f * pol);
                V3 n = norm3({ -hx * amp, -hy * amp, 1.0f });
                /* where it is smoother (the lamp's reflection shows only there), oil where fingers were */
                float gu = fx * 0.8f + fy * 0.6f, gv = -fx * 0.6f + fy * 0.8f;
                float gloss = 0.5f * vnoise(gu * 0.010f, gv * 0.016f, seed + 21) + 0.3f * vnoise(gu * 0.029f + 7.3f, gv * 0.027f, seed + 22)
                            + 0.2f * vnoise(gu * 0.081f, gv * 0.075f + 3.1f, seed + 23);
                gloss = 0.25f + 0.65f * smooth(0.3f, 0.78f, gloss) + 0.4f * pol;
                if (zone) gloss += (0.55f - gloss) * 0.6f * zin;      /* (the ink: an even, quiet sheen) */
                float oil = 0, smudge = 0;
                for (auto &pr : prints) {
                    float dx = fx - pr.at.x, dy = fy - pr.at.y;
                    if (dx * dx + dy * dy > pr.size * pr.size * 2.2f) continue;
                    float ca = std::cos(pr.angle), sa = std::sin(pr.angle);
                    float u = (dx * ca + dy * sa) / pr.size, v = (-dx * sa + dy * ca) / (pr.size * 1.3f);
                    float rr = u * u + v * v;
                    if (rr > 1.2f) continue;
                    float m = (1.0f - smooth(0.55f, 1.15f, rr)) * (0.6f + 0.4f * vnoise(fx * 0.4f, fy * 0.4f, pr.seed));
                    float rad = std::sqrt(u * u + v * v * 0.8f) * pr.size;
                    float ridge = 0.5f + 0.5f * std::sin(rad * 12.0f + 1.2f * vnoise(fx * 0.6f, fy * 0.6f, pr.seed + 1) + std::atan2(v, u) * 0.3f);
                    oil = std::max(oil, m * ridge);
                    smudge = std::max(smudge, m * 0.025f);
                }
                /* the lamp */
                V3 toL = { lampP.x - fx, lampP.y - fy, lampP.z };
                float dist = std::sqrt(dot3(toL, toL));
                V3 l = { toL.x / dist, toL.y / dist, toL.z / dist };
                V3 v = norm3({ eyeP.x - fx, eyeP.y - fy, eyeP.z });
                V3 hv = norm3({ l.x + v.x, l.y + v.y, l.z + v.z });
                float att = (lampD0 * lampD0) / (dist * dist) * 0.7f + 0.3f;
                float diff = std::max(0.0f, dot3(n, l));
                /* the half vector in the surface's own frame: brushed metal spreads the light across its grain */
                V3 t = norm3({ 1.0f, 0.0f, -n.x }), b = norm3({ 0.0f, 1.0f, -n.y });
                float hn = std::max(1e-3f, dot3(hv, n)), ht = dot3(hv, t), hb = dot3(hv, b);
                float spec;
                if (!dark) {
                    const float ax = 0.05f + 0.04f * (1.0f - gloss), ay = 0.30f + 0.15f * (1.0f - gloss);
                    float ward = std::exp(-((ht / ax) * (ht / ax) + (hb / ay) * (hb / ay)) / (hn * hn));
                    spec = (0.10f + 0.55f * gloss * gloss) * ward * att + 0.05f * std::pow(hn, 6.0f) * att;
                } else {
                    /* (satin: a broad, low sheen - the smoother places only a touch brighter, no clouds) */
                    float nh = std::pow(hn, 22.0f + 30.0f * gloss);
                    spec = (0.06f + 0.10f * gloss) * nh * att + 0.025f * std::pow(hn, 4.0f) * att;
                }
                spec += 0.45f * oil * std::pow(hn, 120.0f) * att;
                float slow = (vnoise(fx * 0.005f, fy * 0.005f, seed + 3) - 0.5f) * 0.05f;
                float k = (dark ? 0.62f : 0.55f) + (dark ? 0.45f : 0.55f) * diff * att;
                k *= 1.0f + slow + streak * (1.0f - 0.8f * zin) - smudge;
                float cr = br, cg = bg, cb = bb;
                if (zone) {
                    float a = zin * zone->c.getFloatAlpha();
                    cr += (zone->c.getFloatRed() * 255 - cr) * a; cg += (zone->c.getFloatGreen() * 255 - cg) * a; cb += (zone->c.getFloatBlue() * 255 - cb) * a;
                    spec *= 1.0f - 0.35f * zin;
                }
                const float s255 = spec * 255.0f;
                auto &q = px[(size_t)(y - y0) * (size_t)W + (size_t)x];
                q.setARGB(255, c8(cr * k + s255), c8(cg * k + s255 * 0.97f), c8(cb * k + s255 * 0.9f));   /* (a warm lamp) */
            }
        }
    };
    std::vector<std::thread> pool;
    for (int t = 1; t < threads; t++) pool.emplace_back(band, t);
    band(0);
    for (auto &th : pool) th.join();
    if (abort && abort->load()) return {};
    {
        juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
        for (int t = 0; t < threads; t++) {
            int y0 = H * t / threads, y1 = H * (t + 1) / threads;
            for (int y = y0; y < y1; y++)
                for (int x = 0; x < W; x++) {
                    auto &q = out[(size_t)t][(size_t)(y - y0) * (size_t)W + (size_t)x];
                    bd.setPixelColour(x, y, Colour(q.getRed(), q.getGreen(), q.getBlue()));
                }
        }
    }
    /* dust: specks, lint, a hair; brighter where the lamp catches them (on the dark face it shows more: less of it) */
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::translation(-px0, -py0).scaled(scale));
        Rng r(seed * 31u + 7u);
        const float show = dark ? 0.75f : 0.55f;
        int n = fullW * fullH / (dark ? 2600 : 2000);
        for (int k = 0; k < n; k++) {
            float x = r.next() * (float)fullW, y = r.next() * (float)fullH, s = 0.2f + r.next() * r.next() * 1.1f;
            float d2 = (x - L.lx) * (x - L.lx) + (y - L.ly) * (y - L.ly);
            float lit = 0.5f + 0.5f * std::exp(-d2 / (1200.0f * 1200.0f));
            g.setColour((dark ? Colour::greyLevel(0.55f + 0.35f * r.next()) : Colour::greyLevel(0.92f + 0.08f * r.next()))
                            .withAlpha(((0.14f + 0.3f * r.next()) * lit + 0.05f) * show));
            g.fillEllipse(x, y, s, s * (0.7f + 0.5f * r.next()));
            if (!dark && r.next() < 0.35f) {          /* (on the light metal a speck shows by its tiny shadow too) */
                g.setColour(Colour(0x22000000)); g.fillEllipse(x - 0.3f, y + 0.3f, s, s * 0.8f);
            }
        }
        for (int k = 0; k < n / 45; k++) {
            float x = r.next() * (float)fullW, y = r.next() * (float)fullH, a = r.next() * 2 * PI, len = 3.0f + r.next() * 10.0f;
            juce::Path p;
            p.startNewSubPath(x, y);
            p.quadraticTo(x + std::cos(a) * len * 0.5f + r.bi() * 2, y + std::sin(a) * len * 0.5f + r.bi() * 2,
                          x + std::cos(a + r.bi() * 0.6f) * len, y + std::sin(a + r.bi() * 0.6f) * len);
            g.setColour((dark ? Colour::greyLevel(0.7f) : Colour::greyLevel(0.35f)).withAlpha((0.12f + 0.12f * r.next()) * show));
            g.strokePath(p, juce::PathStrokeType(0.18f + 0.15f * r.next()));
        }
    }
    return img;
}

/* ------------------------------------------------------------------------------------ the knob --- */
Image capKnob(float d, juce::uint32 seed, float scale, float wear, bool big)
{
    wear = juce::jlimit(0.0f, 1.0f, wear);
    juce::uint64 key = (11ull << 60) ^ ((juce::uint64)(int)(scale * 4) << 52) ^ ((juce::uint64)(int)(d * 10) << 32) ^ seed
                     ^ ((juce::uint64)(int)(wear * 20.0f) << 40) ^ (big ? (1ull << 58) : 0ull);
    auto it = cache().find(key);
    if (it != cache().end()) return it->second;
    Rng rn(seed);
    const float size = d + 34.0f;
    const int IW = (int)std::ceil(size * scale);
    Image img(Image::ARGB, IW, IW, true);
    const float c = size * 0.5f, R = d * 0.5f, side = d * 0.13f;
    const float Rc = R * (big ? 0.6f : 0.64f);            /* the cap */
    /* the original's knob: a few deep rounded flutes (not a fine knurl), the big ones standing on a flared,
       scalloped foot; a flat matte white cap */
    const int FL = big ? 10 : 9;
    const float Rf = big ? R * 1.1f : R;                  /* (the big one's foot) */
    auto lobe = [](float ang, int n) { return 0.5f + 0.5f * std::cos(ang * (float)n); };   /* 1 on a flute's crest */
    auto edgeAt = [&](float ang) { return R * (0.88f + 0.12f * std::sqrt(lobe(ang, FL))); };
    /* where it stands on the panel: a tight, soft contact shadow (the long one, from the softbox up on the left,
       lies on the panel itself - drawn there so nothing cuts it off) */
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::scale(scale));
        for (int i = 0; i < 6; i++) {
            float t = (float)i / 5.0f;
            g.setColour(Colour::fromFloatRGBA(0, 0, 0, 0.12f * (1 - t) * (1 - t)));
            float rr = Rf + 0.5f + t * 4.0f;
            g.fillEllipse(c - rr + 1.2f + t * 1.5f, c - rr + side + 1.4f + t * 1.8f, rr * 2, rr * 2);
        }
        g.setColour(Colour(0x70000000)); g.fillEllipse(c - Rf + 0.5f, c - Rf + side + 0.9f, Rf * 2, Rf * 2);
    }
    const V3 Lk = norm3({ -0.45f, -0.55f, 0.70f }), E = norm3({ 0.0f, 0.2f, 1.0f });
    const V3 Hk = norm3({ Lk.x + E.x, Lk.y + E.y, Lk.z + E.z });
    const float tone = 0.9f + 0.2f * rn.next();
    const float capTone = 0.96f + 0.05f * rn.next();
    const float yellow = 0.02f + 0.06f * wear + 0.02f * rn.next();     /* (years of hands and light: the cream turns warmer) */
    const float grip = rn.next() * 2.0f * PI;
    const juce::uint32 ns = seed * 13u + 7u;
    const int SS = 3;
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::readWrite);
    for (int yy = 0; yy < IW; yy++)
        for (int xx = 0; xx < IW; xx++) {
            float ar = 0, ag = 0, ab = 0, aa = 0;
            for (int sy = 0; sy < SS; sy++)
                for (int sx = 0; sx < SS; sx++) {
                    float x = ((float)xx + ((float)sx + 0.5f) / SS) / scale - c, y = ((float)yy + ((float)sy + 0.5f) / SS) / scale - c;
                    float r = std::sqrt(x * x + y * y);
                    V3 n; float alb[3]; float shin, ks;
                    const float ang0 = std::atan2(y, x);
                    if (r <= Rc) {
                        /* the cap: flat white plastic, matte, its edge rounded off into the skirt */
                        float t = r / Rc;
                        float slope = 0.04f * t + 1.6f * std::pow(smooth(0.86f, 1.0f, t), 2.0f);
                        n = norm3({ x / (r + 1e-4f) * slope, y / (r + 1e-4f) * slope, 1.0f });
                        float g0 = 0.84f * capTone;
                        alb[0] = g0 * (1.0f + yellow * 0.2f); alb[1] = g0 * 0.99f; alb[2] = g0 * (0.975f - yellow * 0.5f);   /* (white, a touch grey; years warm it a little) */
                        /* (a rim where the cap sits in the skirt) */
                        if (t > 0.95f) { float k = 1.0f - 0.5f * smooth(0.95f, 1.0f, t); alb[0] *= k; alb[1] *= k; alb[2] *= k; }
                        /* (a faint swirl of the mould on the flat) */
                        float sw = 0.003f * std::sin(r * 0.9f + ang0 * 2.0f);
                        alb[0] += sw; alb[1] += sw; alb[2] += sw;
                        shin = 14.0f; ks = 0.07f;
                    } else if (r <= edgeAt(ang0)) {
                        /* the skirt from above: the flutes' tops, rounded, curving down to the edge */
                        float ang = ang0;
                        float er = edgeAt(ang);
                        float t = (r - Rc) / (er - Rc);
                        float slope = 0.25f + 1.4f * t * t * t;
                        float dl = -std::sin(ang * (float)FL) * (float)FL * 0.5f;     /* (the flute's side: its tilt) */
                        float tang = dl * 0.14f * smooth(0.0f, 0.5f, t);
                        float nx = x / r * slope - std::sin(ang) * tang, ny = y / r * slope + std::cos(ang) * tang;
                        n = norm3({ nx, ny, 1.0f });
                        float rib = lobe(ang, FL) * 2.0f - 1.0f;
                        float g0 = (0.07f + 0.012f * rib) * tone;
                        /* touched: the ribs' tops polished where the fingers take it */
                        float f1 = std::cos(ang - grip), f2 = std::cos(ang - grip - PI);
                        float at = std::max(std::pow(std::max(0.0f, f1), 5.0f), std::pow(std::max(0.0f, f2), 5.0f));
                        float pol = wear * at * std::max(0.0f, rib);
                        alb[0] = alb[1] = alb[2] = g0 * (1.0f + 0.4f * pol);
                        shin = 26.0f + 50.0f * pol; ks = 0.16f + 0.18f * lobe(ang, FL) + 0.25f * pol;   /* (the flutes' crests catch the light) */
                    } else {
                        /* the wall toward the eye: the flutes running down, each a rounded column; the big one's
                           flared foot below, scalloped */
                        float yw = y - side, rw = std::sqrt(x * x + yw * yw), aw = std::atan2(yw, x);
                        if (y >= 0.0f && rw <= edgeAt(aw)) {
                            float nx = x / R;
                            float dl = -std::sin(aw * (float)FL) * (float)FL * 0.5f;
                            n = norm3({ nx + dl * 0.06f, std::sqrt(std::max(0.0f, 1.0f - nx * nx)), 0.22f });
                            float g0 = (0.058f + 0.012f * (lobe(aw, FL) * 2.0f - 1.0f)) * tone;
                            alb[0] = alb[1] = alb[2] = g0;
                            shin = 18.0f; ks = 0.12f;
                        } else if (big) {
                            float yf = y - side * 0.45f, rf = std::sqrt(x * x + yf * yf), af = std::atan2(yf, x);
                            float ef = Rf * (0.975f + 0.025f * std::sqrt(lobe(af, 20)));
                            if (rf > ef) continue;
                            float t = juce::jlimit(0.0f, 1.0f, (rf - R * 0.9f) / (ef - R * 0.9f));
                            float slope = 0.45f + 0.9f * t * t;
                            float dl = -std::sin(af * 20.0f) * 5.0f;
                            n = norm3({ x / (rf + 1e-4f) * slope - std::sin(af) * dl * 0.03f, yf / (rf + 1e-4f) * slope + std::cos(af) * dl * 0.03f, 1.0f });
                            alb[0] = alb[1] = alb[2] = 0.062f * tone;
                            shin = 16.0f; ks = 0.1f;
                        } else
                            continue;
                    }
                    float diff = std::max(0.0f, dot3(n, Lk));
                    float nh = std::max(0.0f, dot3(n, Hk));
                    float spec = ks * std::pow(nh, shin) + 0.04f * std::pow(nh, 5.0f);
                    float grain = (hf(hash2((int)std::floor(x * 4.0f * scale), (int)std::floor(y * 4.0f * scale), ns)) - 0.5f) * 0.012f;
                    float amb = 0.38f;
                    float vr = alb[0] * (amb + 0.75f * diff) + spec + grain, vg = alb[1] * (amb + 0.75f * diff) + spec * 0.98f + grain,
                          vb = alb[2] * (amb + 0.75f * diff) + spec * 0.92f + grain;
                    ar += vr; ag += vg; ab += vb; aa += 1.0f;
                }
            if (aa <= 0.0f) continue;
            const float nn = (float)(SS * SS), cov = aa / nn;
            auto px = bd.getPixelColour(xx, yy);
            float pr = px.getFloatRed(), pg = px.getFloatGreen(), pb = px.getFloatBlue(), pa = px.getFloatAlpha();
            float mr = juce::jlimit(0.0f, 1.0f, ar / aa), mg = juce::jlimit(0.0f, 1.0f, ag / aa), mb = juce::jlimit(0.0f, 1.0f, ab / aa);
            float oa = cov + pa * (1.0f - cov);
            auto mix = [&](float m, float p) { return oa > 0 ? (m * cov + p * pa * (1.0f - cov)) / oa : 0.0f; };
            bd.setPixelColour(xx, yy, Colour::fromFloatRGBA(mix(mr, pr), mix(mg, pg), mix(mb, pb), oa));
        }
    /* ten years: nicks in the skirt's rim, fine scuffs on the cap, dust on the still ones, grime at the busy ones' foot */
    {
        juce::Graphics g(img);
        g.addTransform(juce::AffineTransform::scale(scale));
        const float dust = (1.0f - wear) * (1.0f - wear);
        for (int q = 0; q < (int)(wear * 4.0f + rn.next() * 1.5f); q++) {
            float a = -2.4f + rn.next() * 3.0f, len = 0.12f + rn.next() * 0.2f;
            juce::Path arc; arc.addCentredArc(c, c, R - 0.8f, R - 0.8f, 0, a, a + len, true);
            g.setColour(Colour(0x48ffffff)); g.strokePath(arc, juce::PathStrokeType(0.8f));
        }
        for (int q = 0; q < (int)(wear * 6.0f); q++) {
            float a = rn.next() * 2 * PI, dd = Rc * (0.2f + 0.6f * rn.next()), l = 1.2f + rn.next() * 3.0f, b = a + 1.4f + rn.bi() * 0.3f;
            g.setColour(Colour(0x26000000));
            g.drawLine(c + std::cos(a) * dd, c + std::sin(a) * dd, c + std::cos(a) * dd + std::cos(b) * l, c + std::sin(a) * dd + std::sin(b) * l, 0.3f);
        }
        for (int q = 0; q < (int)(2.0f + dust * 40.0f); q++) {
            float rr = std::sqrt(rn.next()) * R * 0.95f, a = rn.next() * 2 * PI, sz = 0.3f + rn.next() * rn.next() * 1.0f;
            bool onCap = rr < Rc;
            g.setColour(onCap ? Colour::greyLevel(0.35f + 0.2f * rn.next()).withAlpha(0.18f + 0.25f * rn.next())
                              : Colour::greyLevel(0.75f + 0.15f * rn.next()).withAlpha(0.3f + 0.35f * rn.next()));
            g.fillEllipse(c + std::cos(a) * rr, c + std::sin(a) * rr, sz, sz * 0.8f);
        }
        for (int q = 0; q < 36; q++) {
            float a = 0.2f + rn.next() * 2.8f, rr = R + 0.5f + rn.next() * 2.5f;
            float gx = c + std::cos(a) * rr, gy = c + side + std::sin(a) * rr;
            if (rn.next() < dust) { g.setColour(Colour::greyLevel(0.72f).withAlpha(0.25f + 0.3f * rn.next())); g.fillEllipse(gx, gy, 0.8f, 0.7f); }
            else if (rn.next() < wear) { g.setColour(Colour(0xff1e1a14).withAlpha(0.16f + 0.14f * rn.next())); g.fillEllipse(gx, gy, 1.1f, 0.8f); }
        }
        g.setColour(Colour(0x40000000)); g.drawEllipse(c - R, c - R, R * 2, R * 2, 0.5f);
    }
    cache()[key] = img;
    return img;
}

/* ---------------------------------------------------------------------------------- the keys --- */
void roundKey(juce::Graphics &g, juce::Point<float> c, float r, bool down, juce::uint32 seed, bool grey, float wear)
{
    Rng rn(seed);
    /* the collar: a hole in the panel, its shadow */
    for (int i = 0; i < 6; i++) {                     /* (soft: the softbox up on the left) */
        float t = (float)i / 5.0f, e = 2.2f + t * 5.0f;
        g.setColour(Colour::fromFloatRGBA(0, 0, 0, 0.09f * (1 - t) * (1 - t)));
        g.fillEllipse(c.x - r - e + 1.0f + t * 1.6f, c.y - r - e + 1.2f + t * 2.0f, (r + e) * 2, (r + e) * 2);
    }
    g.setColour(Colour(0xff0a0a0b)); g.fillEllipse(c.x - r - 1.6f, c.y - r - 1.6f, r * 2 + 3.2f, r * 2 + 3.2f);
    g.setColour(Colour(0x30ffffff)); g.drawEllipse(c.x - r - 1.8f, c.y - r - 1.8f, r * 2 + 3.6f, r * 2 + 3.6f, 0.6f);
    const float dr = down ? r * 0.94f : r, cy = c.y + (down ? 0.7f : 0.0f);
    const float tone = 0.9f + 0.18f * rn.next();
    Colour top = grey ? Colour(0xff6c6d70).withMultipliedBrightness(tone) : Colour(0xff2b2c30).withMultipliedBrightness(tone);
    Colour bot = grey ? Colour(0xff2a2b2e) : Colour(0xff060607);
    juce::ColourGradient body(top, c.x - dr * 0.4f, cy - dr * 0.5f, bot, c.x + dr * 0.6f, cy + dr * 0.8f, true);
    g.setGradientFill(body); g.fillEllipse(c.x - dr, cy - dr, dr * 2, dr * 2);
    /* the lamp in its dome: up on the left, a broad soft spot (satin plastic, a softbox) */
    juce::ColourGradient spot(Colour(0xfffff6ea).withAlpha(0.32f + 0.12f * rn.next() + 0.2f * wear), c.x - dr * 0.3f, cy - dr * 0.4f,
                              Colour(0x00fff6ea), c.x - dr * 0.3f + dr * 0.75f, cy - dr * 0.4f, true);
    g.setGradientFill(spot); g.fillEllipse(c.x - dr, cy - dr, dr * 2, dr * 2);
    g.setColour(Colour(0x50000000)); g.drawEllipse(c.x - dr + 0.4f, cy - dr + 0.4f, dr * 2 - 0.8f, dr * 2 - 0.8f, 0.9f);
    if (wear > 0.4f) { g.setColour(Colour(0x1cffffff)); g.fillEllipse(c.x - dr * 0.45f, cy - dr * 0.35f, dr * 0.9f, dr * 0.7f); }
    if (rn.next() > 0.65f) {
        float a = rn.next() * 6.28f, d = rn.next() * dr * 0.7f;
        g.setColour(Colour(0x70d8d4cc)); g.fillEllipse(c.x + std::cos(a) * d, cy + std::sin(a) * d, 0.9f, 0.7f);
    }
}

/* the ribbon: a long strip of soft black rubber in a metal channel, its end caps */
void ribbon(juce::Graphics &g, juce::Rectangle<float> r, float pos, bool touched)
{
    g.setColour(Colour(0x60000000)); g.fillRoundedRectangle(r.expanded(6.0f, 5.0f).translated(-2.0f, 3.0f), 10.0f);
    juce::ColourGradient ch(Colour(0xff3a3b3e), r.getX(), r.getY() - 5, Colour(0xff0d0d0e), r.getX(), r.getBottom() + 5, false);
    g.setGradientFill(ch); g.fillRoundedRectangle(r.expanded(5.0f, 4.0f), 9.0f);
    juce::ColourGradient rub(Colour(0xff26272a), r.getX(), r.getY(), Colour(0xff0b0b0c), r.getX(), r.getBottom(), false);
    g.setGradientFill(rub); g.fillRoundedRectangle(r, 6.0f);
    /* (its fine texture, a soft band of the lamp along its top) */
    Rng rn(0xB1BBu);
    for (int k = 0; k < (int)(r.getWidth() * 0.6f); k++) {
        float x = r.getX() + rn.next() * r.getWidth(), y = r.getY() + rn.next() * r.getHeight();
        g.setColour(Colour::greyLevel(0.3f + 0.2f * rn.next()).withAlpha(0.18f)); g.fillRect(x, y, 0.6f, 0.6f);
    }
    juce::ColourGradient sheen(Colour(0x22fff6ea), r.getX(), r.getY(), Colour(0x00fff6ea), r.getX(), r.getY() + r.getHeight() * 0.5f, false);
    g.setGradientFill(sheen); g.fillRoundedRectangle(r, 6.0f);
    /* the caps at its ends */
    for (int s = 0; s < 2; s++) {
        auto cap = juce::Rectangle<float>(s ? r.getRight() - 38.0f : r.getX() - 4.0f, r.getY() - 6.0f, 42.0f, r.getHeight() + 12.0f);
        juce::ColourGradient cg(Colour(0xff2d2e31), cap.getX(), cap.getY(), Colour(0xff08080a), cap.getX(), cap.getBottom(), false);
        g.setGradientFill(cg); g.fillRoundedRectangle(cap, 9.0f);
        g.setColour(Colour(0x30ffffff)); g.drawRoundedRectangle(cap.reduced(0.5f), 9.0f, 0.8f);
    }
    if (touched) {
        float x = r.getX() + 40.0f + (r.getWidth() - 80.0f) * pos;
        juce::ColourGradient spot(Colour(0x40e8f0ff), x, r.getCentreY(), Colour(0x00e8f0ff), x + 30.0f, r.getCentreY(), true);
        g.setGradientFill(spot); g.fillEllipse(x - 30.0f, r.getY(), 60.0f, r.getHeight());
    }
}

} // namespace dr_art
