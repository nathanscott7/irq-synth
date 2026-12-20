#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>
#include <random>

namespace {
constexpr const char* kClockMultLabels[] = { "0.25x", "0.5x", "1x", "2x", "4x" };
constexpr float kClockMultValues[] = { 0.25f, 0.5f, 1.0f, 2.0f, 4.0f };
constexpr const char* kKeyRootNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
} // namespace

float IrqAudioProcessor::clockMultFromIndex(int idx) {
    return kClockMultValues[std::clamp(idx, 0, 4)];
}

juce::AudioProcessorValueTreeState::ParameterLayout IrqAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    juce::StringArray engineNames;
    for (const auto& e : irq::getAllEngineMeta())
        engineNames.add(e.name);

    juce::StringArray modeNames{ "Mode 1", "Mode 2", "Mode 3", "Mode 4" };
    juce::StringArray clockNames;
    for (const auto* lbl : kClockMultLabels) clockNames.add(lbl);
    juce::StringArray rootNames;
    for (const auto* r : kKeyRootNames) rootNames.add(r);

    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ "play", 1 }, "Play", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ "hostSync", 1 }, "Host Sync", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ "bpm", 1 }, "BPM", juce::NormalisableRange<float>(40.0f, 240.0f, 0.5f), 120.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ "masterVol", 1 }, "Master Volume", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.55f));
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ "warmDac", 1 }, "DAC Warm", true));
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ "gateMode", 1 }, "Keyboard Gate", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ "selectedSlot", 1 }, "Selected Slot", juce::StringArray{ "IRQ A", "IRQ B" }, 0));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ "crossDepth", 1 }, "Cross-IRQ Depth", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ "crossMode", 1 }, "Cross-IRQ Mode", juce::StringArray{ "MOD", "RING", "XOR" }, 0));

    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ "scaleEnabled", 1 }, "Scale Quantize", false));
    params.push_back(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{ "scaleIndex", 1 }, "Scale Index", 0, 11, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ "keyRoot", 1 }, "Key Root", rootNames, 9));

    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ "vi49Enabled", 1 }, "Alesis VI49 Map", true));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ "vi49PadMode", 1 }, "VI49 Pad Channel", juce::StringArray{ "Ch 10/2 (Auto)", "Ch 1 (All)", "Off" }, 0));

    auto addSlotParams = [&](int slotIdx, irq::EngineId defEngine, bool defEnabled, float defLevel, float defPan) {
        const juce::String pfx = slotPrefix(slotIdx);
        const juce::String namePfx = (slotIdx == 0 ? "IRQ A " : "IRQ B ");
        const auto& meta = irq::getEngineMeta(defEngine);
        const auto& pre0 = meta.presets[0];

        params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ pfx + "engine", 1 }, namePfx + "Engine", engineNames, static_cast<int>(defEngine)));
        params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ pfx + "enabled", 1 }, namePfx + "Enabled", defEnabled));
        params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ pfx + "mode", 1 }, namePfx + "Mode", modeNames, pre0.modeIdx));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ pfx + "level", 1 }, namePfx + "Level", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), defLevel));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ pfx + "pan", 1 }, namePfx + "Pan", juce::NormalisableRange<float>(-1.0f, 1.0f, 0.005f), defPan));
        params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ pfx + "clockMult", 1 }, namePfx + "Clock Mult", clockNames, 2));

        for (int k = 0; k < 6; ++k) {
            const float defNorm = meta.normalize(k, pre0.params[static_cast<size_t>(k)]);
            params.push_back(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{ pfx + "p" + juce::String(k + 1), 1 },
                namePfx + "Param " + juce::String(k + 1),
                juce::NormalisableRange<float>(0.0f, 1.0f, 0.0005f),
                defNorm));
        }
    };

    addSlotParams(0, irq::EngineId::LZ77, true, 0.85f, -0.20f);
    addSlotParams(1, irq::EngineId::Subleq, false, 0.78f, 0.25f);

    return { params.begin(), params.end() };
}

IrqAudioProcessor::IrqAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "IRQ_STATE", createParameterLayout()),
      builtinScales(irq::getBuiltinScales()) {
    // In a DAW plugin (AU/VST3/AUv3), default to MIDI Gate mode so pressing a key plays immediately;
    // in Standalone, default to Free mode so Play runs continuously like a desktop groovebox.
    if (wrapperType != wrapperType_Standalone) {
        if (auto* p = apvts.getParameter("gateMode"))
            p->setValueNotifyingHost(1.0f);
    }
}

void IrqAudioProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/) {
    core.prepare(sampleRate);
}

void IrqAudioProcessor::releaseResources() {}

bool IrqAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void IrqAudioProcessor::setLastMidiStatus(const juce::String& s) {
    const juce::SpinLock::ScopedTryLockType lock(midiTextLock);
    if (lock.isLocked())
        lastMidiStatus = s;
}

juce::String IrqAudioProcessor::getLastMidiStatus() const {
    const juce::SpinLock::ScopedLockType lock(midiTextLock);
    return lastMidiStatus;
}

void IrqAudioProcessor::setParamNorm(const juce::String& paramId, float norm01) {
    if (auto* p = apvts.getParameter(paramId))
        p->setValueNotifyingHost(std::clamp(norm01, 0.0f, 1.0f));
}

void IrqAudioProcessor::selectEngineForSlot(int slotIdx, irq::EngineId engineId, bool loadDefaultPreset) {
    const juce::String pfx = slotPrefix(slotIdx);
    if (auto* ep = apvts.getParameter(pfx + "engine"))
        ep->setValueNotifyingHost(ep->convertTo0to1(static_cast<float>(static_cast<int>(engineId))));
    if (loadDefaultPreset)
        applyPresetToSlot(slotIdx, engineId, 0);
}

void IrqAudioProcessor::applyPresetToSlot(int slotIdx, irq::EngineId engineId, int presetIdx) {
    const auto& meta = irq::getEngineMeta(engineId);
    const auto& pre = meta.presets[static_cast<size_t>(std::clamp(presetIdx, 0, 2))];
    const juce::String pfx = slotPrefix(slotIdx);

    if (auto* ep = apvts.getParameter(pfx + "engine"))
        ep->setValueNotifyingHost(ep->convertTo0to1(static_cast<float>(static_cast<int>(engineId))));
    if (auto* mp = apvts.getParameter(pfx + "mode"))
        mp->setValueNotifyingHost(mp->convertTo0to1(static_cast<float>(pre.modeIdx)));

    for (int k = 0; k < 6; ++k) {
        const float norm = meta.normalize(k, pre.params[static_cast<size_t>(k)]);
        setParamNorm(pfx + "p" + juce::String(k + 1), norm);
    }

    if (slotIdx == 0) pendingResetSlotA.store(true);
    else pendingResetSlotB.store(true);
}

void IrqAudioProcessor::mutateActiveSlot() {
    const int slotIdx = static_cast<int>(*apvts.getRawParameterValue("selectedSlot"));
    const juce::String pfx = slotPrefix(slotIdx);
    auto& rng = juce::Random::getSystemRandom();

    if (auto* mp = apvts.getParameter(pfx + "mode"))
        mp->setValueNotifyingHost(mp->convertTo0to1(static_cast<float>(rng.nextInt(4))));

    for (int k = 0; k < 6; ++k) {
        const float cur = apvts.getRawParameterValue(pfx + "p" + juce::String(k + 1))->load();
        const float delta = (rng.nextFloat() - 0.5f) * 0.42f;
        setParamNorm(pfx + "p" + juce::String(k + 1), std::clamp(cur + delta, 0.0f, 1.0f));
    }
}

void IrqAudioProcessor::resetActiveSlot() {
    const int slotIdx = static_cast<int>(*apvts.getRawParameterValue("selectedSlot"));
    if (slotIdx == 0) pendingResetSlotA.store(true);
    else pendingResetSlotB.store(true);
}

void IrqAudioProcessor::resetBeat() {
    pendingResetBeat.store(true);
}

void IrqAudioProcessor::triggerUiNoteOn(int midiNote, float velocity, double customHz) {
    const juce::SpinLock::ScopedLockType lock(uiNoteLock);
    pendingUiNotes.push_back({ true, midiNote, velocity, customHz });
}

void IrqAudioProcessor::triggerUiNoteOff(int midiNote) {
    const juce::SpinLock::ScopedLockType lock(uiNoteLock);
    pendingUiNotes.push_back({ false, midiNote, 0.0f, 0.0 });
}

