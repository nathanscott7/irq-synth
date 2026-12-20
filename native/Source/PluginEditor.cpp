#include "PluginEditor.h"

#include <cmath>

namespace {
constexpr const char* kClockLabels[] = { "0.25x", "0.5x", "1x", "2x", "4x" };
constexpr const char* kRootLabels[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
constexpr const char* kQwertyKeys = "awsedftgyhujkolp;";
} // namespace

IrqAudioProcessorEditor::IrqAudioProcessorEditor(IrqAudioProcessor& p)
    : AudioProcessorEditor(&p), proc(p) {
    setLookAndFeel(&lnf);
    setResizable(true, true);
    setResizeLimits(940, 680, 1600, 1100);
    setSize(1140, 780);
    setWantsKeyboardFocus(true);

    auto styleToggle = [](juce::TextButton& b) {
        b.setClickingTogglesState(true);
    };

    // -------------------------------------------------------------------------
    // Top Header
    // -------------------------------------------------------------------------
    titleLabel.setText("IRQ  //  11-Engine Process Synth", juce::dontSendNotification);
    titleLabel.setJustificationType(juce::Justification::centredLeft);
    titleLabel.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
    addAndMakeVisible(titleLabel);

    styleToggle(playBtn);
    addAndMakeVisible(playBtn);
    playAtt = std::make_unique<BtnAtt>(proc.apvts, "play", playBtn);

    bpmSlider.setSliderStyle(juce::Slider::LinearBar);
    bpmSlider.setTextValueSuffix(" BPM");
    bpmSlider.setNumDecimalPlacesToDisplay(1);
    addAndMakeVisible(bpmSlider);
    bpmAtt = std::make_unique<SldAtt>(proc.apvts, "bpm", bpmSlider);

    tapBtn.onClick = [this] { handleTapTempo(); };
    addAndMakeVisible(tapBtn);

    styleToggle(hostSyncBtn);
    addAndMakeVisible(hostSyncBtn);
    hostSyncAtt = std::make_unique<BtnAtt>(proc.apvts, "hostSync", hostSyncBtn);

    styleToggle(dacBtn);
    addAndMakeVisible(dacBtn);
    dacAtt = std::make_unique<BtnAtt>(proc.apvts, "warmDac", dacBtn);

    styleToggle(gateBtn);
    addAndMakeVisible(gateBtn);
    gateAtt = std::make_unique<BtnAtt>(proc.apvts, "gateMode", gateBtn);

    masterVolSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    masterVolSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    masterVolSlider.setTooltip("Master Output Volume (VI49 K12 / CC31)");
    addAndMakeVisible(masterVolSlider);
    masterVolAtt = std::make_unique<SldAtt>(proc.apvts, "masterVol", masterVolSlider);

    wavBtn.onClick = [this] { launchWavExport(); };
    addAndMakeVisible(wavBtn);

    themeBtn.onClick = [this] {
        lnf.applyTheme(!lnf.isLight);
        themeBtn.setButtonText(lnf.isLight ? "Dark" : "Light");
        refreshKeyboardConfig();
        sendLookAndFeelChange();
        repaint();
    };
    addAndMakeVisible(themeBtn);

    // -------------------------------------------------------------------------
    // Dual-Slot A / Cross-IRQ / Slot B Strip
    // -------------------------------------------------------------------------
    auto setupSlot = [&](SlotUi& s, int slotIdx) {
        s.selectBtn.setButtonText(slotIdx == 0 ? "IRQ A" : "IRQ B");
        s.selectBtn.onClick = [this, slotIdx] {
            if (auto* sp = proc.apvts.getParameter("selectedSlot"))
                sp->setValueNotifyingHost(sp->convertTo0to1(static_cast<float>(slotIdx)));
        };
        addAndMakeVisible(s.selectBtn);

        styleToggle(s.enableBtn);
        addAndMakeVisible(s.enableBtn);

        s.engineBadge.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
        s.engineBadge.setJustificationType(juce::Justification::centredLeft);
        addAndMakeVisible(s.engineBadge);

        for (int i = 0; i < 5; ++i) s.clockBox.addItem(kClockLabels[i], i + 1);
        addAndMakeVisible(s.clockBox);

        s.levelSlider.setSliderStyle(juce::Slider::LinearHorizontal);
        s.levelSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        s.levelSlider.setTooltip(slotIdx == 0 ? "IRQ A Level (VI49 K7 / CC26)" : "IRQ B Level (VI49 K8 / CC27)");
        addAndMakeVisible(s.levelSlider);

        s.panSlider.setSliderStyle(juce::Slider::LinearHorizontal);
        s.panSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        s.panSlider.setTooltip(slotIdx == 0 ? "IRQ A Pan (VI49 K9 / CC28)" : "IRQ B Pan (VI49 K10 / CC29)");
        addAndMakeVisible(s.panSlider);
    };

    setupSlot(slotA, 0);
    setupSlot(slotB, 1);

    slotAEnAtt  = std::make_unique<BtnAtt>(proc.apvts, "slotA_enabled", slotA.enableBtn);
    slotALvlAtt = std::make_unique<SldAtt>(proc.apvts, "slotA_level",   slotA.levelSlider);
    slotAPanAtt = std::make_unique<SldAtt>(proc.apvts, "slotA_pan",     slotA.panSlider);
    slotAClkAtt = std::make_unique<CmbAtt>(proc.apvts, "slotA_clockMult", slotA.clockBox);

    slotBEnAtt  = std::make_unique<BtnAtt>(proc.apvts, "slotB_enabled", slotB.enableBtn);
    slotBLvlAtt = std::make_unique<SldAtt>(proc.apvts, "slotB_level",   slotB.levelSlider);
    slotBPanAtt = std::make_unique<SldAtt>(proc.apvts, "slotB_pan",     slotB.panSlider);
    slotBClkAtt = std::make_unique<CmbAtt>(proc.apvts, "slotB_clockMult", slotB.clockBox);

    crossLabel.setText("CROSS A -> B", juce::dontSendNotification);
    crossLabel.setJustificationType(juce::Justification::centred);
    crossLabel.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    addAndMakeVisible(crossLabel);

    crossModeBox.addItem("MOD", 1);
    crossModeBox.addItem("RING", 2);
    crossModeBox.addItem("XOR", 3);
    addAndMakeVisible(crossModeBox);
    crossModeAtt = std::make_unique<CmbAtt>(proc.apvts, "crossMode", crossModeBox);

    crossDepthSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    crossDepthSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    crossDepthSlider.setTooltip("Cross-IRQ Depth A -> B (VI49 K11 / CC30)");
    addAndMakeVisible(crossDepthSlider);
    crossDepthAtt = std::make_unique<SldAtt>(proc.apvts, "crossDepth", crossDepthSlider);

    // -------------------------------------------------------------------------
    // 11-Engine Pill Selector
    // -------------------------------------------------------------------------
    const auto& allMeta = irq::getAllEngineMeta();
    for (int i = 0; i < 11; ++i) {
        auto& btn = engineBtns[static_cast<size_t>(i)];
        btn.setButtonText(allMeta[static_cast<size_t>(i)].shortName);
        btn.onClick = [this, i] {
            const int slotIdx = static_cast<int>(proc.apvts.getRawParameterValue("selectedSlot")->load());
            proc.selectEngineForSlot(slotIdx, static_cast<irq::EngineId>(i), true);
        };
        addAndMakeVisible(btn);
    }

    // -------------------------------------------------------------------------
    // Live Visualizer
    // -------------------------------------------------------------------------
    addAndMakeVisible(visualizer);

    // -------------------------------------------------------------------------
    // Engine Control Deck
    // -------------------------------------------------------------------------
    engineTitleLabel.setFont(juce::Font(juce::FontOptions(14.5f, juce::Font::bold)));
    addAndMakeVisible(engineTitleLabel);

    engineDescLabel.setFont(juce::Font(juce::FontOptions(11.5f)));
    addAndMakeVisible(engineDescLabel);

    for (int m = 0; m < 4; ++m) {
        auto& mb = modeBtns[static_cast<size_t>(m)];
        mb.onClick = [this, m] {
            const int slotIdx = static_cast<int>(proc.apvts.getRawParameterValue("selectedSlot")->load());
            const juce::String pfx = IrqAudioProcessor::slotPrefix(slotIdx);
            if (auto* mp = proc.apvts.getParameter(pfx + "mode"))
                mp->setValueNotifyingHost(mp->convertTo0to1(static_cast<float>(m)));
        };
        addAndMakeVisible(mb);
    }

    for (int pr = 0; pr < 3; ++pr) {
        auto& pb = presetBtns[static_cast<size_t>(pr)];
        pb.onClick = [this, pr] {
            const int slotIdx = static_cast<int>(proc.apvts.getRawParameterValue("selectedSlot")->load());
            const juce::String pfx = IrqAudioProcessor::slotPrefix(slotIdx);
            const auto engId = static_cast<irq::EngineId>(static_cast<int>(proc.apvts.getRawParameterValue(pfx + "engine")->load()));
            proc.applyPresetToSlot(slotIdx, engId, pr);
        };
        addAndMakeVisible(pb);
    }

    mutateBtn.onClick = [this] { proc.mutateActiveSlot(); };
    addAndMakeVisible(mutateBtn);

    resetBtn.onClick = [this] { proc.resetActiveSlot(); };
    addAndMakeVisible(resetBtn);

    loadRomBtn.onClick = [this] { launchRomImport(); };
    addAndMakeVisible(loadRomBtn);

    for (int k = 0; k < 6; ++k) {
        auto& kc = knobs[static_cast<size_t>(k)];
        kc.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        kc.slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible(kc.slider);

        kc.nameLabel.setJustificationType(juce::Justification::centred);
        kc.nameLabel.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
        addAndMakeVisible(kc.nameLabel);

        kc.valueLabel.setJustificationType(juce::Justification::centred);
        kc.valueLabel.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 11.5f, juce::Font::plain)));
        addAndMakeVisible(kc.valueLabel);

        kc.ccBadge.setText("K" + juce::String(k + 1) + " · CC" + juce::String(20 + k), juce::dontSendNotification);
        kc.ccBadge.setJustificationType(juce::Justification::centred);
        kc.ccBadge.setFont(juce::Font(juce::FontOptions(9.5f)));
        addAndMakeVisible(kc.ccBadge);
    }

    // -------------------------------------------------------------------------
    // Bottom Tuning / VI49 / Keyboard Dock
    // -------------------------------------------------------------------------
    styleToggle(scaleBtn);
    addAndMakeVisible(scaleBtn);
    scaleAtt = std::make_unique<BtnAtt>(proc.apvts, "scaleEnabled", scaleBtn);

    refreshScaleDropdown();
    scaleBox.onChange = [this] {
        const int id = scaleBox.getSelectedId();
        if (id >= 1) {
            if (auto* sp = proc.apvts.getParameter("scaleIndex"))
                sp->setValueNotifyingHost(sp->convertTo0to1(static_cast<float>(id - 1)));
            refreshKeyboardConfig();
        }
    };
    addAndMakeVisible(scaleBox);

    for (int r = 0; r < 12; ++r) rootBox.addItem(kRootLabels[r], r + 1);
    addAndMakeVisible(rootBox);
    rootAtt = std::make_unique<CmbAtt>(proc.apvts, "keyRoot", rootBox);

    importSclBtn.onClick = [this] { launchScalaImport(); };
    addAndMakeVisible(importSclBtn);

    styleToggle(vi49Btn);
    addAndMakeVisible(vi49Btn);
    vi49Att = std::make_unique<BtnAtt>(proc.apvts, "vi49Enabled", vi49Btn);

    vi49PadBox.addItem("Pads: Ch 10/2", 1);
    vi49PadBox.addItem("Pads: Ch 1", 2);
    vi49PadBox.addItem("Pads: Off", 3);
    addAndMakeVisible(vi49PadBox);
    vi49PadAtt = std::make_unique<CmbAtt>(proc.apvts, "vi49PadMode", vi49PadBox);

    octDownBtn.onClick = [this] {
        proc.setActiveUiOctave(proc.getActiveUiOctave() - 1);
        octLabel.setText("Oct " + juce::String(proc.getActiveUiOctave()), juce::dontSendNotification);
        refreshKeyboardConfig();
    };
    addAndMakeVisible(octDownBtn);

    octLabel.setText("Oct " + juce::String(proc.getActiveUiOctave()), juce::dontSendNotification);
    octLabel.setJustificationType(juce::Justification::centred);
    octLabel.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    addAndMakeVisible(octLabel);

    octUpBtn.onClick = [this] {
        proc.setActiveUiOctave(proc.getActiveUiOctave() + 1);
        octLabel.setText("Oct " + juce::String(proc.getActiveUiOctave()), juce::dontSendNotification);
        refreshKeyboardConfig();
    };
    addAndMakeVisible(octUpBtn);

    panicBtn.onClick = [this] { proc.releaseAllNotes(); };
    addAndMakeVisible(panicBtn);

    midiMonitorLabel.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::plain)));
    midiMonitorLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(midiMonitorLabel);

    keyboard.onNoteOn = [this](int midiNote, float vel, double customHz) {
        proc.triggerUiNoteOn(midiNote, vel, customHz);
    };
    keyboard.onNoteOff = [this](int midiNote) {
        proc.triggerUiNoteOff(midiNote);
    };
    addAndMakeVisible(keyboard);

    rebindActiveSlotKnobs(0);
    refreshKeyboardConfig();
    startTimerHz(30);
}

