#pragma once

#include "IrqEngines.h"
#include "IrqTuning.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace irq {

struct SlotConfig {
    EngineId engineId = EngineId::LZ77;
    bool enabled = true;
    int modeIdx = 0;
    std::array<float, 6> nativeParams{};
    float clockMult = 1.0f;
    float level = 0.85f;
    float pan = -0.2f;
};

struct SynthRenderParams {
    SlotConfig slotA;
    SlotConfig slotB;
    int selectedSlot = 0; // 0 = A, 1 = B
    bool isPlaying = true;
    bool gateMode = false;
    bool gateOpen = false;
    float gateVelocity = 0.9f;
    double liveHz = 0.0;
    double pitchBendSemitones = 0.0;
    double bpm = 120.0;
    double hostBeat = -1.0; // >= 0 when DAW playhead supplies exact beat position
    float crossDepth = 0.0f; // 0..1
    CrossMode crossMode = CrossMode::Mod;
    bool warmDac = true;
    float masterVolume = 0.55f;

    bool scaleEnabled = false;
    int rootMidi = 57; // A3
    const ScaleDef* activeScale = nullptr;

    const uint8_t* customRomPtr = nullptr;
    size_t customRomLen = 0;
};

// Simple 2-pole Butterworth biquad (zero allocation, per-channel)
struct StereoBiquad {
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float z1L = 0.0f, z2L = 0.0f, z1R = 0.0f, z2R = 0.0f;
    double lastSr = 0.0;
    double lastCutoff = 0.0;

    void reset() { z1L = z2L = z1R = z2R = 0.0f; }

    void setLowpass(double sr, double cutoffHz, double q = 0.70710678) {
        const double clamped = std::clamp(cutoffHz, 40.0, sr * 0.45);
        if (std::abs(sr - lastSr) < 1.0 && std::abs(clamped - lastCutoff) < 0.5) return;
        lastSr = sr;
        lastCutoff = clamped;
        const double w0 = 6.283185307179586 * clamped / sr;
        const double cw = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = static_cast<float>(((1.0 - cw) * 0.5) / a0);
        b1 = static_cast<float>((1.0 - cw) / a0);
        b2 = b0;
        a1 = static_cast<float>((-2.0 * cw) / a0);
        a2 = static_cast<float>((1.0 - alpha) / a0);
    }

    void processSample(float& l, float& r) {
        const float yL = b0 * l + z1L;
        z1L = b1 * l - a1 * yL + z2L;
        z2L = b2 * l - a2 * yL;
        l = yL;

        const float yR = b0 * r + z1R;
        z1R = b1 * r - a1 * yR + z2R;
        z2R = b2 * r - a2 * yR;
        r = yR;
    }
};

struct IrqSynthCore {
    SlotEngineBank bankA{ 0x13579BDFu };
    SlotEngineBank bankB{ 0x2468ACE1u };

    double sampleRate = 44100.0;
    double globalBeat = 0.0;
    float gateEnv = 0.0f;
    float meterA = 0.0f;
    float meterB = 0.0f;

    // 1-pole DC blocker state
    float dcXL = 0.0f, dcYL = 0.0f;
    float dcXR = 0.0f, dcYR = 0.0f;

    // DAC Warm/Raw low-pass filter
    StereoBiquad dacLpf;

    // Stereo Oscilloscope ring buffer (256 samples)
    static constexpr int kScopeN = 256;
    std::array<float, kScopeN> scopeL{};
    std::array<float, kScopeN> scopeR{};
    int scopeIdx = 0;

    void prepare(double sr) {
        sampleRate = std::max(8000.0, sr);
        dacLpf.reset();
        dacLpf.setLowpass(sampleRate, 4800.0);
        dcXL = dcYL = dcXR = dcYR = 0.0f;
    }

    void resetSlot(int slotIdx, EngineId engineId) {
        if (slotIdx == 0) bankA.resetEngine(engineId);
        else bankB.resetEngine(engineId);
    }

    void resetBeat() {
        globalBeat = 0.0;
    }

