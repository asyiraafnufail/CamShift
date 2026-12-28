#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace CamShiftColors
{
    const juce::Colour bgMain        { 0xff141517 };
    const juce::Colour bgSurface     { 0xff1c1e21 };
    const juce::Colour borderSubtle  { 0xff2b2e33 };
    const juce::Colour waveBg        { 0xff181a1d };
    const juce::Colour waveFill      { 0xff6b7280 };
    const juce::Colour waveDim       { 0xff2e3238 };
    const juce::Colour textPrimary   { 0xffe5e7eb };
    const juce::Colour textSecondary { 0xff8a9099 };
    const juce::Colour accentPrimary { 0xff5b8fb9 };
    const juce::Colour statusBusy    { 0xffc28f55 };
    const juce::Colour statusError   { 0xffb85c5c };
    const juce::Colour hoverFill     { 0xff25282d };
}

class CamShiftLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CamShiftLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, CamShiftColors::bgMain);
        setColour (juce::Label::textColourId, CamShiftColors::textPrimary);
        setColour (juce::TextButton::buttonColourId, CamShiftColors::bgSurface);
        setColour (juce::TextButton::buttonOnColourId, CamShiftColors::accentPrimary);
        setColour (juce::TextButton::textColourOffId, CamShiftColors::textPrimary);
        setColour (juce::TextButton::textColourOnId, CamShiftColors::bgMain);
        setColour (juce::ComboBox::backgroundColourId, CamShiftColors::bgSurface);
        setColour (juce::ComboBox::outlineColourId, CamShiftColors::borderSubtle);
        setColour (juce::ComboBox::textColourId, CamShiftColors::textPrimary);
        setColour (juce::ComboBox::arrowColourId, CamShiftColors::textSecondary);
        setColour (juce::PopupMenu::backgroundColourId, CamShiftColors::bgSurface);
        setColour (juce::PopupMenu::textColourId, CamShiftColors::textPrimary);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, CamShiftColors::hoverFill);
        setColour (juce::PopupMenu::highlightedTextColourId, CamShiftColors::textPrimary);
    }

    static juce::Font makeUiFont (float heightPx, bool semiBold = false)
    {
        const auto style = semiBold ? juce::Font::bold : juce::Font::plain;
        return juce::Font (juce::FontOptions ("Segoe UI", heightPx, style));
    }

    static juce::Font makeMonoFont (float heightPx, bool bold = false)
    {
        const auto style = bold ? juce::Font::bold : juce::Font::plain;
        return juce::Font (juce::FontOptions ("Consolas", heightPx, style));
    }

    void drawRotarySlider (juce::Graphics& g,
                           int x,
                           int y,
                           int width,
                           int height,
                           float sliderPos,
                           const float rotaryStartAngle,
                           const float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        const bool enabled = slider.isEnabled();
        const float diameter = static_cast<float> (juce::jmin (width, height)) - 8.0f;
        const float radius = diameter * 0.5f;
        const float centreX = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
        const float centreY = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        const float arcThickness = 2.5f;
        juce::Path track;
        track.addCentredArc (centreX, centreY, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (enabled ? CamShiftColors::borderSubtle : CamShiftColors::waveDim);
        g.strokePath (track, juce::PathStrokeType (arcThickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (enabled)
        {
            juce::Path valueArc;
            const bool isBipolar = (slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0);
            const float startAngle = isBipolar
                ? rotaryStartAngle + static_cast<float> ((0.0 - slider.getMinimum()) / (slider.getMaximum() - slider.getMinimum()))
                                         * (rotaryEndAngle - rotaryStartAngle)
                : rotaryStartAngle;
            valueArc.addCentredArc (centreX,
                                    centreY,
                                    radius,
                                    radius,
                                    0.0f,
                                    juce::jmin (startAngle, angle),
                                    juce::jmax (startAngle, angle),
                                    true);
            g.setColour (CamShiftColors::accentPrimary);
            g.strokePath (valueArc, juce::PathStrokeType (arcThickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const float innerRadius = radius - 6.0f;
        g.setColour (CamShiftColors::waveBg);
        g.fillEllipse (centreX - innerRadius, centreY - innerRadius, innerRadius * 2.0f, innerRadius * 2.0f);
        g.setColour (slider.hasKeyboardFocus (true) ? CamShiftColors::accentPrimary : CamShiftColors::borderSubtle);
        g.drawEllipse (centreX - innerRadius, centreY - innerRadius, innerRadius * 2.0f, innerRadius * 2.0f, 1.0f);

        const float tickStart = innerRadius * 0.25f;
        const float tickEnd = innerRadius - 2.5f;
        const float sinA = std::sin (angle);
        const float cosA = -std::cos (angle);
        g.setColour (enabled ? CamShiftColors::textPrimary : CamShiftColors::textSecondary.withAlpha (0.45f));
        g.drawLine (centreX + sinA * tickStart,
                    centreY + cosA * tickStart,
                    centreX + sinA * tickEnd,
                    centreY + cosA * tickEnd,
                    1.6f);
    }

    void drawButtonBackground (juce::Graphics& g,
                               juce::Button& button,
                               const juce::Colour&,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override
    {
        const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        const bool enabled = button.isEnabled();
        const bool toggled = button.getToggleState();

        juce::Colour fill = CamShiftColors::bgSurface;
        juce::Colour border = CamShiftColors::borderSubtle;

        if (! enabled)
        {
            fill = CamShiftColors::waveBg;
            border = CamShiftColors::waveDim;
        }
        else if (toggled)
        {
            fill = shouldDrawButtonAsDown ? CamShiftColors::accentPrimary.darker (0.15f)
                                          : (shouldDrawButtonAsHighlighted ? CamShiftColors::accentPrimary.brighter (0.08f)
                                                                           : CamShiftColors::accentPrimary);
            border = CamShiftColors::accentPrimary;
        }
        else if (shouldDrawButtonAsDown)
        {
            fill = CamShiftColors::borderSubtle;
        }
        else if (shouldDrawButtonAsHighlighted)
        {
            fill = CamShiftColors::hoverFill;
        }

        if (button.hasKeyboardFocus (true) && enabled)
            border = CamShiftColors::accentPrimary;

        g.setColour (fill);
        g.fillRoundedRectangle (bounds, 3.0f);
        g.setColour (border);
        g.drawRoundedRectangle (bounds, 3.0f, 1.0f);
    }

    void drawButtonText (juce::Graphics& g,
                         juce::TextButton& button,
                         bool,
                         bool) override
    {
        const bool enabled = button.isEnabled();
        const bool toggled = button.getToggleState();

        g.setFont (makeUiFont (11.5f, toggled));
        if (! enabled)
            g.setColour (CamShiftColors::textSecondary.withAlpha (0.45f));
        else if (toggled)
            g.setColour (CamShiftColors::bgMain);
        else
            g.setColour (CamShiftColors::textPrimary);

        g.drawFittedText (button.getButtonText(),
                          button.getLocalBounds().reduced (6, 0),
                          juce::Justification::centred,
                          1);
    }

    void drawComboBox (juce::Graphics& g,
                       int width,
                       int height,
                       bool,
                       int,
                       int,
                       int,
                       int,
                       juce::ComboBox& box) override
    {
        const auto bounds = juce::Rectangle<float> (0.5f, 0.5f, static_cast<float> (width) - 1.0f, static_cast<float> (height) - 1.0f);
        g.setColour (CamShiftColors::bgSurface);
        g.fillRoundedRectangle (bounds, 3.0f);
        g.setColour (box.hasKeyboardFocus (true) ? CamShiftColors::accentPrimary : CamShiftColors::borderSubtle);
        g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

        const float arrowX = static_cast<float> (width) - 16.0f;
        const float arrowY = static_cast<float> (height) * 0.5f - 2.0f;
        juce::Path arrow;
        arrow.startNewSubPath (arrowX, arrowY);
        arrow.lineTo (arrowX + 4.0f, arrowY + 4.0f);
        arrow.lineTo (arrowX + 8.0f, arrowY);
        g.setColour (CamShiftColors::textSecondary);
        g.strokePath (arrow, juce::PathStrokeType (1.4f));
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override
    {
        return makeMonoFont (11.5f, false);
    }

    juce::Font getPopupMenuFont() override
    {
        return makeMonoFont (11.5f, false);
    }
};