void IrqAudioProcessor::releaseAllNotes() {
    const juce::SpinLock::ScopedLockType lock(uiNoteLock);
    pendingUiNotes.push_back({ false, -1, 0.0f, 0.0 });
}

void IrqAudioProcessor::pushActiveNote(int note, double hz, float vel) {
    for (int i = 0; i < activeNoteCount; ++i) {
        if (activeNotes[static_cast<size_t>(i)].note == note) {
            for (int j = i; j < activeNoteCount - 1; ++j)
                activeNotes[static_cast<size_t>(j)] = activeNotes[static_cast<size_t>(j + 1)];
            activeNoteCount--;
            break;
        }
    }
    if (activeNoteCount >= static_cast<int>(activeNotes.size())) {
        for (int j = 0; j < activeNoteCount - 1; ++j)
            activeNotes[static_cast<size_t>(j)] = activeNotes[static_cast<size_t>(j + 1)];
        activeNoteCount--;
    }
    activeNotes[static_cast<size_t>(activeNoteCount++)] = { note, hz, vel, false };
    refreshTopNote();
}

void IrqAudioProcessor::releaseActiveNote(int note) {
    if (note < 0) {
        activeNoteCount = 0;
        refreshTopNote();
        return;
    }
    for (int i = 0; i < activeNoteCount; ++i) {
        if (activeNotes[static_cast<size_t>(i)].note == note) {
            if (sustainDown) {
                activeNotes[static_cast<size_t>(i)].sustained = true;
            } else {
                for (int j = i; j < activeNoteCount - 1; ++j)
                    activeNotes[static_cast<size_t>(j)] = activeNotes[static_cast<size_t>(j + 1)];
                activeNoteCount--;
            }
            break;
        }
    }
    refreshTopNote();
}

void IrqAudioProcessor::refreshTopNote() {
    if (activeNoteCount > 0) {
        const auto& top = activeNotes[static_cast<size_t>(activeNoteCount - 1)];
        liveHz = top.hz;
        gateVel = top.vel;
        gateOpen = true;
    } else {
        liveHz = 0.0;
        gateOpen = false;
    }
    atomicLiveHz.store(liveHz);
}