    void renderBlock(float* outL, float* outR, int numSamples, const SynthRenderParams& rp) {
        const bool gateActive = rp.gateMode && (rp.gateOpen || gateEnv > 0.0005f);
        if (!rp.isPlaying && !gateActive) {
            std::fill(outL, outL + numSamples, 0.0f);
            std::fill(outR, outR + numSamples, 0.0f);
            meterA *= 0.85f;
            meterB *= 0.85f;
            return;
        }

        if (rp.hostBeat >= 0.0) {
            globalBeat = rp.hostBeat;
        }

        const double beatInc = (std::clamp(rp.bpm, 40.0, 240.0) / 60.0) / sampleRate;
        const double bend = std::pow(2.0, rp.pitchBendSemitones / 12.0);
        const float cross = std::clamp(rp.crossDepth, 0.0f, 1.0f);
        dacLpf.setLowpass(sampleRate, rp.warmDac ? 4800.0 : 19500.0);

        const float panAngleA = (std::clamp(rp.slotA.pan, -1.0f, 1.0f) + 1.0f) * 0.78539816339f;
        const float panAngleB = (std::clamp(rp.slotB.pan, -1.0f, 1.0f) + 1.0f) * 0.78539816339f;
        const float cosA = std::cos(panAngleA), sinA = std::sin(panAngleA);
        const float cosB = std::cos(panAngleB), sinB = std::sin(panAngleB);
        const float normMix = (rp.slotA.enabled && rp.slotB.enabled) ? 0.72f : 0.92f;
        const float vol = std::clamp(rp.masterVolume, 0.0f, 1.0f);

        // Compute base frequencies once per block (pitch bend / key / quantization)
        auto computeHz = [&](const SlotConfig& sc, int slotIndex) -> double {
            const double rawHz = (rp.liveHz > 0.0 && rp.selectedSlot == slotIndex)
                ? rp.liveHz
                : static_cast<double>(sc.nativeParams[0] > 0.0f ? sc.nativeParams[0] : 130.0f);
            const double bent = rawHz * bend;
            if (rp.scaleEnabled && rp.activeScale != nullptr)
                return quantizeHz(bent, true, *rp.activeScale, rp.rootMidi);
            return bent;
        };

        const double hzA = computeHz(rp.slotA, 0);
        const double hzB = computeHz(rp.slotB, 1);

        float pkA = 0.0f, pkB = 0.0f;

        for (int i = 0; i < numSamples; ++i) {
            if (rp.isPlaying || rp.hostBeat >= 0.0)
                globalBeat += beatInc;

            const float envTarget = rp.gateMode ? (rp.gateOpen ? rp.gateVelocity : 0.0f) : 1.0f;
            gateEnv += (envTarget - gateEnv) * (rp.gateOpen ? 0.025f : 0.004f);
            const float envGain = rp.gateMode ? gateEnv : 1.0f;

            float aL = 0.0f, aR = 0.0f, bL = 0.0f, bR = 0.0f;

            if (rp.slotA.enabled) {
                std::tie(aL, aR) = bankA.step(
                    rp.slotA.engineId, rp.slotA.nativeParams, rp.slotA.modeIdx,
                    sampleRate, hzA, globalBeat * static_cast<double>(rp.slotA.clockMult), 0.0f,
                    rp.customRomPtr, rp.customRomLen
                );
                aL *= rp.slotA.level;
                aR *= rp.slotA.level;
                pkA = std::max(pkA, std::max(std::abs(aL), std::abs(aR)));
            }

            if (rp.slotB.enabled) {
                const float crossIn = (rp.crossMode == CrossMode::Mod && rp.slotA.enabled)
                    ? ((aL + aR) * 0.5f * cross) : 0.0f;
                std::tie(bL, bR) = bankB.step(
                    rp.slotB.engineId, rp.slotB.nativeParams, rp.slotB.modeIdx,
                    sampleRate, hzB, globalBeat * static_cast<double>(rp.slotB.clockMult), crossIn,
                    rp.customRomPtr, rp.customRomLen
                );

                if (rp.slotA.enabled && cross > 0.01f) {
                    if (rp.crossMode == CrossMode::Ring) {
                        bL = bL * (1.0f - cross) + (bL * aL * 1.4f) * cross;
                        bR = bR * (1.0f - cross) + (bR * aR * 1.4f) * cross;
                    } else if (rp.crossMode == CrossMode::Xor) {
                        const int iBL = std::clamp(static_cast<int>(bL * 127.0f + 128.0f), 0, 255);
                        const int iAL = std::clamp(static_cast<int>(aL * 127.0f + 128.0f), 0, 255);
                        const int iBR = std::clamp(static_cast<int>(bR * 127.0f + 128.0f), 0, 255);
                        const int iAR = std::clamp(static_cast<int>(aR * 127.0f + 128.0f), 0, 255);
                        const float xL = static_cast<float>((iBL ^ iAL) - 128) / 128.0f;
                        const float xR = static_cast<float>((iBR ^ iAR) - 128) / 128.0f;
                        bL = bL * (1.0f - cross) + xL * cross;
                        bR = bR * (1.0f - cross) + xR * cross;
                    }
                }
                bL *= rp.slotB.level;
                bR *= rp.slotB.level;
                pkB = std::max(pkB, std::max(std::abs(bL), std::abs(bR)));
            }

            float fL = (aL * cosA + bL * cosB) * envGain * normMix;
            float fR = (aR * sinA + bR * sinB) * envGain * normMix;

            // 1-pole DC blocker (~20 Hz)
            const float yL = fL - dcXL + 0.996f * dcYL; dcXL = fL; dcYL = yL;
            const float yR = fR - dcXR + 0.996f * dcYR; dcXR = fR; dcYR = yR;
            fL = yL;
            fR = yR;

            // Warm / Raw DAC 2-pole lowpass
            dacLpf.processSample(fL, fR);

            // Soft limiter + Master Volume + NaN/Inf safety guard
            fL = std::isfinite(fL) ? std::tanh(fL * 1.15f) * vol : 0.0f;
            fR = std::isfinite(fR) ? std::tanh(fR * 1.15f) * vol : 0.0f;

            outL[i] = fL;
            outR[i] = fR;

            if ((i & 3) == 0) {
                scopeL[static_cast<size_t>(scopeIdx)] = fL;
                scopeR[static_cast<size_t>(scopeIdx)] = fR;
                scopeIdx = (scopeIdx + 1) & (kScopeN - 1);
            }
        }

        meterA = meterA * 0.65f + pkA * 0.35f;
        meterB = meterB * 0.65f + pkB * 0.35f;
    }

    void captureActiveSnapshot(EngineVisSnapshot& snap, const SynthRenderParams& rp) const {
        if (rp.selectedSlot == 0) {
            bankA.captureSnapshot(snap, rp.slotA.engineId, rp.slotA.modeIdx, rp.slotA.nativeParams, sampleRate, rp.customRomPtr, rp.customRomLen);
        } else {
            bankB.captureSnapshot(snap, rp.slotB.engineId, rp.slotB.modeIdx, rp.slotB.nativeParams, sampleRate, rp.customRomPtr, rp.customRomLen);
        }
    }
};

} // namespace irq