IrqAudioProcessorEditor::~IrqAudioProcessorEditor() {
    stopTimer();
    setLookAndFeel(nullptr);
}

void IrqAudioProcessorEditor::rebindActiveSlotKnobs(int slotIdx) {
    if (boundSlotIdx == slotIdx) return;
    boundSlotIdx = slotIdx;
    const juce::String pfx = IrqAudioProcessor::slotPrefix(slotIdx);
    for (int k = 0; k < 6; ++k) {
        knobAtts[static_cast<size_t>(k)].reset();
        knobAtts[static_cast<size_t>(k)] = std::make_unique<SldAtt>(
            proc.apvts, pfx + "p" + juce::String(k + 1), knobs[static_cast<size_t>(k)].slider);
    }
    slotA.selectBtn.setToggleState(slotIdx == 0, juce::dontSendNotification);
    slotB.selectBtn.setToggleState(slotIdx == 1, juce::dontSendNotification);
}

void IrqAudioProcessorEditor::syncEngineDeckLabels(int slotIdx, irq::EngineId engId, int modeIdx) {
    const auto& meta = irq::getEngineMeta(engId);
    const juce::String pfx = IrqAudioProcessor::slotPrefix(slotIdx);

    if (lastDisplayedEngine != engId) {
        lastDisplayedEngine = engId;
        engineTitleLabel.setText(juce::String(slotIdx == 0 ? "[IRQ A] " : "[IRQ B] ") + meta.name, juce::dontSendNotification);
        engineDescLabel.setText(meta.desc, juce::dontSendNotification);
        for (int m = 0; m < 4; ++m)
            modeBtns[static_cast<size_t>(m)].setButtonText(meta.modeLabels[static_cast<size_t>(m)]);
        for (int pr = 0; pr < 3; ++pr)
            presetBtns[static_cast<size_t>(pr)].setButtonText(meta.presets[static_cast<size_t>(pr)].name);
        for (int k = 0; k < 6; ++k)
            knobs[static_cast<size_t>(k)].nameLabel.setText(meta.knobs[static_cast<size_t>(k)].label, juce::dontSendNotification);
        loadRomBtn.setVisible(engId == irq::EngineId::BusSurf);
    }

    for (int i = 0; i < 11; ++i)
        engineBtns[static_cast<size_t>(i)].setToggleState(i == static_cast<int>(engId), juce::dontSendNotification);
    for (int m = 0; m < 4; ++m)
        modeBtns[static_cast<size_t>(m)].setToggleState(m == modeIdx, juce::dontSendNotification);

    for (int k = 0; k < 6; ++k) {
        const float n = proc.apvts.getRawParameterValue(pfx + "p" + juce::String(k + 1))->load();
        const float nativeVal = meta.denormalize(k, n);
        knobs[static_cast<size_t>(k)].valueLabel.setText(meta.formatKnob(k, nativeVal), juce::dontSendNotification);
        knobs[static_cast<size_t>(k)].ccBadge.setColour(juce::Label::textColourId, lnf.theme.muted);
    }
}