void IrqAudioProcessor::handleMidiMessage(
    const juce::MidiMessage& msg,
    int activeSlotIdx,
    bool vi49On,
    int vi49PadMode,
    bool scaleOn,
    int rootMidi,
    const irq::ScaleDef& activeScale
) {
    // MIDI Clock 0xF8 / Start 0xFA / Stop 0xFC
    if (msg.isMidiClock()) {
        const double nowMs = juce::Time::getMillisecondCounterHiRes();
        if (lastMidiClkTimeMs > 0.0) {
            const double dt = nowMs - lastMidiClkTimeMs;
            if (dt > 5.0 && dt < 120.0) {
                midiClkDts[static_cast<size_t>(midiClkHead)] = dt;
                midiClkHead = (midiClkHead + 1) % 24;
                if (midiClkCount < 24) midiClkCount++;
                if (midiClkCount >= 12) {
                    double sum = 0.0;
                    for (int i = 0; i < midiClkCount; ++i) sum += midiClkDts[static_cast<size_t>(i)];
                    const double estBpm = std::clamp(60000.0 / ((sum / midiClkCount) * 24.0), 40.0, 240.0);
                    if (auto* bp = apvts.getParameter("bpm")) {
                        const float curBpm = apvts.getRawParameterValue("bpm")->load();
                        if (std::abs(estBpm - static_cast<double>(curBpm)) > 0.6)
                            bp->setValueNotifyingHost(bp->convertTo0to1(static_cast<float>(estBpm)));
                    }
                }
            }
        }
        lastMidiClkTimeMs = nowMs;
        return;
    }
    if (msg.isMidiStart()) {
        core.resetBeat();
        setParamNorm("play", 1.0f);
        setLastMidiStatus("MIDI Clock START");
        return;
    }
    if (msg.isMidiStop()) {
        setParamNorm("play", 0.0f);
        setLastMidiStatus("MIDI Clock STOP");
        return;
    }
    if (msg.isMidiMachineControlMessage()) {
        const auto cmd = msg.getMidiMachineControlCommand();
        if (cmd == juce::MidiMessage::mmc_play || cmd == juce::MidiMessage::mmc_deferredplay)
            setParamNorm("play", 1.0f);
        else if (cmd == juce::MidiMessage::mmc_stop)
            setParamNorm("play", 0.0f);
        return;
    }

    const int ch1 = msg.getChannel(); // 1..16
    auto isVi49Pad = [&](int note) -> bool {
        if (!vi49On || vi49PadMode == 2 || note < 36 || note > 51) return false;
        if (vi49PadMode == 0) return (ch1 == 10 || ch1 == 2); // Auto Ch 10/2
        return ch1 == 1;
    };

    if (msg.isNoteOn()) {
        const int note = msg.getNoteNumber();
        const float vel = msg.getFloatVelocity();
        if (isVi49Pad(note)) {
            const int pIdx = note - 36;
            if (pIdx < static_cast<int>(irq::EngineId::Count)) {
                const auto engId = static_cast<irq::EngineId>(pIdx);
                selectEngineForSlot(activeSlotIdx, engId, true);
                setLastMidiStatus("VI49 Pad " + juce::String(pIdx + 1) + " -> " + irq::getEngineMeta(engId).shortName);
            } else if (pIdx == 11) {
                const bool en = apvts.getRawParameterValue("slotA_enabled")->load() > 0.5f;
                setParamNorm("slotA_enabled", en ? 0.0f : 1.0f);
                setLastMidiStatus(en ? "VI49 Pad 12 -> IRQ A MUTE" : "VI49 Pad 12 -> IRQ A ON");
            } else if (pIdx == 12) {
                const bool en = apvts.getRawParameterValue("slotB_enabled")->load() > 0.5f;
                setParamNorm("slotB_enabled", en ? 0.0f : 1.0f);
                setLastMidiStatus(en ? "VI49 Pad 13 -> IRQ B MUTE" : "VI49 Pad 13 -> IRQ B ON");
            } else if (pIdx == 13) {
                setParamNorm("selectedSlot", activeSlotIdx == 0 ? 1.0f : 0.0f);
                setLastMidiStatus(activeSlotIdx == 0 ? "VI49 Pad 14 -> Select IRQ B" : "VI49 Pad 14 -> Select IRQ A");
            } else if (pIdx == 14) {
                const float cur = apvts.getRawParameterValue("crossDepth")->load();
                setParamNorm("crossDepth", cur > 0.05f ? 0.0f : 0.65f);
                setLastMidiStatus("VI49 Pad 15 -> Toggle Cross-IRQ");
            } else if (pIdx == 15) {
                pendingMutate.store(true);
                setLastMidiStatus("VI49 Pad 16 -> Mutate Engine");
            }
        } else {
            const double hz = scaleOn ? irq::degreeToHz(note - rootMidi, activeScale, rootMidi) : irq::midiToHz(note);
            pushActiveNote(note, hz, vel);
            setLastMidiStatus("Key " + juce::MidiMessage::getMidiNoteName(note, true, true, 3) + " v" + juce::String(msg.getVelocity()));
        }
        return;
    }

    if (msg.isNoteOff()) {
        const int note = msg.getNoteNumber();
        if (!isVi49Pad(note))
            releaseActiveNote(note);
        return;
    }

    if (msg.isPitchWheel()) {
        pitchBendSemitones = (static_cast<double>(msg.getPitchWheelValue() - 8192) / 8192.0) * 2.0;
        return;
    }

    if (msg.isChannelPressure() && vi49On) {
        const float norm = static_cast<float>(msg.getChannelPressureValue()) / 127.0f;
        setParamNorm(juce::String(slotPrefix(activeSlotIdx)) + "p4", norm);
        return;
    }

    if (msg.isController()) {
        const int cc = msg.getControllerNumber();
        const int val = msg.getControllerValue();
        const float norm = static_cast<float>(val) / 127.0f;

        if (cc == 64) { // Sustain Pedal
            const bool down = val >= 64;
            if (sustainDown && !down) {
                sustainDown = false;
                int w = 0;
                for (int i = 0; i < activeNoteCount; ++i) {
                    if (!activeNotes[static_cast<size_t>(i)].sustained)
                        activeNotes[static_cast<size_t>(w++)] = activeNotes[static_cast<size_t>(i)];
                }
                activeNoteCount = w;
                refreshTopNote();
            } else {
                sustainDown = down;
            }
            return;
        }

        if (cc == 119 && val >= 64) { setParamNorm("play", 1.0f); setLastMidiStatus("VI49 Transport PLAY"); return; }
        if (cc == 118 && val >= 64) { setParamNorm("play", 0.0f); setLastMidiStatus("VI49 Transport STOP"); return; }

        if (cc == 1) { // Mod wheel -> Active Slot Knob 4
            setParamNorm(juce::String(slotPrefix(activeSlotIdx)) + "p4", norm);
            setLastMidiStatus("Mod CC1 -> Knob 4 (" + juce::String(val) + ")");
            return;
        }

        if (vi49On && cc >= 20 && cc <= 25) {
            const int k = cc - 20;
            setParamNorm(juce::String(slotPrefix(activeSlotIdx)) + "p" + juce::String(k + 1), norm);
            setLastMidiStatus("VI49 K" + juce::String(k + 1) + " (CC" + juce::String(cc) + ") = " + juce::String(val));
            return;
        }

        if (vi49On && cc >= 26 && cc <= 31) {
            if (cc == 26)      setParamNorm("slotA_level", norm);
            else if (cc == 27) setParamNorm("slotB_level", norm);
            else if (cc == 28) setParamNorm("slotA_pan", norm);
            else if (cc == 29) setParamNorm("slotB_pan", norm);
            else if (cc == 30) setParamNorm("crossDepth", norm);
            else if (cc == 31) setParamNorm("masterVol", norm);
            setLastMidiStatus("VI49 K" + juce::String(cc - 19) + " (CC" + juce::String(cc) + ") = " + juce::String(val));
            return;
        }
    }
}

