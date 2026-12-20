#pragma once

#include "IrqEngineMeta.h"
#include "IrqRoms.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <utility>

namespace irq {

struct FastRng {
    uint32_t state = 0x9E3779B9u;

    explicit FastRng(uint32_t seed = 0x9E3779B9u) : state(seed ? seed : 0x9E3779B9u) {}

    uint32_t nextU32() {
        uint32_t x = state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x;
        return x;
    }

    float nextFloat() {
        return static_cast<float>(nextU32() & 0x00FFFFFFu) * (1.0f / 16777216.0f);
    }
};

inline int paethPredictor(int a, int b, int c) {
    const int p = a + b - c;
    const int pa = std::abs(p - a);
    const int pb = std::abs(p - b);
    const int pc = std::abs(p - c);
    return (pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c);
}

inline std::pair<float, float> hilbertD2XY(int order, uint32_t d) {
    const uint32_t n = 1u << order;
    uint32_t x = 0, y = 0;
    uint32_t t = d & (n * n - 1u);
    for (uint32_t s = 1; s < n; s <<= 1) {
        const uint32_t rx = 1u & (t >> 1);
        const uint32_t ry = 1u & (t ^ rx);
        if (ry == 0u) {
            if (rx == 1u) {
                x = s - 1u - x;
                y = s - 1u - y;
            }
            std::swap(x, y);
        }
        x += s * rx;
        y += s * ry;
        t >>= 2;
    }
    const float denom = static_cast<float>(n - 1u);
    return { static_cast<float>(x) / denom, static_cast<float>(y) / denom };
}

struct BwtBlockResult {
    std::array<uint8_t, 64> out{};
    std::array<uint8_t, 64> mtf{};
    int primary = 0;
};

inline BwtBlockResult runBwtBlock64(const std::array<uint8_t, 64>& src, float invRatio, int mtfBias, bool xorOn) {
    std::array<uint8_t, 64> idx{};
    for (uint8_t i = 0; i < 64; ++i) idx[i] = i;

    std::sort(idx.begin(), idx.end(), [&src](uint8_t a, uint8_t b) {
        for (int k = 0; k < 64; ++k) {
            const uint8_t va = src[(a + k) & 63];
            const uint8_t vb = src[(b + k) & 63];
            if (va != vb) return va < vb;
        }
        return a < b;
    });

    std::array<uint8_t, 64> lastCol{};
    int primary = 0;
    for (int i = 0; i < 64; ++i) {
        if (idx[static_cast<size_t>(i)] == 0) primary = i;
        lastCol[static_cast<size_t>(i)] = src[(idx[static_cast<size_t>(i)] + 63) & 63];
    }

    // Move-To-Front on 32-symbol quantized alphabet (zero allocation)
    std::array<uint8_t, 32> alpha{};
    for (uint8_t i = 0; i < 32; ++i) alpha[i] = i;

    BwtBlockResult res;
    res.primary = primary;

    for (int i = 0; i < 64; ++i) {
        const uint8_t sym = (lastCol[static_cast<size_t>(i)] >> 3) & 31;
        int pos = 0;
        for (int j = 0; j < 32; ++j) {
            if (alpha[static_cast<size_t>(j)] == sym) { pos = j; break; }
        }
        res.mtf[static_cast<size_t>(i)] = static_cast<uint8_t>((pos * 8 + mtfBias) & 255);
        for (int j = pos; j > 0; --j)
            alpha[static_cast<size_t>(j)] = alpha[static_cast<size_t>(j - 1)];
        alpha[0] = sym;
    }

    const float mix = std::clamp(invRatio / 100.0f, 0.0f, 1.0f);
    for (int i = 0; i < 64; ++i) {
        const uint8_t permByte = lastCol[(i + primary) & 63];
        const uint8_t mtfByte = res.mtf[static_cast<size_t>(i)];
        if (xorOn) {
            res.out[static_cast<size_t>(i)] = static_cast<uint8_t>((mix > 0.5f ? (permByte ^ mtfByte) : (src[static_cast<size_t>(i)] ^ mtfByte)) & 255);
        } else {
            const float blended = (mix < 0.5f)
                ? (static_cast<float>(mtfByte) * (1.0f - mix * 2.0f) + static_cast<float>(permByte) * (mix * 2.0f))
                : (static_cast<float>(permByte) * (1.0f - (mix - 0.5f) * 2.0f) + static_cast<float>(src[static_cast<size_t>(i)]) * ((mix - 0.5f) * 2.0f));
            res.out[static_cast<size_t>(i)] = static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround(blended)), 0, 255));
        }
    }
    return res;
}

// -----------------------------------------------------------------------------
// Compact, POD-friendly snapshot for thread-safe UI visualizers
// -----------------------------------------------------------------------------
struct EngineVisSnapshot {
    EngineId engineId = EngineId::LZ77;
    int modeIdx = 0;
    std::array<float, 6> params{};
    double sampleRate = 44100.0;

    // LZ77
    std::array<uint8_t, 128> lzDictTail{};
    int lzWPos = 0;
    int lzLastDist = 80;

    // FloatPun
    uint32_t fpLastBits = 0x3F800000u;
    float fpLastFloat = 0.0f;

    // SUBLEQ
    std::array<int16_t, 256> subRam{};
    int subPc = 0;
    int subLastA = 0;
    int subLastB = 0;
    int subBusVal = 0;

    // Hilbert
    std::array<float, 220> hilbX{};
    std::array<float, 220> hilbY{};
    int hilbCount = 0;

    // Thue-Morse
    uint32_t tmSeqN = 0;

    // 1D CA
    uint16_t caReg = 0x0181;
    std::array<uint16_t, 64> caRows{};
    int caRIdx = 0;

    // CacheBeat
    std::array<float, 128> cacheHeat{};
    float cacheHitRate = 0.5f;
    int cacheAddr = 0;

    // TCP
    std::array<std::array<float, 128>, 4> tcpHist{};
    int tcpHIdx = 0;
    float tcpQueue = 0.0f;
    uint32_t tcpDrops = 0;

    // GC Beat
    std::array<uint8_t, 256> gcHeap{};
    int gcPtr = 0;
    int gcSweepPos = -1;
    int gcLiveCount = 0;
    uint32_t gcRuns = 0;

    // BWT
    std::array<uint8_t, 64> bwtSrc{};
    std::array<uint8_t, 64> bwtOut{};
    int bwtPrimary = 0;