void IrqAudioProcessorEditor::refreshScaleDropdown() {
    scaleBox.clear(juce::dontSendNotification);
    const auto scales = irq::getBuiltinScales();
    for (size_t i = 0; i < scales.size(); ++i)
        scaleBox.addItem(scales[i].name, static_cast<int>(i) + 1);
    if (proc.isCustomScalaLoaded())
        scaleBox.addItem("[.scl] " + proc.getCustomScalaName(), 12);
    const int curIdx = static_cast<int>(proc.apvts.getRawParameterValue("scaleIndex")->load());
    scaleBox.setSelectedId(std::clamp(curIdx + 1, 1, scaleBox.getNumItems()), juce::dontSendNotification);
}

void IrqAudioProcessorEditor::refreshKeyboardConfig() {
    const bool scaleOn = proc.apvts.getRawParameterValue("scaleEnabled")->load() > 0.5f;
    const int root = static_cast<int>(proc.apvts.getRawParameterValue("keyRoot")->load());
    const auto sc = proc.getCurrentScaleCopy();
    const bool isMicro = scaleOn && (sc.group != "12-TET");
    keyboard.configure(isMicro, sc, proc.getActiveUiOctave(), root, lnf.theme);
}

void IrqAudioProcessorEditor::handleTapTempo() {
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (!tapTimesMs.empty() && now - tapTimesMs.back() > 2000.0)
        tapTimesMs.clear();
    tapTimesMs.push_back(now);
    if (tapTimesMs.size() > 5) tapTimesMs.erase(tapTimesMs.begin());
    if (tapTimesMs.size() >= 2) {
        double sum = 0.0;
        for (size_t i = 1; i < tapTimesMs.size(); ++i) sum += tapTimesMs[i] - tapTimesMs[i - 1];
        const double bpm = std::clamp(60000.0 / (sum / static_cast<double>(tapTimesMs.size() - 1)), 40.0, 240.0);
        if (auto* bp = proc.apvts.getParameter("bpm"))
            bp->setValueNotifyingHost(bp->convertTo0to1(static_cast<float>(bpm)));
    }
}