irq::SynthRenderParams IrqAudioProcessor::buildRenderParams(
    const irq::ScaleDef* scalePtr,
    const uint8_t* romPtr,
    size_t romLen
) const {
    irq::SynthRenderParams rp;

    auto fillSlot = [&](int slotIdx, irq::SlotConfig& cfg) {
        const juce::String pfx = slotPrefix(slotIdx);
        cfg.engineId = static_cast<irq::EngineId>(std::clamp(static_cast<int>(apvts.getRawParameterValue(pfx + "engine")->load()), 0, 10));
        cfg.enabled = apvts.getRawParameterValue(pfx + "enabled")->load() > 0.5f;
        cfg.modeIdx = std::clamp(static_cast<int>(apvts.getRawParameterValue(pfx + "mode")->load()), 0, 3);
        cfg.level = apvts.getRawParameterValue(pfx + "level")->load();
        cfg.pan = apvts.getRawParameterValue(pfx + "pan")->load();
        cfg.clockMult = clockMultFromIndex(static_cast<int>(apvts.getRawParameterValue(pfx + "clockMult")->load()));
        const auto& meta = irq::getEngineMeta(cfg.engineId);
        for (int k = 0; k < 6; ++k) {
            const float n = apvts.getRawParameterValue(pfx + "p" + juce::String(k + 1))->load();
            cfg.nativeParams[static_cast<size_t>(k)] = meta.denormalize(k, n);
        }
    };

    fillSlot(0, rp.slotA);
    fillSlot(1, rp.slotB);

    rp.selectedSlot = static_cast<int>(apvts.getRawParameterValue("selectedSlot")->load());
    rp.isPlaying = apvts.getRawParameterValue("play")->load() > 0.5f;
    rp.gateMode = apvts.getRawParameterValue("gateMode")->load() > 0.5f;
    rp.gateOpen = gateOpen;
    rp.gateVelocity = gateVel;
    rp.liveHz = liveHz;
    rp.pitchBendSemitones = pitchBendSemitones;
    rp.bpm = static_cast<double>(apvts.getRawParameterValue("bpm")->load());
    rp.crossDepth = apvts.getRawParameterValue("crossDepth")->load();
    rp.crossMode = static_cast<irq::CrossMode>(std::clamp(static_cast<int>(apvts.getRawParameterValue("crossMode")->load()), 0, 2));
    rp.warmDac = apvts.getRawParameterValue("warmDac")->load() > 0.5f;
    rp.masterVolume = apvts.getRawParameterValue("masterVol")->load();

    rp.scaleEnabled = apvts.getRawParameterValue("scaleEnabled")->load() > 0.5f;
    const int keyRoot = std::clamp(static_cast<int>(apvts.getRawParameterValue("keyRoot")->load()), 0, 11);
    rp.rootMidi = (uiOctave.load() + 1) * 12 + keyRoot;
    rp.activeScale = scalePtr;

    rp.customRomPtr = romPtr;
    rp.customRomLen = romLen;
    return rp;
}

void IrqAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    if (pendingResetBeat.exchange(false))
        core.resetBeat();
    if (pendingMutate.exchange(false))
        mutateActiveSlot();

    const int activeSlotIdx = static_cast<int>(apvts.getRawParameterValue("selectedSlot")->load());
    const bool vi49On = apvts.getRawParameterValue("vi49Enabled")->load() > 0.5f;
    const int vi49PadMode = static_cast<int>(apvts.getRawParameterValue("vi49PadMode")->load());
    const bool scaleOn = apvts.getRawParameterValue("scaleEnabled")->load() > 0.5f;
    const int scaleIdx = static_cast<int>(apvts.getRawParameterValue("scaleIndex")->load());
    const int keyRoot = std::clamp(static_cast<int>(apvts.getRawParameterValue("keyRoot")->load()), 0, 11);
    const int rootMidi = (uiOctave.load() + 1) * 12 + keyRoot;

    // Safely grab optional custom scale & custom ROM pointers via try-lock
    const irq::ScaleDef* scalePtr = &builtinScales[static_cast<size_t>(std::clamp(scaleIdx, 0, static_cast<int>(builtinScales.size()) - 1))];
    const uint8_t* romPtr = nullptr;
    size_t romLen = 0;

    const juce::SpinLock::ScopedTryLockType dl(dataLock);
    if (dl.isLocked()) {
        if (scaleIdx == 11 && hasCustomScale)
            scalePtr = &customScale;
        if (!customRomBytes.empty()) {
            romPtr = customRomBytes.data();
            romLen = customRomBytes.size();
        }
    }

    // Drain virtual UI keyboard events
    {
        const juce::SpinLock::ScopedTryLockType nl(uiNoteLock);
        if (nl.isLocked() && !pendingUiNotes.empty()) {
            for (const auto& ev : pendingUiNotes) {
                if (ev.isNoteOn) {
                    const double hz = (ev.customHz > 0.0)
                        ? ev.customHz
                        : (scaleOn ? irq::degreeToHz(ev.midiNote - rootMidi, *scalePtr, rootMidi) : irq::midiToHz(ev.midiNote));
                    pushActiveNote(ev.midiNote, hz, ev.velocity);
                } else {
                    releaseActiveNote(ev.midiNote);
                }
            }
            pendingUiNotes.clear();
        }
    }

    // Process incoming MIDI / CoreMIDI / DAW track MIDI
    for (const auto metadata : midiMessages) {
        handleMidiMessage(metadata.getMessage(), activeSlotIdx, vi49On, vi49PadMode, scaleOn, rootMidi, *scalePtr);
    }

    auto rp = buildRenderParams(scalePtr, romPtr, romLen);

    if (pendingResetSlotA.exchange(false))
        core.resetSlot(0, rp.slotA.engineId);
    if (pendingResetSlotB.exchange(false))
        core.resetSlot(1, rp.slotB.engineId);

    // Optional DAW Host Tempo & Transport Sync (AU / VST3 / AUv3)
    const bool hostSync = apvts.getRawParameterValue("hostSync")->load() > 0.5f;
    if (hostSync) {
        if (auto* ph = getPlayHead()) {
            if (auto pos = ph->getPosition()) {
                if (auto bpmOpt = pos->getBpm())
                    rp.bpm = std::clamp(*bpmOpt, 40.0, 240.0);
                if (auto ppqOpt = pos->getPpqPosition())
                    rp.hostBeat = std::max(0.0, *ppqOpt);
                if (pos->getIsPlaying() && !rp.gateMode)
                    rp.isPlaying = true;
            }
        }
    }

    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    if (numCh >= 2) {
        core.renderBlock(buffer.getWritePointer(0), buffer.getWritePointer(1), numSamples, rp);
        for (int ch = 2; ch < numCh; ++ch)
            buffer.clear(ch, 0, numSamples);
    } else if (numCh == 1) {
        // Mono host fallback: downmix L+R
        std::array<float, 2048> tmpL{}, tmpR{};
        float* dst = buffer.getWritePointer(0);
        int offset = 0;
        while (offset < numSamples) {
            const int chunk = std::min<int>(numSamples - offset, 2048);
            core.renderBlock(tmpL.data(), tmpR.data(), chunk, rp);
            for (int i = 0; i < chunk; ++i)
                dst[offset + i] = 0.5f * (tmpL[static_cast<size_t>(i)] + tmpR[static_cast<size_t>(i)]);
            offset += chunk;
        }
    }

    atomicMeterA.store(core.meterA);
    atomicMeterB.store(core.meterB);
    atomicBeat.store(core.globalBeat);

    // Copy snapshot for live visualizer without blocking audio thread
    const juce::SpinLock::ScopedTryLockType vl(visLock);
    if (vl.isLocked()) {
        core.captureActiveSnapshot(latestVisSnap, rp);
        latestScopeL = core.scopeL;
        latestScopeR = core.scopeR;
        latestScopeIdx = core.scopeIdx;
    }
}

