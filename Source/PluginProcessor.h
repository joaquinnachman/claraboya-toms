#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Common.h"
#include "TomEngine.h"
#include "Updater.h"

class TomsProcessor final : public juce::AudioProcessor
{
public:
    TomsProcessor();
    ~TomsProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override                                  { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }
    const juce::String getName() const override            { return "Claraboya Toms"; }
    bool acceptsMidi() const override                      { return false; }
    bool producesMidi() const override                     { return false; }
    bool isMidiEffect() const override                     { return false; }
    double getTailLengthSeconds() const override           { return toms::lookaheadMs / 1000.0; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override       { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Aprender
    void startLearning();
    toms::Learner::Result stopLearning();
    bool isLearning() const                                { return learning.load(); }
    double learnedSeconds() const                          { return learner.seconds(); }

    // Para la pantalla: un punto cada 5 ms
    struct Column { float level, note, gain; };
    int popColumns (Column* dest, int max);
    int companions() const;

    juce::AudioProcessorValueTreeState apvts;
    juce::SharedResourcePointer<toms::Updater> updater;    // uno solo aunque haya varias instancias

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    toms::Settings readSettings() const;
    void set (const char* id, float value);

    toms::Engine engine;
    toms::Learner learner;
    std::atomic<bool> learning { false };

    juce::AbstractFifo fifo { 2048 };
    std::array<Column, 2048> columns {};
    Column pending { toms::silenceDb, toms::silenceDb, 0.0f };
    int pendingCount = 0;

    std::atomic<float> *note, *threshold, *tail, *fade, *pre, *range, *soft, *group, *listen, *bypass;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TomsProcessor)
};