void IrqAudioProcessorEditor::launchScalaImport() {
    activeFileChooser = std::make_unique<juce::FileChooser>("Import Microtonal Scala (.scl) File", juce::File{}, "*.scl");
    activeFileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& fc) {
            const auto file = fc.getResult();
            if (file.existsAsFile()) {
                juce::String msg;
                if (proc.loadScalaFile(file, msg)) {
                    refreshScaleDropdown();
                    refreshKeyboardConfig();
                }
                midiMonitorLabel.setText(msg, juce::dontSendNotification);
            }
        });
}

void IrqAudioProcessorEditor::launchRomImport() {
    activeFileChooser = std::make_unique<juce::FileChooser>("Load Any Binary File as Bus-Surf ROM", juce::File{}, "*");
    activeFileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& fc) {
            const auto file = fc.getResult();
            if (file.existsAsFile()) {
                juce::String msg;
                proc.loadCustomRomFile(file, msg);
                midiMonitorLabel.setText(msg, juce::dontSendNotification);
            }
        });
}

void IrqAudioProcessorEditor::launchWavExport() {
    const int bpm = static_cast<int>(std::lround(proc.apvts.getRawParameterValue("bpm")->load()));
    const auto engA = static_cast<irq::EngineId>(static_cast<int>(proc.apvts.getRawParameterValue("slotA_engine")->load()));
    const juce::String defName = "irq-" + juce::String(irq::getEngineMeta(engA).key) + "-" + juce::String(bpm) + "bpm.wav";
    activeFileChooser = std::make_unique<juce::FileChooser>("Export 8-Second Stereo WAV", juce::File::getSpecialLocation(juce::File::userDesktopDirectory).getChildFile(defName), "*.wav");
    activeFileChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
        [this](const juce::FileChooser& fc) {
            const auto file = fc.getResult();
            if (file != juce::File{}) {
                const bool ok = proc.exportStereoWav(file, 8.0);
                midiMonitorLabel.setText(ok ? ("Exported WAV: " + file.getFileName()) : "WAV Export Failed", juce::dontSendNotification);
            }
        });
}