    // Bus-Surf
    std::array<uint8_t, 72> busWindow{};
    int busWinStart = 0;
    int busLastAddr = 0;
    uint8_t busLastByte = 128;
    int busRomLen = 2048;
};

// -----------------------------------------------------------------------------
// All 11 Engine States bundled into one zero-allocation SlotEngineBank
// -----------------------------------------------------------------------------
struct SlotEngineBank {
    FastRng rng;

    // 1. LZ77
    struct Lz77State {
        std::array<uint8_t, 2048> dict{};
        int wPos = 0;
        int lastDist = 80;
        int rleHold = 128;
        int rleRem = 0;
        int prevA = 128;
        int prevC = 128;
        int64_t lastStep = -1;
    } lz;

    // 2. FloatPun
    struct FloatPunState {
        uint32_t manAcc = 0;
        uint32_t expAcc = 0;
        uint32_t lastBits = 0x3F800000u;
        float lastFloat = 0.0f;
    } fp;

    // 3. SUBLEQ
    struct SubleqState {
        std::array<int16_t, 256> ram{};
        int pc = 0;
        int lastA = 0;
        int lastB = 0;
        int busVal = 0;
        int accum = 0;
        int stall = 0;
        int64_t lastBar = -1;
        int lastSeed = -1;
    } sub;

    // 4. Hilbert
    struct HilbertState {
        double phase = 0.0;
        float lpfL = 0.0f;
        float lpfR = 0.0f;
        std::array<float, 220> trailX{};
        std::array<float, 220> trailY{};
        int trailHead = 0;
        int trailCount = 0;
    } hilb;

    // 5. Thue-Morse
    struct ThueMorseState {
        double ph = 0.0;
        uint32_t seqN = 0;
    } tm;

    // 6. 1D CA
    struct Ca1dState {
        uint16_t reg = 0x0181;
        uint16_t reg2 = 0x1040;
        double acc = 0.0;
        float outL = 0.0f;
        float outR = 0.0f;
        std::array<uint16_t, 64> rows{};
        int rIdx = 0;
        int64_t lastStep = -1;
    } ca;

    // 7. CacheBeat
    struct CacheBeatState {
        std::array<int32_t, 128> tags{};
        std::array<uint32_t, 128> ages{};
        std::array<float, 128> heat{};
        int addr = 0;
        uint32_t tick = 0;
        uint32_t hits = 0;
        uint32_t misses = 0;
        float hitRate = 0.5f;
        int stall = 0;
        float lastOut = 0.0f;
    } cache;

    // 8. TCP
    struct TcpState {
        std::array<float, 4> cwnd{ 0.2f, 0.4f, 0.6f, 0.8f };
        std::array<float, 4> wmax{ 1.0f, 1.0f, 1.0f, 1.0f };
        std::array<float, 4> tDrop{ 0.0f, 0.0f, 0.0f, 0.0f };
        std::array<std::array<float, 128>, 4> hist{};
        int hIdx = 0;
        float queue = 0.0f;
        uint32_t drops = 0;
        uint32_t tick = 0;
    } tcp;

    // 9. GC Beat
    struct GcBeatState {
        std::array<uint8_t, 256> heap{};
        int ptr = 0;
        int sweepPos = -1;
        int liveCount = 0;
        uint32_t gcRuns = 0;
        double acc = 0.0;
    } gc;

    // 10. BWT + MTF
    struct BwtState {
        std::array<uint8_t, 64> src{};
        std::array<uint8_t, 64> out{};
        std::array<uint8_t, 64> mtf{};
        int primary = 0;
        double ph = 0.0;
        uint32_t blockTick = 0;
    } bwt;

    // 11. Bus-Surf
    struct BusSurfState {
        double ph = 0.0;
        int lastAddr = 0;
        uint8_t lastByte = 128;
    } bus;

    explicit SlotEngineBank(uint32_t rngSeed = 0xC0FFEE11u) : rng(rngSeed) {
        resetAll();
    }

    void resetAll() {
        for (int i = 0; i < static_cast<int>(EngineId::Count); ++i)
            resetEngine(static_cast<EngineId>(i));
    }

    void loadSubleqProg(int seed) {
        sub.lastSeed = seed;
        for (int i = 0; i < 256; ++i) {
            sub.ram[static_cast<size_t>(i)] = static_cast<int16_t>((((i * (seed * 7 + 5)) ^ (i >> 1) ^ (seed * 37)) & 255) - 128);
        }
        static constexpr int kBase[18] = {
            16, 17, 6,  18, 17, 12,  17, 19, 0,  20, 18, 0,  19, 21, 3,  21, 16, 9
        };
        for (int i = 0; i < 18; ++i)
            sub.ram[static_cast<size_t>(i)] = static_cast<int16_t>((kBase[i] + ((i % 3 == 2) ? (seed * 3) : 0)) & 255);
        sub.ram[16] = static_cast<int16_t>(7 + seed * 3);
        sub.ram[17] = 64;
        sub.ram[18] = static_cast<int16_t>(-(5 + seed * 2));
        sub.ram[19] = 31;
        sub.pc = 0;
        sub.stall = 0;
    }

    void resetEngine(EngineId id) {
        switch (id) {
            case EngineId::LZ77:
                for (size_t i = 0; i < lz.dict.size(); ++i)
                    lz.dict[i] = static_cast<uint8_t>((((static_cast<int>(i) * 73) ^ (static_cast<int>(i) >> 2)) + static_cast<int>(rng.nextU32() % 90u)) & 255);
                lz.wPos = 0; lz.lastDist = 80; lz.rleHold = 128; lz.rleRem = 0;
                lz.prevA = 128; lz.prevC = 128; lz.lastStep = -1;
                break;
            case EngineId::FloatPun:
                fp = {};
                break;
            case EngineId::Subleq:
                loadSubleqProg(sub.lastSeed > 0 ? sub.lastSeed : 3);
                sub.lastBar = -1;
                break;
            case EngineId::Hilbert:
                hilb = {};
                break;
            case EngineId::ThueMorse:
                tm = {};
                break;
            case EngineId::CA1D:
                ca = {};
                break;
            case EngineId::CacheBeat:
                cache = {};
                cache.tags.fill(-1);
                break;
            case EngineId::TCP:
                tcp = {};
                tcp.cwnd = { 0.1f, 0.35f, 0.6f, 0.85f };
                break;
            case EngineId::GCBeat:
                gc = {};
                break;
            case EngineId::BWT: {
                for (int i = 0; i < 64; ++i)
                    bwt.src[static_cast<size_t>(i)] = static_cast<uint8_t>(std::lround(128.0 + 110.0 * std::sin((static_cast<double>(i) / 64.0) * 6.283185307179586)));
                auto r = runBwtBlock64(bwt.src, 45.0f, 20, false);
                bwt.out = r.out; bwt.mtf = r.mtf; bwt.primary = r.primary;
                bwt.ph = 0.0; bwt.blockTick = 0;
                break;
            }
            case EngineId::BusSurf:
                bus = {};
                break;
            case EngineId::Count:
            default:
                break;
        }
    }

