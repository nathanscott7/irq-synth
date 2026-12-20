#include "dsp/IrqSynthCore.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#define IRQ_CHECK(cond, msg)                                                   \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::cerr << "FAIL [" << __LINE__ << "]: " << (msg) << "\n";       \
            std::exit(1);                                                      \
        }                                                                      \
    } while (0)

int main() {
    std::cout << "Running IRQ C++20 DSP verification suite...\n";

    // 1. Verify all 11 engines x 3 factory presets = 33 patches
    const auto& allMeta = irq::getAllEngineMeta();
    constexpr int kBlockSize = 4096;
    std::vector<float> bufL(kBlockSize), bufR(kBlockSize);

    int totalPresetsTested = 0;
    for (int e = 0; e < static_cast<int>(irq::EngineId::Count); ++e) {
        const auto engId = static_cast<irq::EngineId>(e);
        const auto& meta = allMeta[static_cast<size_t>(e)];
        for (int pr = 0; pr < 3; ++pr) {
            const auto& preset = meta.presets[static_cast<size_t>(pr)];

            irq::IrqSynthCore core;
            core.prepare(44100.0);

            irq::SynthRenderParams rp;
            rp.isPlaying = true;
            rp.gateMode = false;
            rp.bpm = 124.0;
            rp.masterVolume = 0.8f;
            rp.slotA.engineId = engId;
            rp.slotA.enabled = true;
            rp.slotA.modeIdx = preset.modeIdx;
            rp.slotA.nativeParams = preset.params;
            rp.slotA.level = 0.85f;
            rp.slotA.pan = 0.0f;
            rp.slotB.enabled = false;

            core.renderBlock(bufL.data(), bufR.data(), kBlockSize, rp);

            double sumSq = 0.0;
            float maxAbs = 0.0f;
            for (int i = 0; i < kBlockSize; ++i) {
                IRQ_CHECK(std::isfinite(bufL[static_cast<size_t>(i)]), "NaN/Inf in Left channel");
                IRQ_CHECK(std::isfinite(bufR[static_cast<size_t>(i)]), "NaN/Inf in Right channel");
                const float aL = std::abs(bufL[static_cast<size_t>(i)]);
                const float aR = std::abs(bufR[static_cast<size_t>(i)]);
                maxAbs = std::max(maxAbs, std::max(aL, aR));
                sumSq += static_cast<double>(aL * aL + aR * aR);
            }
            const double rms = std::sqrt(sumSq / static_cast<double>(kBlockSize * 2));
            IRQ_CHECK(maxAbs <= 1.001f, "Output exceeded [-1, 1] bounds");
            IRQ_CHECK(rms > 0.002, std::string("Engine produced silence: ") + meta.name + " / " + preset.name);

            irq::EngineVisSnapshot snap;
            core.captureActiveSnapshot(snap, rp);
            IRQ_CHECK(snap.engineId == engId, "Snapshot engine ID mismatch");

            // Also verify round-trip parameter normalization/denormalization
            for (int k = 0; k < 6; ++k) {
                const float norm = meta.normalize(k, preset.params[static_cast<size_t>(k)]);
                const float back = meta.denormalize(k, norm);
                IRQ_CHECK(std::abs(back - preset.params[static_cast<size_t>(k)]) <= meta.knobs[static_cast<size_t>(k)].step + 0.01f,
                          "Knob round-trip mismatch");
            }
            totalPresetsTested++;
        }
    }
    std::cout << "  OK: All 11 engines x 3 presets (" << totalPresetsTested << " patches) rendered cleanly.\n";

    // 2. Test Dual-Slot Cross-IRQ (MOD, RING, XOR)
    for (int cm = 0; cm < 3; ++cm) {
        irq::IrqSynthCore core;
        core.prepare(48000.0);
        irq::SynthRenderParams rp;
        rp.isPlaying = true;
        rp.slotA.engineId = irq::EngineId::LZ77;
        rp.slotA.enabled = true;
        rp.slotA.nativeParams = allMeta[0].presets[0].params;
        rp.slotB.engineId = irq::EngineId::Subleq;
        rp.slotB.enabled = true;
        rp.slotB.nativeParams = allMeta[2].presets[0].params;
        rp.crossDepth = 0.75f;
        rp.crossMode = static_cast<irq::CrossMode>(cm);
        rp.masterVolume = 0.7f;

        core.renderBlock(bufL.data(), bufR.data(), kBlockSize, rp);
        double energy = 0.0;
        for (int i = 0; i < kBlockSize; ++i) {
            IRQ_CHECK(std::isfinite(bufL[static_cast<size_t>(i)]) && std::isfinite(bufR[static_cast<size_t>(i)]), "Cross-IRQ NaN");
            energy += static_cast<double>(bufL[static_cast<size_t>(i)] * bufL[static_cast<size_t>(i)]);
        }
        IRQ_CHECK(energy > 0.1, "Cross-IRQ output silent");
    }
    std::cout << "  OK: Dual-slot Cross-IRQ (MOD / RING / XOR) verified.\n";

    // 3. Test Scala (.scl) parser & microtonal quantization
    const std::string sampleScl =
        "! slendro_test.scl\n"
        "Javanese 5-Tone Test\n"
        " 5\n"
        "!\n"
        " 240.0\n"
        " 480.0\n"
        " 3/2\n"
        " 960.0\n"
        " 2/1\n";
    irq::ScaleDef parsed;
    std::string err;
    IRQ_CHECK(irq::parseScalaFile(sampleScl, parsed, err), "Valid .scl failed to parse: " + err);
    IRQ_CHECK(parsed.steps.size() == 5, "Expected 5 steps in .scl");
    IRQ_CHECK(std::abs(parsed.steps[2] - 701.955) < 0.01, "3/2 ratio cents mismatch");
    IRQ_CHECK(std::abs(parsed.steps[4] - 1200.0) < 0.01, "2/1 octave cents mismatch");

    const double qHz = irq::quantizeHz(435.0, true, parsed, 69); // A4 = 440 Hz root
    IRQ_CHECK(std::abs(qHz - 440.0) < 0.5, "quantizeHz should snap 435 Hz to 440 Hz root");

    const double fifthHz = irq::degreeToHz(3, parsed, 69); // 3/2 above 440 Hz = 660 Hz
    IRQ_CHECK(std::abs(fifthHz - 660.0) < 0.5, "degreeToHz 3/2 fifth mismatch");
    std::cout << "  OK: Scala (.scl) parser & microtonal tuning verified.\n";

    // 4. Test Custom User ROM surfing in BusSurf mode 3
    std::vector<uint8_t> customRom(512);
    for (size_t i = 0; i < customRom.size(); ++i)
        customRom[i] = static_cast<uint8_t>((i * 37u + 19u) & 255u);
    {
        irq::IrqSynthCore core;
        core.prepare(44100.0);
        irq::SynthRenderParams rp;
        rp.isPlaying = true;
        rp.slotA.engineId = irq::EngineId::BusSurf;
        rp.slotA.enabled = true;
        rp.slotA.modeIdx = 3; // User File
        rp.slotA.nativeParams = allMeta[10].presets[0].params;
        rp.customRomPtr = customRom.data();
        rp.customRomLen = customRom.size();
        core.renderBlock(bufL.data(), bufR.data(), kBlockSize, rp);

        irq::EngineVisSnapshot snap;
        core.captureActiveSnapshot(snap, rp);
        IRQ_CHECK(snap.busRomLen == 512, "Custom ROM length not captured in snapshot");
    }
    std::cout << "  OK: Custom binary ROM surfing verified.\n";

    std::cout << "ALL IRQ DSP TESTS PASSED.\n";
    return 0;
}