void IrqAudioProcessorEditor::timerCallback() {
    const int selSlot = static_cast<int>(proc.apvts.getRawParameterValue("selectedSlot")->load());
    if (selSlot != boundSlotIdx) {
        lastDisplayedEngine = irq::EngineId::Count;
        rebindActiveSlotKnobs(selSlot);
    }

    const auto engA = static_cast<irq::EngineId>(std::clamp(static_cast<int>(proc.apvts.getRawParameterValue("slotA_engine")->load()), 0, 10));
    const auto engB = static_cast<irq::EngineId>(std::clamp(static_cast<int>(proc.apvts.getRawParameterValue("slotB_engine")->load()), 0, 10));
    slotA.engineBadge.setText(irq::getEngineMeta(engA).shortName, juce::dontSendNotification);
    slotB.engineBadge.setText(irq::getEngineMeta(engB).shortName, juce::dontSendNotification);

    const auto activeEng = (selSlot == 0) ? engA : engB;
    const int activeMode = static_cast<int>(proc.apvts.getRawParameterValue(juce::String(IrqAudioProcessor::slotPrefix(selSlot)) + "mode")->load());
    syncEngineDeckLabels(selSlot, activeEng, activeMode);

    // Update dynamic button labels
    const bool playing = proc.apvts.getRawParameterValue("play")->load() > 0.5f;
    playBtn.setButtonText(playing ? "Stop" : "Play");
    const bool warm = proc.apvts.getRawParameterValue("warmDac")->load() > 0.5f;
    dacBtn.setButtonText(warm ? "DAC: Warm" : "DAC: Raw");
    const bool gate = proc.apvts.getRawParameterValue("gateMode")->load() > 0.5f;
    gateBtn.setButtonText(gate ? "Kbd: Gate" : "Kbd: Free");
    const bool scaleOn = proc.apvts.getRawParameterValue("scaleEnabled")->load() > 0.5f;
    scaleBtn.setButtonText(scaleOn ? "Scale: ON" : "Scale: OFF");
    const bool vi49On = proc.apvts.getRawParameterValue("vi49Enabled")->load() > 0.5f;
    vi49Btn.setButtonText(vi49On ? "VI49: ON" : "VI49: OFF");

    // Fetch live audio & visualizer state
    irq::EngineVisSnapshot snap;
    std::array<float, irq::IrqSynthCore::kScopeN> sL{}, sR{};
    int sIdx = 0;
    float mA = 0.0f, mB = 0.0f;
    double lHz = 0.0, beat = 0.0;
    proc.getVisualState(snap, sL, sR, sIdx, mA, mB, lHz, beat);
    slotA.meter = mA;
    slotB.meter = mB;
    visualizer.updateData(snap, sL, sR, sIdx, lnf.theme);

    juce::String mon = proc.getLastMidiStatus();
    if (lHz > 0.0)
        mon = juce::String(irq::hzToNoteName(lHz)) + " (" + juce::String(static_cast<int>(std::llround(lHz))) + " Hz)  |  " + mon;
    midiMonitorLabel.setText(mon, juce::dontSendNotification);

    // Refresh keyboard if scale/root toggled
    static bool lastScaleOn = false;
    static int lastRoot = -1;
    const int curRoot = static_cast<int>(proc.apvts.getRawParameterValue("keyRoot")->load());
    if (scaleOn != lastScaleOn || curRoot != lastRoot) {
        lastScaleOn = scaleOn;
        lastRoot = curRoot;
        refreshKeyboardConfig();
    }

    repaint(meterARect);
    repaint(meterBRect);
}