    static uint16_t stepCaRule(uint16_t reg, int rule, int width) {
        uint16_t next = 0;
        for (int i = 0; i < width; ++i) {
            const int l = (reg >> ((i + 1) % width)) & 1;
            const int c = (reg >> i) & 1;
            const int r = (reg >> ((i - 1 + width) % width)) & 1;
            if ((rule >> ((l << 2) | (c << 1) | r)) & 1)
                next = static_cast<uint16_t>(next | (1u << i));
        }
        return next;
    }

    std::pair<float, float> step(
        EngineId id,
        const std::array<float, 6>& p,
        int modeIdx,
        double sr,
        double hz,
        double beatPos,
        float crossMod,
        const uint8_t* customRomPtr = nullptr,
        size_t customRomLen = 0
    ) {
        const float p1 = p[0], p2 = p[1], p3 = p[2], p4 = p[3], p5 = p[4], p6 = p[5];

        switch (id) {
            case EngineId::LZ77: {
                const int64_t stepIdx = static_cast<int64_t>(std::floor(beatPos * 4.0));
                const double effHz = std::max(30.0, hz * (1.0 + static_cast<double>(crossMod) * 0.25));
                const int dist = std::clamp(static_cast<int>(std::llround(sr / effHz)), 12, 1024);
                lz.lastDist = dist;

                if (stepIdx != lz.lastStep) {
                    lz.lastStep = stepIdx;
                    const int burstLen = std::max(4, static_cast<int>(std::lround((p5 / 100.0f) * static_cast<float>(std::min(dist, 64)))));
                    const int seedMul = 17 + static_cast<int>(stepIdx & 7) * 5;
                    for (int k = 0; k < burstLen; ++k) {
                        const int idx = (lz.wPos - k + 2048) & 2047;
                        lz.dict[static_cast<size_t>(idx)] = static_cast<uint8_t>(((k * seedMul) ^ static_cast<int>(stepIdx * 31) ^ static_cast<int>(rng.nextU32() & 63u)) & 255);
                    }
                }

                const int readIdx = (lz.wPos - dist + 2048) & 2047;
                const int upIdx = (lz.wPos - dist - 1 + 2048) & 2047;
                const int refByte = lz.dict[static_cast<size_t>(readIdx)];
                const int upByte = lz.dict[static_cast<size_t>(upIdx)];
                const float damp = 0.72f + (p2 / 100.0f) * 0.275f;
                const float fDamp = p4 / 100.0f;

                int raw = static_cast<int>(std::lround(128.0f + static_cast<float>(refByte - 128) * damp));
                if (p6 > 0.0f && (lz.wPos & 31) == 0)
                    raw ^= ((static_cast<int>(p6) >> 2) & 31);

                int out = raw;
                if (modeIdx == 0) { // paeth
                    const int pred = paethPredictor(lz.prevA, upByte, lz.prevC);
                    out = static_cast<int>(std::lround(static_cast<float>(raw) * (1.0f - fDamp * 0.45f) + static_cast<float>(pred) * (fDamp * 0.45f)));
                } else if (modeIdx == 1) { // sub
                    out = static_cast<int>(std::lround(static_cast<float>(raw) * (1.0f - fDamp * 0.5f) + static_cast<float>((raw + lz.prevA) >> 1) * (fDamp * 0.5f)));
                } else if (modeIdx == 2) { // up
                    out = static_cast<int>(std::lround(static_cast<float>(raw) * (1.0f - fDamp * 0.5f) + static_cast<float>(upByte) * (fDamp * 0.5f)));
                }
                out &= 255;

                if (p3 > 2.0f) {
                    if (lz.rleRem <= 0) {
                        lz.rleHold = out;
                        lz.rleRem = std::max(1, static_cast<int>(std::lround((p3 / 100.0f) * 18.0f)));
                    } else {
                        lz.rleRem--;
                        out = lz.rleHold;
                    }
                }

                lz.prevC = upByte;
                lz.prevA = out;
                lz.dict[static_cast<size_t>(lz.wPos)] = static_cast<uint8_t>(out);
                lz.wPos = (lz.wPos + 1) & 2047;

                const float sL = static_cast<float>(out - 128) / 128.0f;
                const float sR = static_cast<float>(static_cast<int>(lz.dict[static_cast<size_t>((lz.wPos - (dist >> 1) + 2048) & 2047)]) - 128) / 128.0f;
                return { sL, sR };
            }

            case EngineId::FloatPun: {
                const uint32_t manStep = static_cast<uint32_t>(std::max<long long>(1LL, std::llround(((hz * (1.0 + static_cast<double>(crossMod) * 0.35)) / sr) * static_cast<double>(0x800000))));
                fp.manAcc = (fp.manAcc + manStep) & 0x7FFFFFu;
                fp.expAcc += std::max(1u, manStep >> 14);

                const uint32_t expSpan = static_cast<uint32_t>(std::max(1, static_cast<int>(std::lround(p2))));
                const uint32_t baseExp = 127u - expSpan;
                const uint32_t beatOff = static_cast<uint32_t>(std::max<int64_t>(0, static_cast<int64_t>(std::floor(beatPos * 2.0))));
                const uint32_t expOffset = ((fp.expAcc >> 7) + beatOff) % (expSpan + 1u);
                const uint32_t expByte = (baseExp + expOffset) & 0xFFu;

                const uint32_t shiftAmt = static_cast<uint32_t>(std::max(1, 10 - static_cast<int>(std::lround(p5 / 12.0f))));
                const uint32_t signBit = (p5 > 5.0f && (((fp.manAcc >> 22) ^ ((fp.expAcc >> shiftAmt) & 1u)) != 0u)) ? 0x80000000u : 0u;
                uint32_t bits = signBit | (expByte << 23) | fp.manAcc;

                const uint32_t magic = static_cast<uint32_t>(static_cast<int64_t>(0x5F3759DFu) + static_cast<int64_t>(std::llround((p3 - 50.0f) * static_cast<float>(0x18000))));
                const uint32_t xorMask = static_cast<uint32_t>(std::llround((p4 / 100.0f) * static_cast<float>(0x7FFFFF)));

                if (modeIdx == 0)      bits = magic - (bits >> 1);
                else if (modeIdx == 2) bits ^= ((fp.manAcc << 3) & xorMask);
                else if (modeIdx == 3) bits += ((bits >> 4) ^ xorMask);
                else                   bits ^= ((fp.expAcc * 131u) & xorMask);

                const uint32_t clampedExp = 116u + (((bits >> 23) & 0xFFu) % 12u);
                const uint32_t safeBits = (bits & 0x807FFFFFu) | (clampedExp << 23);
                fp.lastBits = safeBits;

                const float rawF = std::bit_cast<float>(safeBits);
                const float drive = 0.6f + (p6 / 100.0f) * 2.8f;
                const float sL = std::tanh(rawF * drive);

                const uint32_t safeBitsR = ((safeBits ^ (0x00155555u & xorMask)) & 0x807FFFFFu) | (clampedExp << 23);
                const float sR = std::tanh(std::bit_cast<float>(safeBitsR) * drive);
                fp.lastFloat = sL;
                return { sL, sR };
            }

            case EngineId::Subleq: {
                const int seed = std::clamp(static_cast<int>(std::lround(p3)), 1, 16);
                if (seed != sub.lastSeed) loadSubleqProg(seed);

                const int64_t barStep = static_cast<int64_t>(std::floor(beatPos * 2.0));
                if (p6 > 5.0f && barStep != sub.lastBar) {
                    sub.lastBar = barStep;
                    const int kickIdx = static_cast<int>(barStep * 13 + seed * 7) & 255;
                    sub.ram[static_cast<size_t>(kickIdx)] = static_cast<int16_t>(((sub.ram[static_cast<size_t>(kickIdx)] ^ static_cast<int>(barStep * 29)) + static_cast<int>(std::lround(p6))) & 255);
                    if ((barStep & 3) == 0 && p6 > 45.0f)
                        sub.pc = static_cast<int>(barStep * 3) & 63;
                }

                const int ops = std::clamp(static_cast<int>(std::llround(static_cast<double>(p1) * (hz / 130.0) * (1.0 + static_cast<double>(crossMod) * 0.4))), 1, 128);
                const int protectEnd = static_cast<int>(std::lround((1.0f - p2 / 100.0f) * 64.0f));
                const int warp = static_cast<int>(std::lround((p4 / 100.0f) * 63.0f));

                bool changed = false;
                for (int k = 0; k < ops; ++k) {
                    const int a = sub.ram[static_cast<size_t>(sub.pc & 255)] & 255;
                    const int b = sub.ram[static_cast<size_t>((sub.pc + 1) & 255)] & 255;
                    const int c = sub.ram[static_cast<size_t>((sub.pc + 2) & 255)] & 255;
                    const int diff = static_cast<int>(static_cast<int8_t>((sub.ram[static_cast<size_t>(b)] - sub.ram[static_cast<size_t>(a)]) & 255));
                    if (b >= protectEnd) {
                        if (sub.ram[static_cast<size_t>(b)] != diff) changed = true;
                        sub.ram[static_cast<size_t>(b)] = static_cast<int16_t>(diff);
                    }
                    sub.lastA = a;
                    sub.lastB = b;
                    sub.busVal = diff;
                    sub.accum = ((sub.accum ^ (diff & 255)) + (sub.pc & 31)) & 255;
                    sub.pc = (diff <= 0 ? (c ^ warp) : (sub.pc + 3)) & 255;
                }

                if (!changed) {
                    sub.stall++;
                    if (sub.stall > 64) {
                        const size_t idx = static_cast<size_t>((sub.pc + 1) & 255);
                        sub.ram[idx] = static_cast<int16_t>(((sub.ram[idx] + 19 + seed) & 255) - 128);
                        sub.pc = (sub.pc + 7) & 255;
                        sub.stall = 0;
                    }
                } else {
                    sub.stall = 0;
                }

                const int bits = std::clamp(static_cast<int>(std::lround(p5)), 1, 8);
                const int mask = (256 - (1 << (8 - bits))) & 255;
                const int bL = ((modeIdx == 1 ? sub.pc : modeIdx == 3 ? sub.accum : (sub.busVal + 128)) & mask);
                const int bR = ((modeIdx == 2 ? sub.pc : (sub.ram[static_cast<size_t>(sub.lastA)] + 128)) & mask);
                return { static_cast<float>(bL - 128) / 128.0f, static_cast<float>(bR - 128) / 128.0f };
            }

            case EngineId::Hilbert: {
                const int order = std::clamp(static_cast<int>(std::lround(p2)), 2, 7);
                const uint32_t pts = 1u << (order * 2);
                const uint32_t stride = static_cast<uint32_t>(std::max(1, static_cast<int>(std::lround(p3))));
                const double cyclePts = static_cast<double>(std::clamp<uint32_t>(pts, 16u, 256u));
                hilb.phase = std::fmod(hilb.phase + (hz * (1.0 + static_cast<double>(crossMod) * 0.25) * cyclePts) / sr, static_cast<double>(pts));
                if (hilb.phase < 0.0) hilb.phase += static_cast<double>(pts);

                const uint32_t phInt = static_cast<uint32_t>(hilb.phase);
                uint32_t d = (phInt * stride) & (pts - 1u);
                const uint32_t xorM = static_cast<uint32_t>(std::llround((p4 / 100.0f) * static_cast<float>(pts - 1u)));
                if (xorM > 0u) {
                    const uint32_t beatStep = static_cast<uint32_t>(std::max<int64_t>(0, static_cast<int64_t>(std::floor(beatPos * 4.0))));
                    d = (d ^ ((beatStep * 19u) & xorM)) & (pts - 1u);
                }
                if (modeIdx == 2) d ^= (d >> 1);

                float nx = 0.5f, ny = 0.5f;
                if (modeIdx == 1) { // morton
                    uint32_t x = 0, y = 0;
                    for (int b = 0; b < order; ++b) {
                        x |= ((d >> (2 * b)) & 1u) << b;
                        y |= ((d >> (2 * b + 1)) & 1u) << b;
                    }
                    const float maxV = static_cast<float>((1u << order) - 1u);
                    nx = static_cast<float>(x) / maxV;
                    ny = static_cast<float>(y) / maxV;
                } else {
                    std::tie(nx, ny) = hilbertD2XY(order, d);
                    if (modeIdx == 3) {
                        auto [nx2, ny2] = hilbertD2XY(std::max(2, order - 1), d >> 2);
                        nx = (nx + nx2) * 0.5f;
                        ny = (ny + ny2) * 0.5f;
                    }
                }

                const float twist = (p5 / 100.0f) * 3.14159265359f;
                const float cx = nx * 2.0f - 1.0f;
                const float cy = ny * 2.0f - 1.0f;
                const float ct = std::cos(twist), stw = std::sin(twist);
                const float rL = cx * ct - cy * stw;
                const float rR = cx * stw + cy * ct;

                const float sm = std::clamp(p6 / 100.0f, 0.0f, 0.95f);
                hilb.lpfL = hilb.lpfL * sm + rL * (1.0f - sm);
                hilb.lpfR = hilb.lpfR * sm + rR * (1.0f - sm);

                if ((phInt & 1u) == 0u) {
                    hilb.trailX[static_cast<size_t>(hilb.trailHead)] = nx;
                    hilb.trailY[static_cast<size_t>(hilb.trailHead)] = ny;
                    hilb.trailHead = (hilb.trailHead + 1) % 220;
                    if (hilb.trailCount < 220) hilb.trailCount++;
                }
                return { hilb.lpfL, hilb.lpfR };
            }

            case EngineId::ThueMorse: {
                tm.ph = std::fmod(tm.ph + (hz * (1.0 + static_cast<double>(crossMod) * 0.2)) / sr, 1.0);
                if (tm.ph < 0.0) tm.ph += 1.0;

                const uint32_t seqRate = static_cast<uint32_t>(std::max(1, static_cast<int>(std::lround(p2))));
                const uint32_t phraseOff = static_cast<uint32_t>(std::max<int64_t>(0, static_cast<int64_t>(std::floor(beatPos * 4.0 * (static_cast<double>(p6) / 25.0)))));
                const uint32_t beatSeq = static_cast<uint32_t>(std::max<int64_t>(0, static_cast<int64_t>(std::floor(beatPos * static_cast<double>(seqRate) * 4.0))));
                const uint32_t n = static_cast<uint32_t>(std::floor(tm.ph * static_cast<double>(seqRate))) + phraseOff + beatSeq;
                tm.seqN = n;

                int bit = 0;
                if (modeIdx == 0)      bit = std::popcount(n) & 1;
                else if (modeIdx == 1) bit = std::popcount(n & (n >> 1)) & 1;
                else if (modeIdx == 2) {
                    constexpr double phi = 1.6180339887498948482;
                    bit = (static_cast<int64_t>(std::floor(static_cast<double>(n + 2u) * phi)) - static_cast<int64_t>(std::floor(static_cast<double>(n + 1u) * phi)) == 2) ? 1 : 0;
                } else {
                    const uint32_t m = n + 1u;
                    const uint32_t lsb = m & (~m + 1u);
                    const uint32_t odd = m / std::max(1u, lsb);
                    bit = static_cast<int>(((odd - 1u) >> 1) & 1u);
                }

                const float saw = static_cast<float>(tm.ph * 2.0 - 1.0);
                const float subSig = (std::fmod(tm.ph * 0.5, 1.0) < 0.5) ? 0.6f : -0.6f;
                const float invDepth = p3 / 100.0f;
                const float flipped = bit ? -saw : saw;
                float sigL = saw * (1.0f - invDepth) + flipped * invDepth + subSig * (p4 / 150.0f);

                const int bitR = std::popcount(n + 1u) & 1;
                float sigR = saw * (1.0f - invDepth) + (bitR ? -saw : saw) * invDepth + subSig * (p4 / 150.0f);

                const float levels = static_cast<float>(1 << std::clamp(static_cast<int>(std::lround(p5)), 1, 8));
                sigL = std::round(std::clamp(sigL, -1.0f, 1.0f) * levels) / levels;
                sigR = std::round(std::clamp(sigR, -1.0f, 1.0f) * levels) / levels;
                return { sigL, sigR };
            }

            case EngineId::CA1D: {
                const int width = (modeIdx == 0) ? 8 : 16;
                const double rate = std::max(60.0, static_cast<double>(p2) * (hz / 130.0) * (1.0 + static_cast<double>(crossMod) * 0.35));
                ca.acc += rate / sr;
                if (ca.acc >= 1.0) {
                    ca.acc -= std::floor(ca.acc);
                    const int rule1 = static_cast<int>(std::lround(p1)) & 255;
                    ca.reg = stepCaRule(ca.reg, rule1, width);
                    if (modeIdx == 2)
                        ca.reg2 = stepCaRule(ca.reg2, static_cast<int>(std::lround(p3)) & 255, width);

                    const uint16_t mask = static_cast<uint16_t>((1u << width) - 1u);
                    if (ca.reg == 0u || ca.reg == mask) {
                        const int bitPos = (static_cast<int>(std::max<int64_t>(0, static_cast<int64_t>(std::floor(beatPos * 4.0)))) + 3) % width;
                        ca.reg = static_cast<uint16_t>((1u << bitPos) | 1u);
                    }

                    const int64_t stepIdx = static_cast<int64_t>(std::floor(beatPos * 4.0));
                    if ((modeIdx == 3 || p4 > 25.0f) && stepIdx != ca.lastStep) {
                        ca.lastStep = stepIdx;
                        if (rng.nextFloat() * 100.0f < p4)
                            ca.reg = static_cast<uint16_t>(ca.reg ^ (1u << (static_cast<int>(std::abs(stepIdx)) % width)));
                    }
                    ca.rows[static_cast<size_t>(ca.rIdx)] = ca.reg;
                    ca.rIdx = (ca.rIdx + 1) & 63;
                }

                const int rot = std::clamp(static_cast<int>(std::lround(p5)), 0, 7);
                const int low8 = ca.reg & 255;
                const int v1 = ((low8 >> rot) | (low8 << (8 - rot))) & 255;
                const int v2 = (modeIdx == 2) ? ((v1 ^ (ca.reg2 & 255)) & 255) : ((ca.reg >> 8) & 255);
                const float sm = std::clamp(p6 / 100.0f, 0.0f, 0.92f);
                ca.outL = ca.outL * sm + (static_cast<float>(v1 - 128) / 128.0f) * (1.0f - sm);
                ca.outR = ca.outR * sm + (static_cast<float>(((modeIdx == 0) ? v1 : v2) - 128) / 128.0f) * (1.0f - sm);
                return { ca.outL, ca.outR };
            }

            case EngineId::CacheBeat: {
                if (cache.stall > 0) {
                    cache.stall--;
                    return { cache.lastOut * 0.92f, -cache.lastOut * 0.85f };
                }
                cache.tick++;
                const int ways = (modeIdx == 3) ? 1 : std::clamp(static_cast<int>(std::lround(p2)), 1, 8);
                constexpr int sets = 16;
                const int workMask = std::max(8, static_cast<int>(std::lround(p3)));
                const int modStride = static_cast<int>(std::lround(p1 + std::sin(static_cast<float>(beatPos * 3.14159265359)) * (p5 / 100.0f) * 16.0f + crossMod * 12.0f));
                cache.addr = (cache.addr + std::max(1, modStride)) % workMask;

                const int setIdx = cache.addr & (sets - 1);
                const int tag = cache.addr >> 4;
                const int base = setIdx * 8;

                int hitWay = -1;
                for (int w = 0; w < ways; ++w) {
                    if (cache.tags[static_cast<size_t>(base + w)] == tag) { hitWay = w; break; }
                }

                float sig = 0.0f;
                if (hitWay != -1) {
                    cache.hits++;
                    if (modeIdx == 0) cache.ages[static_cast<size_t>(base + hitWay)] = cache.tick;
                    cache.heat[static_cast<size_t>(base + hitWay)] = 1.0f;
                    sig = static_cast<float>(((cache.addr * 19) & 255) - 128) / 160.0f;
                } else {
                    cache.misses++;
                    int victim = 0;
                    if (modeIdx == 2) {
                        victim = static_cast<int>(rng.nextU32() % static_cast<uint32_t>(ways));
                    } else {
                        uint32_t oldest = 0xFFFFFFFFu;
                        for (int w = 0; w < ways; ++w) {
                            if (cache.ages[static_cast<size_t>(base + w)] < oldest) {
                                oldest = cache.ages[static_cast<size_t>(base + w)];
                                victim = w;
                            }
                        }
                    }
                    const int evicted = cache.tags[static_cast<size_t>(base + victim)] & 15;
                    cache.tags[static_cast<size_t>(base + victim)] = tag;
                    cache.ages[static_cast<size_t>(base + victim)] = cache.tick;
                    cache.heat[static_cast<size_t>(base + victim)] = -1.0f;
                    cache.stall = static_cast<int>(std::lround((p4 / 100.0f) * static_cast<float>(std::max(1, static_cast<int>(std::llround(sr / std::max(200.0, hz * 16.0)))))));
                    sig = (static_cast<float>(evicted * 17 - 128) / 128.0f) * (0.4f + p6 / 160.0f) + (p4 / 140.0f) * ((cache.tick & 1u) ? 0.5f : -0.5f);
                }

                if ((cache.tick & 255u) == 0u) {
                    cache.hitRate = static_cast<float>(cache.hits) / static_cast<float>(std::max(1u, cache.hits + cache.misses));
                    cache.hits >>= 1;
                    cache.misses >>= 1;
                    for (float& hv : cache.heat) hv *= 0.88f;
                }
                cache.lastOut = std::clamp(sig, -1.0f, 1.0f);
                return { cache.lastOut, std::tanh(cache.lastOut * 0.8f + (static_cast<float>(setIdx - 8) / 16.0f) * (p6 / 100.0f)) };
            }

            case EngineId::TCP: {
                tcp.tick++;
                const int nFlows = std::clamp(static_cast<int>(std::lround(p6)), 1, 4);
                const float cap = std::max(0.4f, (p3 / 100.0f) * static_cast<float>(nFlows) * 0.95f);
                const float beta = p4 / 100.0f;
                const std::array<float, 4> ratios = {
                    1.0f,
                    1.0f + (p2 / 100.0f) * 0.5f,
                    1.0f + (p2 / 100.0f) * 1.0f,
                    1.0f + (p2 / 100.0f) * 1.5f
                };
                const float jitter = (p5 / 100.0f) * 0.04f;

                float qSum = 0.0f;
                for (int f = 0; f < nFlows; ++f) {
                    const float rate = static_cast<float>((hz * static_cast<double>(ratios[static_cast<size_t>(f)]) * (1.0 + static_cast<double>(crossMod) * 0.25)) / sr);
                    if (modeIdx == 1) { // cubic
                        tcp.tDrop[static_cast<size_t>(f)] += rate * 2.2f;
                        const float k = std::cbrt(tcp.wmax[static_cast<size_t>(f)] * (1.0f - beta));
                        const float dt = tcp.tDrop[static_cast<size_t>(f)] - k;
                        tcp.cwnd[static_cast<size_t>(f)] = std::max(0.05f, tcp.wmax[static_cast<size_t>(f)] + 0.38f * dt * dt * dt);
                    } else {
                        tcp.cwnd[static_cast<size_t>(f)] += rate * (1.0f + (rng.nextFloat() - 0.5f) * jitter * 8.0f);
                    }
                    qSum += tcp.cwnd[static_cast<size_t>(f)];
                }
                tcp.queue = std::min(1.5f, qSum / cap);

                const bool overloaded = (qSum >= cap) || (modeIdx == 2 && qSum > cap * 0.72f && rng.nextFloat() < (qSum / cap) * 0.15f);
                if (overloaded) {
                    tcp.drops++;
                    for (int f = 0; f < nFlows; ++f) {
                        if (modeIdx == 3 && rng.nextFloat() < 0.45f) continue;
                        tcp.wmax[static_cast<size_t>(f)] = std::min(1.2f, tcp.cwnd[static_cast<size_t>(f)]);
                        tcp.cwnd[static_cast<size_t>(f)] = std::max(0.04f, tcp.cwnd[static_cast<size_t>(f)] * beta);
                        tcp.tDrop[static_cast<size_t>(f)] = 0.0f;
                    }
                }

                if ((tcp.tick & 7u) == 0u) {
                    for (int f = 0; f < 4; ++f)
                        tcp.hist[static_cast<size_t>(f)][static_cast<size_t>(tcp.hIdx)] = std::min(1.2f, tcp.cwnd[static_cast<size_t>(f)]);
                    tcp.hIdx = (tcp.hIdx + 1) & 127;
                }

                float outL = 0.0f, outR = 0.0f;
                for (int f = 0; f < nFlows; ++f) {
                    const float s = tcp.cwnd[static_cast<size_t>(f)] * 1.6f - 0.8f;
                    if ((f & 1) == 0) outL += s; else outR += s;
                }
                if (nFlows == 1) outR = outL;
                const float norm = 1.0f / static_cast<float>(std::max(1, (nFlows + 1) / 2));
                return { std::tanh(outL * norm), std::tanh(outR * norm) };
            }

            case EngineId::GCBeat: {
                gc.acc += (hz * 8.0 * (1.0 + static_cast<double>(crossMod) * 0.3)) / sr;
                float sigL = 0.0f, sigR = 0.0f;

                if (gc.sweepPos >= 0) {
                    const int stepAmt = std::max(1, static_cast<int>(std::lround(1.0f + (p5 / 100.0f) * 6.0f)));
                    for (int k = 0; k < stepAmt && gc.sweepPos < 256; ++k) {
                        if (gc.heap[static_cast<size_t>(gc.sweepPos)] > 0) {
                            const float thresh = (modeIdx == 2 && gc.sweepPos < 64) ? (p2 * 1.3f) : p2;
                            if (rng.nextFloat() * 100.0f >= thresh) {
                                gc.heap[static_cast<size_t>(gc.sweepPos)] = 0;
                                gc.liveCount = std::max(0, gc.liveCount - 1);
                            }
                        }
                        gc.sweepPos++;
                    }
                    if (gc.sweepPos >= 256) {
                        if (modeIdx == 1) {
                            int w = 0;
                            for (int r = 0; r < 256; ++r)
                                if (gc.heap[static_cast<size_t>(r)] > 0)
                                    gc.heap[static_cast<size_t>(w++)] = gc.heap[static_cast<size_t>(r)];
                            for (; w < 256; ++w) gc.heap[static_cast<size_t>(w)] = 0;
                            gc.ptr = gc.liveCount & 255;
                        }
                        gc.sweepPos = -1;
                    }
                    sigL = static_cast<float>(((gc.sweepPos * 9) & 255) - 128) / 128.0f;
                    sigR = static_cast<float>(gc.liveCount - 128) / 128.0f;
                } else if (gc.acc >= 1.0) {
                    gc.acc -= std::floor(gc.acc);
                    const int sz = std::max(1, static_cast<int>(std::lround(p4)));
                    const uint8_t val = static_cast<uint8_t>(64 + ((gc.ptr * 13 + static_cast<int>(std::floor(beatPos * 19.0))) & 191));
                    for (int k = 0; k < sz; ++k) {
                        const int slot = (gc.ptr + k) & 255;
                        if (gc.heap[static_cast<size_t>(slot)] == 0) gc.liveCount++;
                        gc.heap[static_cast<size_t>(slot)] = val;
                    }
                    const int churnMask = std::max(0, static_cast<int>(std::lround(p6 / 16.0f)));
                    gc.ptr = (gc.ptr + sz + (p6 > 20.0f ? ((gc.ptr * 7) & churnMask) : 0)) & 255;

                    if (modeIdx == 3 && (gc.ptr & 7) == 0) {
                        const int drop = (gc.ptr - 37 + 256) & 255;
                        if (gc.heap[static_cast<size_t>(drop)] > 0) {
                            gc.heap[static_cast<size_t>(drop)] = 0;
                            gc.liveCount = std::max(0, gc.liveCount - 1);
                        }
                    }
                    if ((static_cast<float>(gc.liveCount) / 256.0f) * 100.0f >= p3) {
                        gc.sweepPos = 0;
                        gc.gcRuns++;
                    }
                    sigL = static_cast<float>(gc.ptr - 128) / 128.0f;
                    sigR = static_cast<float>(static_cast<int>(gc.heap[static_cast<size_t>(gc.ptr)]) - 128) / 128.0f;
                } else {
                    sigL = static_cast<float>(gc.ptr - 128) / 128.0f;
                    sigR = static_cast<float>(static_cast<int>(gc.heap[static_cast<size_t>(gc.ptr)]) - 128) / 128.0f;
                }
                return { sigL * 0.85f, sigR * 0.85f };
            }

            case EngineId::BWT: {
                bwt.blockTick++;
                if ((bwt.blockTick & 511u) == 0u) {
                    const float mut = p5 / 100.0f;
                    const float grit = p3 / 100.0f;
                    const int bStep = static_cast<int>(std::floor(beatPos * 4.0));
                    for (int i = 0; i < 64; ++i) {
                        const float baseWave = 128.0f + 100.0f * std::sin((static_cast<float>(i) / 64.0f) * 6.2831853f + static_cast<float>(bStep) * mut * 0.7f);
                        const float sawGrit = static_cast<float>((i * (4 + (bStep & 3))) & 255);
                        float v = baseWave * (1.0f - grit) + sawGrit * grit;
                        if (modeIdx == 3) v = v * 0.55f + static_cast<float>(bwt.out[static_cast<size_t>(i)]) * 0.45f;
                        bwt.src[static_cast<size_t>(i)] = static_cast<uint8_t>(static_cast<int>(std::lround(v)) & 255);
                    }
                    auto res = runBwtBlock64(bwt.src, modeIdx == 1 ? 0.0f : p2, static_cast<int>(std::lround(p4 * 1.2f)), modeIdx == 2);
                    bwt.out = res.out;
                    bwt.mtf = res.mtf;
                    bwt.primary = res.primary;
                }

                bwt.ph = std::fmod(bwt.ph + (hz * (1.0 + static_cast<double>(crossMod) * 0.25) * 64.0) / sr, 64.0);
                if (bwt.ph < 0.0) bwt.ph += 64.0;
                const int i0 = static_cast<int>(bwt.ph) & 63;
                const int i1 = (i0 + 1) & 63;
                const float frac = static_cast<float>(bwt.ph - std::floor(bwt.ph));
                const float vL = static_cast<float>(bwt.out[static_cast<size_t>(i0)]) * (1.0f - frac) + static_cast<float>(bwt.out[static_cast<size_t>(i1)]) * frac;
                const int skew = std::clamp(static_cast<int>(std::lround(p6)), 0, 32);
                const float vR = static_cast<float>(bwt.out[static_cast<size_t>((i0 + skew) & 63)]) * (1.0f - frac) + static_cast<float>(bwt.out[static_cast<size_t>((i1 + skew) & 63)]) * frac;
                return { (vL - 128.0f) / 128.0f, (vR - 128.0f) / 128.0f };
            }

            case EngineId::BusSurf: {
                const auto& roms = getBuiltinRoms();
                const uint8_t* romPtr = roms.font.data();
                size_t romLen = roms.font.size();
                if (modeIdx == 3 && customRomPtr != nullptr && customRomLen > 16) {
                    romPtr = customRomPtr;
                    romLen = customRomLen;
                } else if (modeIdx == 1) {
                    romPtr = roms.png.data();
                    romLen = roms.png.size();
                } else if (modeIdx == 2) {
                    romPtr = roms.ops.data();
                    romLen = roms.ops.size();
                }

                const size_t win = static_cast<size_t>(std::clamp(static_cast<int>(std::lround(p2)), 16, static_cast<int>(std::min<size_t>(romLen, 512))));
                const size_t maxOff = (romLen > win) ? (romLen - win) : 0;
                const size_t offset = static_cast<size_t>(std::floor((p3 / 100.0f) * static_cast<float>(maxOff)));
                const size_t stride = static_cast<size_t>(std::max(1, static_cast<int>(std::lround(p5))));

                bus.ph = std::fmod(bus.ph + (hz * (1.0 + static_cast<double>(crossMod) * 0.25) * static_cast<double>(win)) / sr, static_cast<double>(win));
                if (bus.ph < 0.0) bus.ph += static_cast<double>(win);

                const size_t stepXor = static_cast<size_t>(std::lround((p4 / 100.0f) * static_cast<float>(win - 1)));
                const size_t beatTag = static_cast<size_t>(std::max<int64_t>(0, static_cast<int64_t>(std::floor(beatPos * 4.0)))) * 13u;
                const size_t rel = ((static_cast<size_t>(bus.ph) * stride) ^ (beatTag & stepXor)) % win;
                const size_t addr = (offset + rel) % romLen;
                bus.lastAddr = static_cast<int>(addr);

                const int bits = std::clamp(static_cast<int>(std::lround(p6)), 1, 8);
                const uint8_t mask = static_cast<uint8_t>((256 - (1 << (8 - bits))) & 255);
                const uint8_t bL = romPtr[addr] & mask;
                const uint8_t bR = romPtr[(addr + (win >> 2)) % romLen] & mask;
                bus.lastByte = bL;
                return { static_cast<float>(static_cast<int>(bL) - 128) / 128.0f, static_cast<float>(static_cast<int>(bR) - 128) / 128.0f };
            }

            case EngineId::Count:
            default:
                return { 0.0f, 0.0f };
        }
    }

