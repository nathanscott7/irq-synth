#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace irq_ui {

struct ThemeColors {
    juce::Colour bg;
    juce::Colour card;
    juce::Colour surface;
    juce::Colour border;
    juce::Colour fg;
    juce::Colour muted;
    juce::Colour primary;
    juce::Colour primaryFg;
    juce::Colour c1;
    juce::Colour c2;
    juce::Colour c3;
    juce::Colour c4;
    juce::Colour c5;

    static ThemeColors dark() {
        return {
            juce::Colour(0xFF0C0F14), // bg
            juce::Colour(0xFF151A24), // card
            juce::Colour(0xFF1D2432), // surface
            juce::Colour(0xFF252C3B), // border
            juce::Colour(0xFFEEF2F8), // fg
            juce::Colour(0xFF8F9BB3), // muted
            juce::Colour(0xFF3B82F6), // primary
            juce::Colour(0xFFFFFFFF), // primaryFg
            juce::Colour(0xFF3B82F6), // c1 blue
            juce::Colour(0xFF10B981), // c2 emerald
            juce::Colour(0xFFF59E0B), // c3 amber
            juce::Colour(0xFFEF4444), // c4 red
            juce::Colour(0xFF06B6D4)  // c5 cyan
        };
    }

    static ThemeColors light() {
        return {
            juce::Colour(0xFFF4F6FA), // bg
            juce::Colour(0xFFFFFFFF), // card
            juce::Colour(0xFFEEF2F7), // surface
            juce::Colour(0xFFDBE2EC), // border
            juce::Colour(0xFF0F172A), // fg
            juce::Colour(0xFF5B677C), // muted
            juce::Colour(0xFF2563EB), // primary
            juce::Colour(0xFFFFFFFF), // primaryFg
            juce::Colour(0xFF2563EB), // c1
            juce::Colour(0xFF059669), // c2
            juce::Colour(0xFFD97706), // c3
            juce::Colour(0xFFDC2626), // c4
            juce::Colour(0xFF0891B2)  // c5
        };
    }
};

class IrqLookAndFeel : public juce::LookAndFeel_V4 {
public:
    ThemeColors theme = ThemeColors::dark();
    bool isLight = false;

    IrqLookAndFeel() {
        applyTheme(false);
    }

    void applyTheme(bool lightMode) {
        isLight = lightMode;
        theme = lightMode ? ThemeColors::light() : ThemeColors::dark();

        setColour(juce::ResizableWindow::backgroundColourId, theme.bg);
        setColour(juce::Label::textColourId, theme.fg);
        setColour(juce::TextButton::buttonColourId, theme.surface);
        setColour(juce::TextButton::buttonOnColourId, theme.primary);
        setColour(juce::TextButton::textColourOffId, theme.fg);
        setColour(juce::TextButton::textColourOnId, theme.primaryFg);
        setColour(juce::ComboBox::backgroundColourId, theme.surface);
        setColour(juce::ComboBox::textColourId, theme.fg);
        setColour(juce::ComboBox::outlineColourId, theme.border);
        setColour(juce::ComboBox::arrowColourId, theme.muted);
        setColour(juce::PopupMenu::backgroundColourId, theme.card);
        setColour(juce::PopupMenu::textColourId, theme.fg);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, theme.primary);
        setColour(juce::PopupMenu::highlightedTextColourId, theme.primaryFg);
        setColour(juce::Slider::thumbColourId, theme.primary);
        setColour(juce::Slider::trackColourId, theme.primary);
        setColour(juce::Slider::backgroundColourId, theme.border);
        setColour(juce::Slider::textBoxTextColourId, theme.fg);
        setColour(juce::Slider::textBoxBackgroundColourId, theme.surface);
        setColour(juce::Slider::textBoxOutlineColourId, theme.border);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override {
        auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
        auto col = button.getToggleState() ? theme.primary : backgroundColour;
        if (shouldDrawButtonAsDown) col = col.darker(0.12f);
        else if (shouldDrawButtonAsHighlighted) col = col.brighter(isLight ? -0.05f : 0.08f);

        g.setColour(col);
        g.fillRoundedRectangle(bounds, 6.0f);
        g.setColour(button.getToggleState() ? theme.primary : theme.border);
        g.drawRoundedRectangle(bounds, 6.0f, 1.0f);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional,
                          float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider& slider) override {
        const float radius = std::min(width, height) * 0.5f - 4.0f;
        const float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        // Background track arc
        juce::Path bgArc;
        bgArc.addCentredArc(cx, cy, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(theme.border);
        g.strokePath(bgArc, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Active value arc
        juce::Path valArc;
        valArc.addCentredArc(cx, cy, radius, radius, 0.0f, rotaryStartAngle, angle, true);
        g.setColour(slider.isEnabled() ? theme.primary : theme.muted);
        g.strokePath(valArc, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Inner dial cap
        const float innerR = radius * 0.72f;
        g.setColour(theme.surface);
        g.fillEllipse(cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f);
        g.setColour(theme.border);
        g.drawEllipse(cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f, 1.0f);

        // Pointer tick
        const float ptrLen = innerR * 0.75f;
        const float px = cx + std::sin(angle) * ptrLen;
        const float py = cy - std::cos(angle) * ptrLen;
        g.setColour(theme.fg);
        g.drawLine(cx, cy, px, py, 2.2f);
        g.setColour(theme.primary);
        g.fillEllipse(px - 2.2f, py - 2.2f, 4.4f, 4.4f);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool,
                      int, int, int, int, juce::ComboBox& box) override {
        auto bounds = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
        g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle(bounds, 6.0f);
        g.setColour(theme.border);
        g.drawRoundedRectangle(bounds, 6.0f, 1.0f);

        juce::Path arrow;
        const float ax = static_cast<float>(width) - 13.0f;
        const float ay = static_cast<float>(height) * 0.5f;
        arrow.startNewSubPath(ax - 3.5f, ay - 2.0f);
        arrow.lineTo(ax, ay + 2.5f);
        arrow.lineTo(ax + 3.5f, ay - 2.0f);
        g.setColour(theme.muted);
        g.strokePath(arrow, juce::PathStrokeType(1.5f));
    }
};

} // namespace irq_ui