bool IrqAudioProcessorEditor::keyPressed(const juce::KeyPress& key) {
    const auto ch = static_cast<char>(std::tolower(static_cast<unsigned char>(key.getTextCharacter())));
    const char* found = std::strchr(kQwertyKeys, ch);
    if (found != nullptr && ch != '\0') {
        const int idx = static_cast<int>(found - kQwertyKeys);
        const int midi = (proc.getActiveUiOctave() + 1) * 12 + idx;
        if (activeQwertyKey != midi) {
            if (activeQwertyKey >= 0) proc.triggerUiNoteOff(activeQwertyKey);
            activeQwertyKey = midi;
            proc.triggerUiNoteOn(midi, 0.9f, 0.0);
        }
        return true;
    }
    if (key == juce::KeyPress::spaceKey) {
        const bool playing = proc.apvts.getRawParameterValue("play")->load() > 0.5f;
        if (auto* p = proc.apvts.getParameter("play"))
            p->setValueNotifyingHost(playing ? 0.0f : 1.0f);
        return true;
    }
    return false;
}

bool IrqAudioProcessorEditor::keyStateChanged(bool isKeyDown) {
    if (!isKeyDown && activeQwertyKey >= 0) {
        proc.triggerUiNoteOff(activeQwertyKey);
        activeQwertyKey = -1;
        return true;
    }
    return false;
}

