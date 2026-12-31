#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace gladvox
{
namespace theme
{
    inline const juce::Colour bg       (0xFF0B0E12);
    inline const juce::Colour surface  (0xFF12171F);
    inline const juce::Colour card     (0xFF171D27);
    inline const juce::Colour border   (0xFF1F2937);
    inline const juce::Colour borderHi (0xFF2E3B4E);
    inline const juce::Colour text     (0xFFF1F5F9);
    inline const juce::Colour muted    (0xFF8B9BB0);
    inline const juce::Colour cyan     (0xFF38BDF8);
    inline const juce::Colour emerald  (0xFF10B981);
    inline const juce::Colour amber    (0xFFF59E0B);
    inline const juce::Colour red      (0xFFEF4444);
}

/**
 * Custom Flat Bento Minimal LookAndFeel for GLADVOX v0.2.1.
 * Clean 1px hairline borders, zero skeuomorphic clutter, crisp single-accent cyan.
 */
class GladvoxLookAndFeel : public juce::LookAndFeel_V4
{
public:
    GladvoxLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, theme::bg);
        setColour(juce::Label::textColourId, theme::text);
        setColour(juce::TextEditor::backgroundColourId, theme::surface);
        setColour(juce::TextEditor::outlineColourId, theme::borderHi);
        setColour(juce::TextEditor::focusedOutlineColourId, theme::cyan);
        setColour(juce::TextEditor::textColourId, theme::text);
        setColour(juce::ComboBox::backgroundColourId, theme::surface);
        setColour(juce::ComboBox::outlineColourId, theme::borderHi);
        setColour(juce::ComboBox::textColourId, theme::text);
        setColour(juce::ListBox::backgroundColourId, theme::surface);
        setColour(juce::ScrollBar::thumbColourId, theme::borderHi);
    }

    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
        auto base = backgroundColour;
        if (button.getToggleState())
            base = button.findColour(juce::TextButton::buttonOnColourId);
        if (shouldDrawButtonAsDown)
            base = base.brighter(0.12f);
        else if (shouldDrawButtonAsHighlighted)
            base = base.brighter(0.06f);

        g.setColour(base);
        g.fillRoundedRectangle(bounds, 7.0f);

        const auto outline = button.getToggleState()
            ? theme::cyan.withAlpha(0.75f)
            : (shouldDrawButtonAsHighlighted ? theme::borderHi.brighter(0.25f) : theme::borderHi);
        g.setColour(outline);
        g.drawRoundedRectangle(bounds, 7.0f, 1.0f);
    }

    void drawLinearSlider(juce::Graphics& g,
                          int x, int y, int width, int height,
                          float sliderPos,
                          float /*minSliderPos*/, float /*maxSliderPos*/,
                          const juce::Slider::SliderStyle style,
                          juce::Slider& slider) override
    {
        const bool isHoriz = (style == juce::Slider::LinearHorizontal || style == juce::Slider::LinearBar);
        const auto accent = slider.findColour(juce::Slider::trackColourId);

        if (isHoriz)
        {
            const float trackY = static_cast<float>(y) + static_cast<float>(height) * 0.5f - 2.0f;
            juce::Rectangle<float> track(static_cast<float>(x), trackY, static_cast<float>(width), 4.0f);
            g.setColour(theme::borderHi);
            g.fillRoundedRectangle(track, 2.0f);

            const float fillW = juce::jlimit(0.0f, track.getWidth(), sliderPos - static_cast<float>(x));
            g.setColour(accent);
            g.fillRoundedRectangle(track.withWidth(fillW), 2.0f);

            g.setColour(theme::text);
            g.fillRoundedRectangle(sliderPos - 4.0f, static_cast<float>(y) + static_cast<float>(height) * 0.5f - 7.0f, 8.0f, 14.0f, 3.0f);
        }
        else
        {
            const float trackX = static_cast<float>(x) + static_cast<float>(width) * 0.5f - 2.0f;
            juce::Rectangle<float> track(trackX, static_cast<float>(y), 4.0f, static_cast<float>(height));
            g.setColour(theme::borderHi);
            g.fillRoundedRectangle(track, 2.0f);

            const float fillH = juce::jlimit(0.0f, track.getHeight(), static_cast<float>(y + height) - sliderPos);
            g.setColour(accent);
            g.fillRoundedRectangle(track.getX(), sliderPos, 4.0f, fillH, 2.0f);

            g.setColour(theme::cyan);
            g.fillRoundedRectangle(static_cast<float>(x) + static_cast<float>(width) * 0.5f - 11.0f, sliderPos - 5.0f, 22.0f, 10.0f, 4.0f);
        }
    }

    void drawToggleButton(juce::Graphics& g,
                          juce::ToggleButton& button,
                          bool /*shouldDrawButtonAsHighlighted*/,
                          bool /*shouldDrawButtonAsDown*/) override
    {
        const bool on = button.getToggleState();
        const float pillW = 34.0f;
        const float pillH = 18.0f;
        const float py = (static_cast<float>(button.getHeight()) - pillH) * 0.5f;
        juce::Rectangle<float> pill(2.0f, py, pillW, pillH);

        g.setColour(on ? theme::emerald.withAlpha(0.32f) : theme::card);
        g.fillRoundedRectangle(pill, pillH * 0.5f);
        g.setColour(on ? theme::emerald : theme::borderHi);
        g.drawRoundedRectangle(pill, pillH * 0.5f, 1.0f);

        const float knobX = on ? (pill.getRight() - pillH + 2.0f) : (pill.getX() + 2.0f);
        g.setColour(on ? theme::emerald : theme::muted);
        g.fillEllipse(knobX, py + 2.0f, pillH - 4.0f, pillH - 4.0f);

        g.setColour(on ? theme::text : theme::muted);
        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.drawText(button.getButtonText(), 42, 0, button.getWidth() - 44, button.getHeight(),
                   juce::Justification::centredLeft, true);
    }
};

} // namespace gladvox