void IrqAudioProcessor::getVisualState(
    irq::EngineVisSnapshot& outSnap,
    std::array<float, irq::IrqSynthCore::kScopeN>& outScopeL,
    std::array<float, irq::IrqSynthCore::kScopeN>& outScopeR,
    int& outScopeIdx,
    float& outMeterA,
    float& outMeterB,
    double& outLiveHz,
    double& outBeat
) const {
    const juce::SpinLock::ScopedLockType vl(visLock);
    outSnap = latestVisSnap;
    outScopeL = latestScopeL;
    outScopeR = latestScopeR;
    outScopeIdx = latestScopeIdx;
    outMeterA = atomicMeterA.load();
    outMeterB = atomicMeterB.load();
    outLiveHz = atomicLiveHz.load();
    outBeat = atomicBeat.load();
}

bool IrqAudioProcessor::loadScalaFile(const juce::File& file, juce::String& outMessage) {
    if (!file.existsAsFile()) {
        outMessage = "File not found";
        return false;
    }
    const juce::String content = file.loadFileAsString();
    irq::ScaleDef parsed;
    std::string err;
    if (!irq::parseScalaFile(content.toStdString(), parsed, err, file.getFileNameWithoutExtension().toStdString())) {
        outMessage = "Scala parse error: " + juce::String(err);
        return false;
    }
    {
        const juce::SpinLock::ScopedLockType lock(dataLock);
        customScale = std::move(parsed);
        hasCustomScale = true;
        customScaleRawText = content;
    }
    if (auto* sp = apvts.getParameter("scaleIndex"))
        sp->setValueNotifyingHost(sp->convertTo0to1(11.0f));
    setParamNorm("scaleEnabled", 1.0f);
    outMessage = "Loaded .scl: " + juce::String(customScale.name) + " (" + juce::String(static_cast<int>(customScale.steps.size())) + " notes)";
    return true;
}

bool IrqAudioProcessor::loadCustomRomFile(const juce::File& file, juce::String& outMessage) {
    if (!file.existsAsFile()) {
        outMessage = "File not found";
        return false;
    }
    juce::MemoryBlock mb;
    if (!file.loadFileAsData(mb) || mb.getSize() < 16) {
        outMessage = "File too small (need >= 16 bytes)";
        return false;
    }
    const size_t maxBytes = std::min<size_t>(mb.getSize(), 4u * 1024u * 1024u);
    std::vector<uint8_t> bytes(maxBytes);
    std::memcpy(bytes.data(), mb.getData(), maxBytes);
    {
        const juce::SpinLock::ScopedLockType lock(dataLock);
        customRomBytes = std::move(bytes);
        customRomName = file.getFileName();
    }
    const int activeSlotIdx = static_cast<int>(apvts.getRawParameterValue("selectedSlot")->load());
    const juce::String pfx = slotPrefix(activeSlotIdx);
    selectEngineForSlot(activeSlotIdx, irq::EngineId::BusSurf, false);
    if (auto* mp = apvts.getParameter(pfx + "mode"))
        mp->setValueNotifyingHost(mp->convertTo0to1(3.0f)); // User File mode
    outMessage = "Loaded ROM: " + file.getFileName() + " (" + juce::String(static_cast<int>(maxBytes)) + " B)";
    return true;
}