void IrqAudioProcessorEditor::paint(juce::Graphics& g) {
    g.fillAll(lnf.theme.bg);

    auto drawCard = [&](juce::Rectangle<int> r, bool highlighted = false) {
        g.setColour(lnf.theme.card);
        g.fillRoundedRectangle(r.toFloat(), 10.0f);
        g.setColour(highlighted ? lnf.theme.primary : lnf.theme.border);
        g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 10.0f, highlighted ? 1.8f : 1.0f);
    };

    drawCard(headerRect);
    drawCard(slotARect, boundSlotIdx == 0);
    drawCard(crossRect);
    drawCard(slotBRect, boundSlotIdx == 1);
    drawCard(deckRect);
    drawCard(bottomRect);

    // Draw live Slot A & Slot B peak meters
    auto drawMeter = [&](juce::Rectangle<int> r, float lvl, juce::Colour col) {
        g.setColour(lnf.theme.bg);
        g.fillRoundedRectangle(r.toFloat(), 3.0f);
        const float w = static_cast<float>(r.getWidth()) * std::clamp(lvl, 0.0f, 1.0f);
        if (w > 1.0f) {
            g.setColour(col);
            g.fillRoundedRectangle(r.toFloat().withWidth(w), 3.0f);
        }
    };
    drawMeter(meterARect, slotA.meter, lnf.theme.c1);
    drawMeter(meterBRect, slotB.meter, lnf.theme.c2);

    engineDescLabel.setColour(juce::Label::textColourId, lnf.theme.muted);
    crossLabel.setColour(juce::Label::textColourId, lnf.theme.muted);
    midiMonitorLabel.setColour(juce::Label::textColourId, lnf.theme.muted);
}

