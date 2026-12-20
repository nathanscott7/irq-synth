#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../dsp/IrqTuning.h"
#include "IrqLookAndFeel.h"

#include <functional>
#include <vector>

namespace irq_ui {

class IrqKeyboard : public juce::Component {
public:
    ThemeColors theme = ThemeColors::dark();
    std::function<void(int midiNote, float vel, double customHz)> onNoteOn;
    std::function<void(int midiNote)> onNoteOff;

    void configure(bool microtonalMode, const irq::ScaleDef& scale, int octave, int keyRoot, const ThemeColors& t) {
        microtonal = microtonalMode;
        activeScale = scale;
        baseOctave = octave;
        rootPc = keyRoot;
        theme = t;
        rebuildKeys();
        repaint();
    }

    void paint(juce::Graphics& g) override {
        auto bounds = getLocalBounds().toFloat();
        g.setColour(theme.bg);
        g.fillRoundedRectangle(bounds, 7.0f);

        // Draw white / isomorphic keys first
        for (const auto& k : keys) {
            if (k.isBlack) continue;
            const bool down = (k.id == heldKeyId);
            g.setColour(down ? theme.primary : theme.card);
            g.fillRoundedRectangle(k.rect.reduced(0.8f), 4.0f);
            g.setColour(down ? theme.primary : (k.isOctave ? theme.c4 : theme.border));
            g.drawRoundedRectangle(k.rect.reduced(0.8f), 4.0f, k.isOctave ? 1.8f : 1.0f);

            g.setFont(juce::Font(juce::FontOptions(10.0f)));
            g.setColour(down ? theme.primaryFg : theme.muted);
            g.drawText(k.label, k.rect.withTrimmedTop(k.rect.getHeight() - 18.0f), juce::Justification::centred);
        }

        // Draw black keys on top
        for (const auto& k : keys) {
            if (!k.isBlack) continue;
            const bool down = (k.id == heldKeyId);
            g.setColour(down ? theme.primary : theme.fg.withAlpha(0.88f));
            g.fillRoundedRectangle(k.rect, 3.5f);
            g.setColour(theme.border);
            g.drawRoundedRectangle(k.rect, 3.5f, 1.0f);
        }
    }

    void resized() override { rebuildKeys(); }

    void mouseDown(const juce::MouseEvent& e) override { handlePointer(e.position); }
    void mouseDrag(const juce::MouseEvent& e) override { handlePointer(e.position); }
    void mouseUp(const juce::MouseEvent&) override { releaseHeld(); }

private:
    struct KeyCell {
        int id = -1;
        int midiNote = 60;
        double customHz = 0.0;
        bool isBlack = false;
        bool isOctave = false;
        juce::Rectangle<float> rect;
        juce::String label;
    };

    bool microtonal = false;
    irq::ScaleDef activeScale;
    int baseOctave = 3;
    int rootPc = 9;
    std::vector<KeyCell> keys;
    int heldKeyId = -1;

    void releaseHeld() {
        if (heldKeyId >= 0) {
            const int prev = heldKeyId;
            heldKeyId = -1;
            if (onNoteOff) onNoteOff(prev);
            repaint();
        }
    }

    void handlePointer(juce::Point<float> pos) {
        int hitIdx = -1;
        // Black keys have z-order priority
        for (int i = static_cast<int>(keys.size()) - 1; i >= 0; --i) {
            if (keys[static_cast<size_t>(i)].isBlack && keys[static_cast<size_t>(i)].rect.contains(pos)) {
                hitIdx = i;
                break;
            }
        }
        if (hitIdx < 0) {
            for (int i = 0; i < static_cast<int>(keys.size()); ++i) {
                if (!keys[static_cast<size_t>(i)].isBlack && keys[static_cast<size_t>(i)].rect.contains(pos)) {
                    hitIdx = i;
                    break;
                }
            }
        }
        if (hitIdx < 0) return;

        const auto& k = keys[static_cast<size_t>(hitIdx)];
        if (k.id != heldKeyId) {
            if (heldKeyId >= 0 && onNoteOff) onNoteOff(heldKeyId);
            heldKeyId = k.id;
            if (onNoteOn) onNoteOn(k.midiNote, 0.9f, k.customHz);
            repaint();
        }
    }

    void rebuildKeys() {
        keys.clear();
        const float w = static_cast<float>(getWidth());
        const float h = static_cast<float>(getHeight());
        if (w <= 4.0f || h <= 4.0f) return;

        static constexpr const char* kNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

        if (microtonal && !activeScale.steps.empty()) {
            const int nSteps = static_cast<int>(activeScale.steps.size());
            const int total = std::clamp(nSteps * 2 + 1, 10, 28);
            const int rootMidi = (baseOctave + 1) * 12 + rootPc;
            const float kw = w / static_cast<float>(total);
            for (int d = 0; d < total; ++d) {
                const double hz = irq::degreeToHz(d, activeScale, rootMidi);
                const bool isOct = (d % nSteps) == 0;
                keys.push_back({
                    200 + d,
                    rootMidi + d,
                    hz,
                    false,
                    isOct,
                    juce::Rectangle<float>(static_cast<float>(d) * kw, 0.0f, kw, h),
                    isOct ? (juce::String(kNames[rootPc]) + juce::String(baseOctave + d / nSteps)) : juce::String(d % nSteps)
                });
            }
            return;
        }

        // Standard 2-octave chromatic piano bed (25 keys: C..C)
        const int startMidi = (baseOctave + 1) * 12;
        static constexpr bool kIsBlack[12] = { false, true, false, true, false, false, true, false, true, false, true, false };
        constexpr int whiteCount = 15;
        const float ww = w / static_cast<float>(whiteCount);
        const float bw = ww * 0.62f;
        const float bh = h * 0.60f;

        int wIdx = 0;
        for (int s = 0; s < 25; ++s) {
            const int m = startMidi + s;
            const int pc = m % 12;
            if (!kIsBlack[pc]) {
                keys.push_back({
                    m, m, 0.0, false, pc == 0,
                    juce::Rectangle<float>(static_cast<float>(wIdx) * ww, 0.0f, ww, h),
                    pc == 0 ? ("C" + juce::String(m / 12 - 1)) : juce::String(kNames[pc])
                });
                wIdx++;
            } else {
                const float bx = static_cast<float>(wIdx) * ww - bw * 0.5f;
                keys.push_back({
                    m, m, 0.0, true, false,
                    juce::Rectangle<float>(bx, 0.0f, bw, bh),
                    ""
                });
            }
        }
    }
};

} // namespace irq_ui
