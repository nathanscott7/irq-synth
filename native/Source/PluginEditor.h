#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "ui/IrqLookAndFeel.h"
#include "ui/IrqVisualizer.h"
#include "ui/IrqKeyboard.h"

#include <array>
#include <memory>
#include <vector>

class IrqAudioProcessorEditor : public juce::AudioProcessorEditor,
                                private juce::Timer {
public:
    explicit IrqAudioProcessorEditor(IrqAudioProcessor&);
    ~IrqAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;
    bool keyStateChanged(bool isKeyDown) override;

private:
    IrqAudioProcessor& proc;
    irq_ui::IrqLookAndFeel lnf;

    // Top Transport & Master Header
    juce::Label titleLabel;
    juce::TextButton playBtn{ "Play" };
    juce::Slider bpmSlider;
    juce::TextButton tapBtn{ "Tap" };
    juce::TextButton hostSyncBtn{ "Host Sync" };
    juce::TextButton dacBtn{ "DAC: Warm" };
    juce::TextButton gateBtn{ "Kbd: Free" };
    juce::Slider masterVolSlider;
    juce::TextButton wavBtn{ "WAV" };
    juce::TextButton themeBtn{ "Light" };

    // Dual-Slot A / Cross-IRQ / Slot B Strip
    struct SlotUi {
        juce::TextButton selectBtn;
        juce::TextButton enableBtn{ "ON" };
        juce::Label engineBadge;
        juce::ComboBox clockBox;
        juce::Slider levelSlider;
        juce::Slider panSlider;
        float meter = 0.0f;
    };
    SlotUi slotA, slotB;
    juce::ComboBox crossModeBox;
    juce::Slider crossDepthSlider;
    juce::Label crossLabel;

    // 11-Engine Selector Bar
    std::array<juce::TextButton, 11> engineBtns;

    // Live Visualizer + Oscilloscope
    irq_ui::IrqVisualizer visualizer;

    // Engine Control Deck
    juce::Label engineTitleLabel;
    juce::Label engineDescLabel;
    std::array<juce::TextButton, 4> modeBtns;
    std::array<juce::TextButton, 3> presetBtns;
    juce::TextButton mutateBtn{ "Mutate" };
    juce::TextButton resetBtn{ "Reset" };
    juce::TextButton loadRomBtn{ "Load ROM..." };

    struct KnobCell {
        juce::Slider slider;
        juce::Label nameLabel;
        juce::Label valueLabel;
        juce::Label ccBadge;
    };
    std::array<KnobCell, 6> knobs;

    // Bottom Tuning / VI49 / Keyboard Dock
    juce::TextButton scaleBtn{ "Scale: OFF" };
    juce::ComboBox scaleBox;
    juce::ComboBox rootBox;
    juce::TextButton importSclBtn{ "Import .scl..." };
    juce::TextButton vi49Btn{ "VI49: ON" };
    juce::ComboBox vi49PadBox;
    juce::TextButton octDownBtn{ "Oct -" };
    juce::Label octLabel;
    juce::TextButton octUpBtn{ "Oct +" };
    juce::TextButton panicBtn{ "Notes Off" };
    juce::Label midiMonitorLabel;
    irq_ui::IrqKeyboard keyboard;

    // APVTS Attachments
    using BtnAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using SldAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CmbAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    std::unique_ptr<BtnAtt> playAtt, hostSyncAtt, dacAtt, gateAtt, scaleAtt, vi49Att;
    std::unique_ptr<BtnAtt> slotAEnAtt, slotBEnAtt;
    std::unique_ptr<SldAtt> bpmAtt, masterVolAtt, crossDepthAtt;
    std::unique_ptr<SldAtt> slotALvlAtt, slotAPanAtt, slotBLvlAtt, slotBPanAtt;
    std::unique_ptr<CmbAtt> crossModeAtt, slotAClkAtt, slotBClkAtt, rootAtt, vi49PadAtt;

    // Dynamic slot-bound knob attachments (rebound when switching IRQ A <-> IRQ B)
    int boundSlotIdx = -1;
    irq::EngineId lastDisplayedEngine = irq::EngineId::Count;
    std::array<std::unique_ptr<SldAtt>, 6> knobAtts;

    // Async FileChooser (must stay alive while open)
    std::unique_ptr<juce::FileChooser> activeFileChooser;

    // Tap tempo timestamps
    std::vector<double> tapTimesMs;

    // Cached rects for custom panel borders & meters
    juce::Rectangle<int> headerRect, mixerRect, slotARect, crossRect, slotBRect, engineBarRect, deckRect, bottomRect;
    juce::Rectangle<int> meterARect, meterBRect;

    // QWERTY active key tracking
    int activeQwertyKey = -1;

    void timerCallback() override;
    void rebindActiveSlotKnobs(int slotIdx);
    void syncEngineDeckLabels(int slotIdx, irq::EngineId engId, int modeIdx);
    void refreshScaleDropdown();
    void refreshKeyboardConfig();
    void handleTapTempo();
    void launchScalaImport();
    void launchRomImport();
    void launchWavExport();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(IrqAudioProcessorEditor)
};