bool IrqAudioProcessor::exportStereoWav(const juce::File& destFile, double durationSec) {
    constexpr double sr = 44100.0;
    const int totalSamples = static_cast<int>(sr * std::clamp(durationSec, 1.0, 30.0));

    irq::ScaleDef scaleCopy = getCurrentScaleCopy();
    std::vector<uint8_t> romCopy;
    {
        const juce::SpinLock::ScopedLockType lock(dataLock);
        romCopy = customRomBytes;
    }

    auto rp = buildRenderParams(&scaleCopy, romCopy.empty() ? nullptr : romCopy.data(), romCopy.size());
    rp.isPlaying = true;
    rp.gateMode = false;
    rp.hostBeat = -1.0;

    irq::IrqSynthCore offline;
    offline.prepare(sr);

    juce::AudioBuffer<float> buf(2, totalSamples);
    offline.renderBlock(buf.getWritePointer(0), buf.getWritePointer(1), totalSamples, rp);

    if (destFile.existsAsFile()) destFile.deleteFile();
    std::unique_ptr<juce::OutputStream> stream(destFile.createOutputStream());
    if (!stream) return false;

    juce::WavAudioFormat wav;
    auto writer = wav.createWriterFor(
        stream,
        juce::AudioFormatWriterOptions{}
            .withSampleRate(sr)
            .withNumChannels(2)
            .withBitsPerSample(16));
    if (!writer) return false;
    return writer->writeFromAudioSampleBuffer(buf, 0, totalSamples);
}

bool IrqAudioProcessor::isCustomScalaLoaded() const {
    const juce::SpinLock::ScopedLockType lock(dataLock);
    return hasCustomScale;
}

juce::String IrqAudioProcessor::getCustomScalaName() const {
    const juce::SpinLock::ScopedLockType lock(dataLock);
    return hasCustomScale ? juce::String(customScale.name) : juce::String();
}

juce::String IrqAudioProcessor::getCustomRomName() const {
    const juce::SpinLock::ScopedLockType lock(dataLock);
    return customRomName;
}

size_t IrqAudioProcessor::getCustomRomSize() const {
    const juce::SpinLock::ScopedLockType lock(dataLock);
    return customRomBytes.size();
}

irq::ScaleDef IrqAudioProcessor::getCurrentScaleCopy() const {
    const int idx = static_cast<int>(apvts.getRawParameterValue("scaleIndex")->load());
    const juce::SpinLock::ScopedLockType lock(dataLock);
    if (idx == 11 && hasCustomScale) return customScale;
    return builtinScales[static_cast<size_t>(std::clamp(idx, 0, static_cast<int>(builtinScales.size()) - 1))];
}

void IrqAudioProcessor::setCurrentProgram(int index) {
    currentProgramIdx = std::clamp(index, 0, 32);
    const int engIdx = currentProgramIdx / 3;
    const int preIdx = currentProgramIdx % 3;
    const int slotIdx = static_cast<int>(apvts.getRawParameterValue("selectedSlot")->load());
    applyPresetToSlot(slotIdx, static_cast<irq::EngineId>(engIdx), preIdx);
}

const juce::String IrqAudioProcessor::getProgramName(int index) {
    const int clamped = std::clamp(index, 0, 32);
    const auto& meta = irq::getEngineMeta(static_cast<irq::EngineId>(clamped / 3));
    return juce::String(meta.shortName) + ": " + meta.presets[static_cast<size_t>(clamped % 3)].name;
}

void IrqAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (xml) {
        const juce::SpinLock::ScopedLockType lock(dataLock);
        if (hasCustomScale && customScaleRawText.isNotEmpty()) {
            xml->setAttribute("customScalaText", customScaleRawText);
            xml->setAttribute("customScalaName", juce::String(customScale.name));
        }
        copyXmlToBinary(*xml, destData);
    }
}

void IrqAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml && xml->hasTagName(apvts.state.getType())) {
        const juce::String sclText = xml->getStringAttribute("customScalaText");
        const juce::String sclName = xml->getStringAttribute("customScalaName", "Imported Scala");
        if (sclText.isNotEmpty()) {
            irq::ScaleDef parsed;
            std::string err;
            if (irq::parseScalaFile(sclText.toStdString(), parsed, err, sclName.toStdString())) {
                const juce::SpinLock::ScopedLockType lock(dataLock);
                customScale = std::move(parsed);
                hasCustomScale = true;
                customScaleRawText = sclText;
            }
        }
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
    }
}

juce::AudioProcessorEditor* IrqAudioProcessor::createEditor() {
    return new IrqAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new IrqAudioProcessor();
}
