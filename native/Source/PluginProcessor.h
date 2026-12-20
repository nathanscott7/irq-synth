#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include "dsp/IrqSynthCore.h"

#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <vector>

class IrqAudioProcessor : public juce::AudioProcessor {
public:
    IrqAudioProcessor();
    ~IrqAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "IRQ Synth"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.15; }

    int getNumPrograms() override { return 33; }
    int getCurrentProgram() override { return currentProgramIdx; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // -------------------------------------------------------------------------
    // Public Helpers for Editor & Hardware Control
    // -------------------------------------------------------------------------
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;

    void selectEngineForSlot(int slotIdx, irq::EngineId engineId, bool loadDefaultPreset = true);
    void applyPresetToSlot(int slotIdx, irq::EngineId engineId, int presetIdx);
    void mutateActiveSlot();
    void resetActiveSlot();
    void resetBeat();

    // Virtual / UI keyboard note injection (thread-safe via lock-free FIFO / SpinLock)
    void triggerUiNoteOn(int midiNote, float velocity, double customHz = 0.0);
    void triggerUiNoteOff(int midiNote);
    void releaseAllNotes();

    // Scala (.scl) & Custom ROM file loaders
    bool loadScalaFile(const juce::File& file, juce::String& outMessage);
    bool loadCustomRomFile(const juce::File& file, juce::String& outMessage);
    bool exportStereoWav(const juce::File& destFile, double durationSec = 8.0);

    // Thread-safe snapshots for UI
    void getVisualState(irq::EngineVisSnapshot& outSnap,
                        std::array<float, irq::IrqSynthCore::kScopeN>& outScopeL,
                        std::array<float, irq::IrqSynthCore::kScopeN>& outScopeR,
                        int& outScopeIdx,
                        float& outMeterA,
                        float& outMeterB,
                        double& outLiveHz,
                        double& outBeat) const;

    juce::String getLastMidiStatus() const;
    bool isCustomScalaLoaded() const;
    juce::String getCustomScalaName() const;
    juce::String getCustomRomName() const;
    size_t getCustomRomSize() const;
    int getActiveUiOctave() const { return uiOctave.load(); }
    void setActiveUiOctave(int oct) { uiOctave.store(std::clamp(oct, 1, 5)); }
    irq::ScaleDef getCurrentScaleCopy() const;

    static const char* slotPrefix(int slotIdx) { return slotIdx == 0 ? "slotA_" : "slotB_"; }
    static float clockMultFromIndex(int idx);

private:
    struct ActiveNote {
        int note = -1;
        double hz = 0.0;
        float vel = 0.9f;
        bool sustained = false;
    };

    struct UiMidiEvent {
        bool isNoteOn = false;
        int midiNote = 60;
        float velocity = 0.9f;
        double customHz = 0.0;
    };

    irq::IrqSynthCore core;
    std::vector<irq::ScaleDef> builtinScales;

    // Shared mutable state guarded by SpinLock (try-locked on audio thread)
    mutable juce::SpinLock dataLock;
    irq::ScaleDef customScale;
    bool hasCustomScale = false;
    juce::String customScaleRawText;
    std::vector<uint8_t> customRomBytes;
    juce::String customRomName;

    // Thread-safe UI snapshot
    mutable juce::SpinLock visLock;
    irq::EngineVisSnapshot latestVisSnap;
    std::array<float, irq::IrqSynthCore::kScopeN> latestScopeL{};
    std::array<float, irq::IrqSynthCore::kScopeN> latestScopeR{};
    int latestScopeIdx = 0;

    // UI -> Audio note queue
    juce::SpinLock uiNoteLock;
    std::vector<UiMidiEvent> pendingUiNotes;

    // Audio-thread MIDI & Note state (fixed size, zero allocation)
    std::array<ActiveNote, 16> activeNotes{};
    int activeNoteCount = 0;
    bool sustainDown = false;
    double liveHz = 0.0;
    double pitchBendSemitones = 0.0;
    bool gateOpen = false;
    float gateVel = 0.9f;

    // MIDI Clock estimation
    double lastMidiClkTimeMs = 0.0;
    std::array<double, 24> midiClkDts{};
    int midiClkCount = 0;
    int midiClkHead = 0;

    // Atomic flags & meters
    std::atomic<float> atomicMeterA{ 0.0f };
    std::atomic<float> atomicMeterB{ 0.0f };
    std::atomic<double> atomicLiveHz{ 0.0 };
    std::atomic<double> atomicBeat{ 0.0 };
    std::atomic<int> uiOctave{ 3 };
    std::atomic<bool> pendingResetSlotA{ false };
    std::atomic<bool> pendingResetSlotB{ false };
    std::atomic<bool> pendingResetBeat{ false };
    std::atomic<bool> pendingMutate{ false };
    int currentProgramIdx = 0;

    mutable juce::SpinLock midiTextLock;
    juce::String lastMidiStatus{ "Ready · CoreMIDI & Alesis VI49 auto-mapped" };

    void setLastMidiStatus(const juce::String& s);
    void setParamNorm(const juce::String& paramId, float norm01);
    void handleMidiMessage(const juce::MidiMessage& msg, int activeSlotIdx, bool vi49On, int vi49PadMode, bool scaleOn, int rootMidi, const irq::ScaleDef& activeScale);
    void pushActiveNote(int note, double hz, float vel);
    void releaseActiveNote(int note);
    void refreshTopNote();
    irq::SynthRenderParams buildRenderParams(const irq::ScaleDef* scalePtr, const uint8_t* romPtr, size_t romLen) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(IrqAudioProcessor)
};