    void captureSnapshot(
        EngineVisSnapshot& snap,
        EngineId id,
        int modeIdx,
        const std::array<float, 6>& params,
        double sr,
        const uint8_t* customRomPtr = nullptr,
        size_t customRomLen = 0
    ) const {
        snap.engineId = id;
        snap.modeIdx = modeIdx;
        snap.params = params;
        snap.sampleRate = sr;

        switch (id) {
            case EngineId::LZ77:
                snap.lzWPos = lz.wPos;
                snap.lzLastDist = lz.lastDist;
                for (int i = 0; i < 128; ++i)
                    snap.lzDictTail[static_cast<size_t>(i)] = lz.dict[static_cast<size_t>((lz.wPos - 128 + i + 2048) & 2047)];
                break;
            case EngineId::FloatPun:
                snap.fpLastBits = fp.lastBits;
                snap.fpLastFloat = fp.lastFloat;
                break;
            case EngineId::Subleq:
                snap.subRam = sub.ram;
                snap.subPc = sub.pc;
                snap.subLastA = sub.lastA;
                snap.subLastB = sub.lastB;
                snap.subBusVal = sub.busVal;
                break;
            case EngineId::Hilbert: {
                snap.hilbCount = hilb.trailCount;
                const int start = (hilb.trailHead - hilb.trailCount + 220) % 220;
                for (int i = 0; i < hilb.trailCount; ++i) {
                    const size_t idx = static_cast<size_t>((start + i) % 220);
                    snap.hilbX[static_cast<size_t>(i)] = hilb.trailX[idx];
                    snap.hilbY[static_cast<size_t>(i)] = hilb.trailY[idx];
                }
                break;
            }
            case EngineId::ThueMorse:
                snap.tmSeqN = tm.seqN;
                break;
            case EngineId::CA1D:
                snap.caReg = ca.reg;
                snap.caRows = ca.rows;
                snap.caRIdx = ca.rIdx;
                break;
            case EngineId::CacheBeat:
                snap.cacheHeat = cache.heat;
                snap.cacheHitRate = cache.hitRate;
                snap.cacheAddr = cache.addr;
                break;
            case EngineId::TCP:
                snap.tcpHist = tcp.hist;
                snap.tcpHIdx = tcp.hIdx;
                snap.tcpQueue = tcp.queue;
                snap.tcpDrops = tcp.drops;
                break;
            case EngineId::GCBeat:
                snap.gcHeap = gc.heap;
                snap.gcPtr = gc.ptr;
                snap.gcSweepPos = gc.sweepPos;
                snap.gcLiveCount = gc.liveCount;
                snap.gcRuns = gc.gcRuns;
                break;
            case EngineId::BWT:
                snap.bwtSrc = bwt.src;
                snap.bwtOut = bwt.out;
                snap.bwtPrimary = bwt.primary;
                break;
            case EngineId::BusSurf: {
                const auto& roms = getBuiltinRoms();
                const uint8_t* romPtr = roms.font.data();
                size_t romLen = roms.font.size();
                if (modeIdx == 3 && customRomPtr != nullptr && customRomLen > 16) {
                    romPtr = customRomPtr;
                    romLen = customRomLen;
                } else if (modeIdx == 1) {
                    romPtr = roms.png.data();
                    romLen = roms.png.size();
                } else if (modeIdx == 2) {
                    romPtr = roms.ops.data();
                    romLen = roms.ops.size();
                }
                const int winStart = std::max(0, (bus.lastAddr & ~15) - 32);
                snap.busWinStart = winStart;
                snap.busLastAddr = bus.lastAddr;
                snap.busLastByte = bus.lastByte;
                snap.busRomLen = static_cast<int>(romLen);
                for (int i = 0; i < 72; ++i)
                    snap.busWindow[static_cast<size_t>(i)] = romPtr[(static_cast<size_t>(winStart) + static_cast<size_t>(i)) % romLen];
                break;
            }
            case EngineId::Count:
            default:
                break;
        }
    }
};

} // namespace irq
