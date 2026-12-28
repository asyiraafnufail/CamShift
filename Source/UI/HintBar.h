#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CamShiftLookAndFeel.h"

class HintBar : public juce::Component
{
public:
    static constexpr const char* kDefaultHint =
        "Drop WAV/FLAC/MP3 here. | Tarik file audio ke area waveform.";

    HintBar()
    {
        setInterceptsMouseClicks (false, false);
    }

    void setHint (const juce::String& text)
    {
        const auto next = text.isNotEmpty() ? text : juce::String (kDefaultHint);
        if (currentText != next)
        {
            currentText = next;
            repaint();
        }
    }

    void resetHint()
    {
        setHint (kDefaultHint);
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        g.fillAll (CamShiftColors::bgSurface);

        g.setColour (CamShiftColors::borderSubtle);
        g.drawHorizontalLine (0, 0.0f, bounds.getWidth());

        g.setColour (CamShiftColors::textSecondary);
        g.setFont (CamShiftLookAndFeel::makeUiFont (11.0f, false));
        g.drawText (currentText,
                    getLocalBounds().reduced (14, 0),
                    juce::Justification::centredLeft,
                    true);
    }

private:
    juce::String currentText { kDefaultHint };
};

class HoverHintListener : public juce::MouseListener
{
public:
    HoverHintListener (HintBar& bar, juce::String text)
        : hintBar (bar), hintText (std::move (text))
    {
    }

    void mouseEnter (const juce::MouseEvent&) override
    {
        hintBar.setHint (hintText);
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        hintBar.resetHint();
    }

private:
    HintBar& hintBar;
    juce::String hintText;
};
