#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include "BrandLook.h"

/** La onda pasando: en claro lo que queda, en gris lo que se silencia. La línea es el umbral (se arrastra). */
class HitView final : public juce::Component
{
public:
    explicit HitView (TomsProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void pull();

private:
    float yFor (float db) const;
    void moveTo (float y);

    TomsProcessor& proc;
    juce::SharedResourcePointer<BrandFonts> fonts;
    std::vector<TomsProcessor::Column> cols;
    size_t head = 0;
    bool any = false;
};

class Knob final : public juce::Component
{
public:
    Knob (TomsProcessor&, const char* id, const juce::String& title, const juce::String& help);
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    juce::String title;
    juce::SharedResourcePointer<BrandFonts> fonts;
    juce::Slider slider;
    juce::AudioProcessorValueTreeState::SliderAttachment attach;
};

class TomsEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TomsEditor (TomsProcessor&);
    ~TomsEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh()                                { timerCallback(); }

private:
    void timerCallback() override;
    void showMenu();
    void say (const juce::String&, bool warn = false);

    TomsProcessor& proc;
    struct Look final : BrandLook
    {
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
        juce::Font getLabelFont (juce::Label&) override { return fonts->semi (12.5f); }
    } look;
    juce::SharedResourcePointer<BrandFonts> fonts;
    juce::TooltipWindow tips { this, 500 };
    juce::Image mark;
    HitView view;
    juce::TextButton learn, listen, menu, updateNow, updateLater;
    juce::ComboBox group;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> listenAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> groupAttach;
    juce::String message, familyText;
    bool messageWarn = false;
    juce::uint32 updaterSeen = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TomsEditor)
};
