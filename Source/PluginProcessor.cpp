#include "PluginProcessor.h"
#include "PluginEditor.h"

using toms::TR;

juce::AudioProcessorValueTreeState::ParameterLayout TomsProcessor::layout()
{
    using F = juce::AudioParameterFloat;
    using R = juce::NormalisableRange<float>;
    using A = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout l;

    auto unit = [] (const char* u, int decimals)
    {
        return A().withLabel (u).withStringFromValueFunction ([u, decimals] (float v, int) { return juce::String (v, decimals) + " " + u; });
    };
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };

    l.add (std::make_unique<F> (id ("nota"),   TR ("Nota del tom"),  R (45.0f, 200.0f, 1.0f, 0.6f), 85.0f, unit ("Hz", 0)));
    l.add (std::make_unique<F> (id ("umbral"), "Umbral",             R (-60.0f, -12.0f, 0.1f), -33.0f, unit ("dB", 1)));
    l.add (std::make_unique<F> (id ("cola"),   "Cola",               R (10.0f, 45.0f, 0.5f), 25.0f, unit ("dB", 1)));
    l.add (std::make_unique<F> (id ("fundido"), "Fundido",           R (20.0f, 600.0f, 1.0f, 0.5f), 150.0f, unit ("ms", 0)));
    l.add (std::make_unique<F> (id ("previo"), "Previo",             R (0.0f, 25.0f, 0.5f), 6.0f, unit ("ms", 1)));
    l.add (std::make_unique<F> (id ("reduccion"), TR ("Reducción"),  R (-100.0f, -3.0f, 0.5f, 2.5f), -100.0f,
                                A().withLabel ("dB").withStringFromValueFunction ([] (float v, int)
                                    { return v <= -99.0f ? juce::String ("Silencio") : juce::String (v, 1) + " dB"; })));
    l.add (std::make_unique<F> (id ("suaves"), "Golpes suaves",      R (0.0f, 15.0f, 0.5f), 11.0f,
                                A().withLabel ("dB").withStringFromValueFunction ([] (float v, int)
                                    { return v <= 0.0f ? juce::String ("No") : juce::String (v, 1) + " dB"; })));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("grupo"), "Grupo", juce::StringArray { "Solo", "A", "B", "C", "D" }, 1));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("descarte"), "Escuchar lo que saca", false));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("bypass"), "Bypass", false));
    return l;
}

TomsProcessor::TomsProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ClaraboyaToms", layout())
{
    auto p = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    note = p ("nota"); threshold = p ("umbral"); tail = p ("cola"); fade = p ("fundido"); pre = p ("previo");
    range = p ("reduccion"); soft = p ("suaves"); group = p ("grupo"); listen = p ("descarte"); bypass = p ("bypass");
}

bool TomsProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && layouts.getMainInputChannelSet() == out;
}

void TomsProcessor::prepareToPlay (double sampleRate, int)
{
    learning = false;
    engine.prepare (sampleRate, juce::jmax (1, getTotalNumOutputChannels()));
    learner.prepare (sampleRate);
    engine.apply (readSettings());
    setLatencySamples (engine.latencySamples());
}

toms::Settings TomsProcessor::readSettings() const
{
    toms::Settings s;
    s.noteHz = note->load();     s.thresholdDb = threshold->load(); s.tailDb = tail->load();
    s.fadeMs = fade->load();     s.preMs = pre->load();             s.softDb = soft->load();
    s.group = (int) group->load();
    s.rangeDb = range->load();
    s.listenRemoved = listen->load() > 0.5f;

    if (bypass->load() > 0.5f)   // pasa todo, con la misma demora: no se corre de lugar
    {
        s.rangeDb = 0.0f;
        s.listenRemoved = false;
    }
    return s;
}

void TomsProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), numCh = juce::jmin (getTotalNumInputChannels(), getTotalNumOutputChannels());

    for (int ch = numCh; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, n);

    if (n == 0 || numCh == 0)
        return;

    juce::int64 pos = -1;
    if (auto* ph = getPlayHead())
        if (auto info = ph->getPosition())
            if (info->getIsPlaying())
                if (auto t = info->getTimeInSamples())
                    pos = juce::jmax ((juce::int64) -1, (juce::int64) *t);

    if (learning.load (std::memory_order_acquire))
        for (int i = 0; i < n; ++i)
        {
            float m = 0;
            for (int ch = 0; ch < numCh; ++ch) m += buffer.getReadPointer (ch)[i];
            learner.push (m / (float) numCh);
        }

    engine.apply (readSettings());
    engine.process (buffer.getArrayOfWritePointers(), numCh, n, pos, [this] (toms::Engine::Point p)
    {
        pending.level = juce::jmax (pending.level, p.level);
        pending.note  = juce::jmax (pending.note, p.note);
        pending.gain  = juce::jmax (pending.gain, p.gain);

        if (++pendingCount >= 5)
        {
            const auto w = fifo.write (1);
            if (w.blockSize1 > 0) columns[(size_t) w.startIndex1] = pending;
            pending = { toms::silenceDb, toms::silenceDb, 0.0f };
            pendingCount = 0;
        }
    });
}

int TomsProcessor::popColumns (Column* dest, int max)
{
    const auto r = fifo.read (juce::jmin (max, fifo.getNumReady()));
    for (int i = 0; i < r.blockSize1; ++i) *dest++ = columns[(size_t) (r.startIndex1 + i)];
    for (int i = 0; i < r.blockSize2; ++i) *dest++ = columns[(size_t) (r.startIndex2 + i)];
    return r.blockSize1 + r.blockSize2;
}

int TomsProcessor::companions() const
{
    return toms::Family::get().companions (engine.getSlot(), (int) group->load());
}

void TomsProcessor::startLearning()
{
    learner.clear();
    learning.store (true, std::memory_order_release);
}

void TomsProcessor::set (const char* id, float value)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

toms::Learner::Result TomsProcessor::stopLearning()
{
    learning.store (false, std::memory_order_release);
    const auto r = learner.analyse();
    if (r.ok)
    {
        set ("nota", r.noteHz);
        set ("umbral", r.thresholdDb);
    }
    return r;
}

void TomsProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void TomsProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* TomsProcessor::createEditor() { return new TomsEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()  { return new TomsProcessor(); }