void IrqAudioProcessorEditor::resized() {
    auto area = getLocalBounds().reduced(10);

    // 1. Header Bar (44px)
    headerRect = area.removeFromTop(44);
    {
        auto r = headerRect.reduced(8, 7);
        playBtn.setBounds(r.removeFromLeft(72));
        r.removeFromLeft(8);
        titleLabel.setBounds(r.removeFromLeft(240));
        r.removeFromLeft(8);
        bpmSlider.setBounds(r.removeFromLeft(94));
        r.removeFromLeft(4);
        tapBtn.setBounds(r.removeFromLeft(46));
        r.removeFromLeft(6);
        hostSyncBtn.setBounds(r.removeFromLeft(78));
        r.removeFromLeft(6);
        dacBtn.setBounds(r.removeFromLeft(84));
        r.removeFromLeft(6);
        gateBtn.setBounds(r.removeFromLeft(84));

        themeBtn.setBounds(r.removeFromRight(58));
        r.removeFromRight(6);
        wavBtn.setBounds(r.removeFromRight(52));
        r.removeFromRight(8);
        masterVolSlider.setBounds(r.removeFromRight(std::min(120, std::max(60, r.getWidth()))));
    }

    area.removeFromTop(8);

    // 2. Dual-Slot + Cross-IRQ Strip (62px)
    mixerRect = area.removeFromTop(62);
    {
        auto r = mixerRect;
        const int crossW = 190;
        const int slotW = (r.getWidth() - crossW - 16) / 2;
        slotARect = r.removeFromLeft(slotW);
        r.removeFromLeft(8);
        crossRect = r.removeFromLeft(crossW);
        r.removeFromLeft(8);
        slotBRect = r;

        auto layoutSlot = [](SlotUi& s, juce::Rectangle<int> box, juce::Rectangle<int>& meterOut) {
            auto in = box.reduced(8, 6);
            auto top = in.removeFromTop(24);
            s.selectBtn.setBounds(top.removeFromLeft(56));
            top.removeFromLeft(4);
            s.enableBtn.setBounds(top.removeFromLeft(42));
            top.removeFromLeft(8);
            s.clockBox.setBounds(top.removeFromRight(64));
            top.removeFromRight(6);
            s.engineBadge.setBounds(top);

            in.removeFromTop(4);
            meterOut = in.removeFromBottom(5);
            in.removeFromBottom(3);
            const int half = (in.getWidth() - 8) / 2;
            s.levelSlider.setBounds(in.removeFromLeft(half));
            in.removeFromLeft(8);
            s.panSlider.setBounds(in);
        };

        layoutSlot(slotA, slotARect, meterARect);
        layoutSlot(slotB, slotBRect, meterBRect);

        auto cr = crossRect.reduced(8, 6);
        auto cTop = cr.removeFromTop(22);
        crossLabel.setBounds(cTop.removeFromLeft(94));
        crossModeBox.setBounds(cTop);
        cr.removeFromTop(4);
        crossDepthSlider.setBounds(cr);
    }

    area.removeFromTop(8);

    // 3. 11-Engine Selector Pill Bar (30px)
    engineBarRect = area.removeFromTop(30);
    {
        const int gap = 4;
        const int btnW = (engineBarRect.getWidth() - gap * 10) / 11;
        auto r = engineBarRect;
        for (int i = 0; i < 11; ++i) {
            engineBtns[static_cast<size_t>(i)].setBounds(r.removeFromLeft(i == 10 ? r.getWidth() : btnW));
            if (i < 10) r.removeFromLeft(gap);
        }
    }

    area.removeFromTop(8);

    // 5. Bottom Dock (122px) reserved from bottom
    bottomRect = area.removeFromBottom(122);
    {
        auto b = bottomRect.reduced(8, 7);
        auto top = b.removeFromTop(26);
        scaleBtn.setBounds(top.removeFromLeft(80));
        top.removeFromLeft(5);
        scaleBox.setBounds(top.removeFromLeft(195));
        top.removeFromLeft(5);
        rootBox.setBounds(top.removeFromLeft(54));
        top.removeFromLeft(5);
        importSclBtn.setBounds(top.removeFromLeft(92));
        top.removeFromLeft(10);
        vi49Btn.setBounds(top.removeFromLeft(74));
        top.removeFromLeft(5);
        vi49PadBox.setBounds(top.removeFromLeft(116));
        top.removeFromLeft(8);
        octDownBtn.setBounds(top.removeFromLeft(46));
        octLabel.setBounds(top.removeFromLeft(44));
        octUpBtn.setBounds(top.removeFromLeft(46));
        top.removeFromLeft(6);
        panicBtn.setBounds(top.removeFromLeft(72));
        top.removeFromLeft(6);
        midiMonitorLabel.setBounds(top);

        b.removeFromTop(6);
        keyboard.setBounds(b);
    }

    area.removeFromBottom(8);

    // 4. Engine Control Deck (196px) reserved above bottom dock
    deckRect = area.removeFromBottom(196);
    {
        auto d = deckRect.reduced(10, 8);
        auto row1 = d.removeFromTop(24);
        resetBtn.setBounds(row1.removeFromRight(58));
        row1.removeFromRight(5);
        mutateBtn.setBounds(row1.removeFromRight(66));
        row1.removeFromRight(5);
        loadRomBtn.setBounds(row1.removeFromRight(92));
        row1.removeFromRight(8);
        engineTitleLabel.setBounds(row1.removeFromLeft(230));
        engineDescLabel.setBounds(row1);

        d.removeFromTop(6);
        auto row2 = d.removeFromTop(26);
        for (int m = 0; m < 4; ++m) {
            modeBtns[static_cast<size_t>(m)].setBounds(row2.removeFromLeft(102));
            row2.removeFromLeft(4);
        }
        row2.removeFromLeft(10);
        const int preW = std::max(100, (row2.getWidth() - 8) / 3);
        for (int pr = 0; pr < 3; ++pr) {
            presetBtns[static_cast<size_t>(pr)].setBounds(row2.removeFromLeft(pr == 2 ? row2.getWidth() : preW));
            if (pr < 2) row2.removeFromLeft(4);
        }

        d.removeFromTop(8);
        const int kW = d.getWidth() / 6;
        for (int k = 0; k < 6; ++k) {
            auto cell = d.removeFromLeft(k == 5 ? d.getWidth() : kW).reduced(4, 0);
            knobs[static_cast<size_t>(k)].nameLabel.setBounds(cell.removeFromTop(16));
            knobs[static_cast<size_t>(k)].ccBadge.setBounds(cell.removeFromBottom(14));
            knobs[static_cast<size_t>(k)].valueLabel.setBounds(cell.removeFromBottom(16));
            knobs[static_cast<size_t>(k)].slider.setBounds(cell);
        }
    }

    area.removeFromBottom(8);

    // Remaining middle height -> Live Visualizer + Stereo Oscilloscope
    visualizer.setBounds(area);
}
