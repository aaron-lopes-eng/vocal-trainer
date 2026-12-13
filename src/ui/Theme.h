#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace vt::theme
{

inline const juce::Colour bgDeep       { 0xff0c0f16 };
inline const juce::Colour bgPanel      { 0xff131824 };
inline const juce::Colour bgElevated   { 0xff1b2233 };
inline const juce::Colour bgHover      { 0xff242e45 };
inline const juce::Colour borderSubtle { 0xff28334a };
inline const juce::Colour borderBright { 0xff3b4d6e };

inline const juce::Colour textPrimary   { 0xffeef2ff };
inline const juce::Colour textSecondary { 0xff94a3b8 };
inline const juce::Colour textMuted     { 0xff64748b };

inline const juce::Colour accentCyan    { 0xff38bdf8 };
inline const juce::Colour accentIndigo  { 0xff6366f1 };
inline const juce::Colour pitchGood     { 0xff22c55e }; // Within ~15 cents
inline const juce::Colour pitchWarn     { 0xfff59e0b }; // Within ~30-35 cents
inline const juce::Colour pitchOff      { 0xfff43f5e }; // > 35 cents
inline const juce::Colour passaggioLine { 0xffc084fc }; // Passaggio reference line

inline juce::Font makeFont(float size, bool bold = false)
{
    auto opts = juce::FontOptions(size);
    if (bold)
        opts = opts.withStyle("Bold");
    return juce::Font(opts);
}

class VocalLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    VocalLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, bgDeep);
        setColour(juce::DocumentWindow::backgroundColourId, bgDeep);

        setColour(juce::Label::textColourId, textPrimary);
        setColour(juce::TextEditor::backgroundColourId, bgDeep);
        setColour(juce::TextEditor::textColourId, textPrimary);
        setColour(juce::TextEditor::outlineColourId, borderSubtle);
        setColour(juce::TextEditor::focusedOutlineColourId, accentCyan);

        setColour(juce::TextButton::buttonColourId, bgElevated);
        setColour(juce::TextButton::buttonOnColourId, accentIndigo);
        setColour(juce::TextButton::textColourOffId, textPrimary);
        setColour(juce::TextButton::textColourOnId, juce::Colours::white);

        setColour(juce::ComboBox::backgroundColourId, bgElevated);
        setColour(juce::ComboBox::textColourId, textPrimary);
        setColour(juce::ComboBox::outlineColourId, borderSubtle);
        setColour(juce::ComboBox::arrowColourId, textSecondary);

        setColour(juce::PopupMenu::backgroundColourId, bgElevated);
        setColour(juce::PopupMenu::textColourId, textPrimary);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, accentIndigo);
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);

        setColour(juce::Slider::trackColourId, accentCyan);
        setColour(juce::Slider::backgroundColourId, bgDeep);
        setColour(juce::Slider::thumbColourId, textPrimary);
        setColour(juce::Slider::textBoxTextColourId, textPrimary);
        setColour(juce::Slider::textBoxBackgroundColourId, bgDeep);
        setColour(juce::Slider::textBoxOutlineColourId, borderSubtle);

        setColour(juce::ToggleButton::textColourId, textPrimary);
        setColour(juce::ToggleButton::tickColourId, accentCyan);

        setColour(juce::ListBox::backgroundColourId, bgPanel);
        setColour(juce::ListBox::outlineColourId, borderSubtle);
        setColour(juce::ScrollBar::thumbColourId, borderBright);
    }

    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
        auto base = backgroundColour;

        if (!button.isEnabled())
            base = base.withAlpha(0.4f);
        else if (shouldDrawButtonAsDown)
            base = base.brighter(0.18f);
        else if (shouldDrawButtonAsHighlighted)
            base = base.brighter(0.09f);

        g.setColour(base);
        g.fillRoundedRectangle(bounds, 6.0f);

        g.setColour(button.getToggleState() ? accentCyan.withAlpha(0.75f) : borderSubtle);
        g.drawRoundedRectangle(bounds, 6.0f, 1.0f);
    }

    void drawComboBox(juce::Graphics& g,
                      int width,
                      int height,
                      bool isButtonDown,
                      int /*buttonX*/,
                      int /*buttonY*/,
                      int /*buttonW*/,
                      int /*buttonH*/,
                      juce::ComboBox& box) override
    {
        auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
        g.setColour(isButtonDown ? bgHover : bgElevated);
        g.fillRoundedRectangle(bounds, 6.0f);

        g.setColour(box.hasKeyboardFocus(true) ? accentCyan : borderSubtle);
        g.drawRoundedRectangle(bounds, 6.0f, 1.0f);

        // Minimal downward chevron
        juce::Path arrow;
        const float cx = static_cast<float>(width) - 13.0f;
        const float cy = static_cast<float>(height) * 0.5f;
        arrow.startNewSubPath(cx - 4.0f, cy - 2.0f);
        arrow.lineTo(cx, cy + 2.5f);
        arrow.lineTo(cx + 4.0f, cy - 2.0f);
        g.setColour(textSecondary);
        g.strokePath(arrow, juce::PathStrokeType(1.5f));
    }

    void drawLinearSlider(juce::Graphics& g,
                          int x,
                          int y,
                          int width,
                          int height,
                          float sliderPos,
                          float /*minSliderPos*/,
                          float /*maxSliderPos*/,
                          juce::Slider::SliderStyle style,
                          juce::Slider& slider) override
    {
        if (style != juce::Slider::LinearHorizontal)
        {
            LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, 0.0f, 0.0f, style, slider);
            return;
        }

        const float trackY = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const float trackH = 4.0f;
        const float left = static_cast<float>(x);
        const float w = static_cast<float>(width);

        g.setColour(bgDeep);
        g.fillRoundedRectangle(left, trackY - trackH * 0.5f, w, trackH, 2.0f);

        const float filledW = std::clamp(sliderPos - left, 0.0f, w);
        g.setColour(accentCyan);
        g.fillRoundedRectangle(left, trackY - trackH * 0.5f, filledW, trackH, 2.0f);

        const float thumbR = 6.5f;
        g.setColour(textPrimary);
        g.fillEllipse(sliderPos - thumbR, trackY - thumbR, thumbR * 2.0f, thumbR * 2.0f);
        g.setColour(accentCyan);
        g.drawEllipse(sliderPos - thumbR, trackY - thumbR, thumbR * 2.0f, thumbR * 2.0f, 1.5f);
    }
};

} // namespace vt::theme
