#include "PluginEditor.h"

using toms::TR;

namespace
{
    constexpr float topDb = 0.0f, bottomDb = -66.0f;
    const char* const privacyUrl = "https://github.com/joaquinnachman/claraboya-toms/blob/main/PRIVACIDAD.md";
    const char* const termsUrl   = "https://github.com/joaquinnachman/claraboya-toms/blob/main/TERMINOS.md";
}

//==============================================================================
HitView::HitView (TomsProcessor& p) : proc (p), cols (1600, { toms::silenceDb, toms::silenceDb, 0.0f })
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

float HitView::yFor (float db) const
{
    return juce::jmap (juce::jlimit (bottomDb, topDb, db), topDb, bottomDb, 8.0f, (float) getHeight() - 8.0f);
}

void HitView::pull()
{
    TomsProcessor::Column tmp[512];
    int n;
    bool moved = false;
    while ((n = proc.popColumns (tmp, 512)) > 0)
    {
        for (int i = 0; i < n; ++i)
        {
            cols[head] = tmp[i];
            head = (head + 1) % cols.size();
            any = any || tmp[i].level > -70.0f;
        }
        moved = true;
    }
    if (moved) repaint();
}

void HitView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (brand::bgDeep);
    g.fillRoundedRectangle (r, 5.0f);

    for (int db = -12; db > (int) bottomDb; db -= 12)
    {
        g.setColour (brand::line.withAlpha (0.45f));
        g.drawHorizontalLine ((int) yFor ((float) db), 34.0f, r.getRight() - 6.0f);
        g.setColour (brand::grey.withAlpha (0.7f));
        g.setFont (fonts->semi (10.0f));
        g.drawText (juce::String (db), 4, (int) yFor ((float) db) - 7, 26, 14, juce::Justification::centredRight);
    }

    const float left = 36.0f, width = r.getWidth() - left - 6.0f, base = r.getHeight() - 8.0f;
    const int pixels = (int) width;
    juce::Path noteLine;
    bool started = false;

    for (int x = 0; x < pixels; ++x)
    {
        const auto a = (size_t) ((double) x / pixels * (double) cols.size());
        const auto b = juce::jmax (a + 1, (size_t) ((double) (x + 1) / pixels * (double) cols.size()));
        float level = toms::silenceDb, note = toms::silenceDb, gain = 0;
        for (auto i = a; i < b && i < cols.size(); ++i)
        {
            const auto& c = cols[(head + i) % cols.size()];
            level = juce::jmax (level, c.level); note = juce::jmax (note, c.note); gain = juce::jmax (gain, c.gain);
        }
        if (level > bottomDb)
        {
            g.setColour (brand::line.interpolatedWith (brand::red, gain).withMultipliedAlpha (gain > 0.01f ? 1.0f : 0.9f));
            const float y = yFor (level);
            g.fillRect (left + (float) x, y, 1.0f, base - y);
        }
        const float ny = yFor (note);
        if (! started) { noteLine.startNewSubPath (left, ny); started = true; }
        else noteLine.lineTo (left + (float) x, ny);
    }

    if (any)
    {
        g.setColour (brand::white.withAlpha (0.85f));
        g.strokePath (noteLine, juce::PathStrokeType (1.2f));
    }
    else
    {
        g.setColour (brand::grey);
        g.setFont (fonts->semi (14.0f));
        g.drawFittedText (TR ("Dale play al tema para ver los golpes"), getLocalBounds(), juce::Justification::centred, 1);
    }

    const float ty = yFor (proc.apvts.getRawParameterValue ("umbral")->load());
    g.setColour (brand::yellow);
    g.drawLine (left, ty, r.getRight() - 6.0f, ty, 1.5f);
    g.setFont (fonts->bold (10.0f, 0.06f));
    g.drawText ("UMBRAL", (int) r.getRight() - 76, (int) ty - 15, 68, 13, juce::Justification::centredRight);

    // Referencias
    float x = left + 6.0f;
    auto key = [&] (juce::Colour c, const juce::String& t)
    {
        g.setColour (c); g.fillRoundedRectangle (x, 12.0f, 9.0f, 9.0f, 2.0f);
        g.setColour (brand::grey); g.setFont (fonts->semi (11.0f));
        g.drawText (t, (int) x + 14, 9, 90, 15, juce::Justification::centredLeft);
        x += 24.0f + juce::GlyphArrangement::getStringWidth (fonts->semi (11.0f), t);
    };
    key (brand::red, "Queda");
    key (brand::line.brighter (0.15f), "Se silencia");
    key (brand::white, "Nota del tom");
}

void HitView::moveTo (float y)
{
    if (auto* p = proc.apvts.getParameter ("umbral"))
        p->setValueNotifyingHost (p->convertTo0to1 (juce::jmap (y, 8.0f, (float) getHeight() - 8.0f, topDb, bottomDb)));
    repaint();
}
void HitView::mouseDown (const juce::MouseEvent& e) { if (auto* p = proc.apvts.getParameter ("umbral")) p->beginChangeGesture(); moveTo (e.position.y); }
void HitView::mouseDrag (const juce::MouseEvent& e) { moveTo (e.position.y); }
void HitView::mouseUp (const juce::MouseEvent&)     { if (auto* p = proc.apvts.getParameter ("umbral")) p->endChangeGesture(); }

//==============================================================================
Knob::Knob (TomsProcessor& p, const char* id, const juce::String& t, const juce::String& help)
    : title (t), slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow), attach (p.apvts, id, slider)
{
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 18);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxTextColourId, brand::white);
    slider.setTooltip (help);
    slider.setDoubleClickReturnValue (true, p.apvts.getParameterRange (id).convertFrom0to1 (p.apvts.getParameter (id)->getDefaultValue()));
    slider.setTitle (t);
    addAndMakeVisible (slider);
}
void Knob::resized()                    { slider.setBounds (getLocalBounds().withTrimmedTop (17)); }
void Knob::paint (juce::Graphics& g)
{
    g.setColour (brand::grey);
    g.setFont (fonts->bold (10.5f, 0.05f));
    g.drawFittedText (title, getLocalBounds().removeFromTop (16), juce::Justification::centred, 1, 0.8f);
}

void TomsEditor::Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto r = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (5.0f);
    const float d = juce::jmin (r.getWidth(), r.getHeight()), rad = d * 0.5f - 2.0f, a = a0 + pos * (a1 - a0);
    const auto c = r.getCentre();
    juce::Path back, front;
    back.addCentredArc (c.x, c.y, rad, rad, 0, a0, a1, true);
    front.addCentredArc (c.x, c.y, rad, rad, 0, a0, a, true);
    const juce::PathStrokeType st (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (brand::line);  g.strokePath (back, st);
    g.setColour (brand::red);   g.strokePath (front, st);
    g.setColour (s.isMouseOverOrDragging() ? brand::rowHi : brand::row);
    g.fillEllipse (c.x - rad + 6, c.y - rad + 6, (rad - 6) * 2, (rad - 6) * 2);
    g.setColour (brand::white);
    g.drawLine ({ c.getPointOnCircumference (rad * 0.35f, a), c.getPointOnCircumference (rad - 9.0f, a) }, 2.5f);
}

//==============================================================================
TomsEditor::TomsEditor (TomsProcessor& p) : AudioProcessorEditor (p), proc (p), view (p)
{
    setLookAndFeel (&look);
    look.setColour (juce::ComboBox::backgroundColourId, brand::row);
    look.setColour (juce::ComboBox::textColourId, brand::white);
    look.setColour (juce::ComboBox::outlineColourId, brand::line);
    look.setColour (juce::ComboBox::arrowColourId, brand::grey);
    look.setColour (juce::TooltipWindow::backgroundColourId, brand::bgDeep);
    look.setColour (juce::TooltipWindow::textColourId, brand::white);
    look.setColour (juce::TooltipWindow::outlineColourId, brand::line);
    mark = juce::ImageCache::getFromMemory (BinaryData::marca_png, BinaryData::marca_pngSize);

    addAndMakeVisible (view);

    learn.setButtonText ("APRENDER");
    learn.getProperties().set ("primary", true);
    learn.setTooltip (TR ("Tocalo, dale play a una parte con golpes de este tom y volvé a tocarlo: encuentra solo la nota y el umbral."));
    learn.onClick = [this]
    {
        if (! proc.isLearning())
        {
            proc.startLearning();
            say (TR ("Dale play a una parte con golpes de este tom y parte del groove. Después tocá LISTO."));
        }
        else
        {
            const auto r = proc.stopLearning();
            if (r.ok) say (TR ("Listo: tom en ") + juce::String (juce::roundToInt (r.noteHz)) + " Hz, umbral en "
                           + juce::String (r.thresholdDb, 1) + " dB.");
            else      say (TR ("No escuché golpes claros de tom. Probá con una parte donde este tom suene fuerte."), true);
        }
        timerCallback();
    };
    addAndMakeVisible (learn);

    listen.setButtonText (TR ("ESCUCHAR LO QUE SACA"));
    listen.setClickingTogglesState (true);
    listen.getProperties().set ("tab", true);
    listen.setTooltip (TR ("Suena solo lo que se silencia: si escuchás un golpe de tom, bajá el umbral. Acordate de apagarlo."));
    listenAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "descarte", listen);
    addAndMakeVisible (listen);

    group.addItemList ({ "Sin grupo", "Grupo A", "Grupo B", "Grupo C", "Grupo D" }, 1);
    group.setTooltip (TR ("Los toms del mismo grupo se comparan entre sí para no confundir un golpe suave con el bleed de otro."));
    groupAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "grupo", group);
    addAndMakeVisible (group);

    menu.setButtonText (juce::String::charToString (0x2022) + juce::String::charToString (0x2022) + juce::String::charToString (0x2022));
    menu.setTooltip (TR ("Versión, actualizaciones y legales"));
    menu.setTitle (TR ("Menú"));
    menu.onClick = [this] { showMenu(); };
    addAndMakeVisible (menu);

    updateNow.setButtonText ("ACTUALIZAR");
    updateNow.getProperties().set ("primary", true);
    updateNow.onClick = [this] { proc.updater->install(); };
    updateLater.setButtonText (TR ("MÁS TARDE"));
    updateLater.onClick = [this] { proc.updater->dismiss(); };
    addChildComponent (updateNow);
    addChildComponent (updateLater);

    auto add = [this] (const char* id, const char* title, const char* help)
    {
        knobs.push_back (std::make_unique<Knob> (proc, id, TR (title), TR (help)));
        addAndMakeVisible (*knobs.back());
    };
    add ("nota",      "NOTA",          "La nota del tom. APRENDER la encuentra sola.");
    add ("umbral",    "UMBRAL",        "Cuánto tiene que sonar la nota para contarlo como golpe. También se arrastra la línea amarilla.");
    add ("suaves",    "GOLPES SUAVES", "Hasta cuánto por debajo del umbral busca golpes suaves. Necesita el plugin en los otros toms, en el mismo grupo.");
    add ("previo",    "PREVIO",        "Cuánto abre antes del ataque.");
    add ("cola",      "COLA",          "Cuánto tiene que apagarse la nota para cerrar. Más alto, cola más larga.");
    add ("fundido",   "FUNDIDO",       "Duración del fundido al cerrar.");
    add ("reduccion", "REDUCCIÓN", "Cuánto baja entre golpes. Todo a la izquierda: silencio absoluto.");

    setSize (820, 470);
    startTimerHz (30);
    timerCallback();
}

TomsEditor::~TomsEditor() { setLookAndFeel (nullptr); }

void TomsEditor::say (const juce::String& m, bool warn) { message = m; messageWarn = warn; repaint(); }

void TomsEditor::timerCallback()
{
    view.pull();

    const auto text = proc.isLearning() ? "LISTO  " + juce::String ((int) proc.learnedSeconds()) + " S" : juce::String ("APRENDER");
    if (learn.getButtonText() != text) learn.setButtonText (text);

    const int others = proc.companions();
    const bool grouped = proc.apvts.getRawParameterValue ("grupo")->load() > 0.5f;
    const auto fam = ! grouped ? TR ("Trabaja solo")
                   : others == 0 ? TR ("Sin otros toms en el grupo")
                   : TR ("Se compara con ") + juce::String (others) + (others == 1 ? TR (" tom más") : TR (" toms más"));
    if (fam != familyText) { familyText = fam; repaint(); }

    if (proc.updater->getRevision() != updaterSeen)
    {
        updaterSeen = proc.updater->getRevision();
        const auto s = proc.updater->getStatus();
        using S = toms::Updater::State;
        const bool offer = s.state == S::available && ! s.dismissed;
        updateNow.setVisible (offer);
        updateLater.setVisible (offer);
        if (offer)                          say (TR ("Hay una versión nueva: ") + s.latest.label);
        else if (s.state == S::downloading) say (TR ("Bajando la actualización… ") + juce::String (juce::roundToInt (juce::jmax (0.0f, s.progress) * 100.0f)) + " %");
        else if (s.state == S::launching)   say (TR ("Se abre el instalador. Guardá y cerrá Cubase para terminar."));
        else if (s.state == S::failed)      say (s.error, true);
        else if (s.state == S::checking)    say (TR ("Buscando actualizaciones…"));
        else if (s.state == S::upToDate && message.startsWith ("Buscando")) say (TR ("Tenés la última versión."));
        else if (s.dismissed)               say ({});
    }
}

void TomsEditor::showMenu()
{
    juce::PopupMenu m;
    m.setLookAndFeel (&look);
    m.addSectionHeader ("Claraboya Toms " + toms::Updater::currentLabel());
    m.addItem (1, "Buscar actualizaciones");
    m.addItem (2, "Volver a los valores iniciales");
    m.addSeparator();
    m.addItem (3, TR ("Política de privacidad"));
    m.addItem (4, TR ("Términos de uso"));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menu),
                     [safe = juce::Component::SafePointer<TomsEditor> (this)] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1) safe->proc.updater->checkNow();
        if (r == 2)
            for (auto* p : safe->proc.getParameters())
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->getDefaultValue());
                p->endChangeGesture();
            }
        if (r == 3) juce::URL (privacyUrl).launchInDefaultBrowser();
        if (r == 4) juce::URL (termsUrl).launchInDefaultBrowser();
    });
}

void TomsEditor::paint (juce::Graphics& g)
{
    g.fillAll (brand::bg);
    g.setColour (brand::white);
    if (mark.isValid())
    {
        g.setColour (juce::Colour (0xfff2f2f2));
        g.fillRoundedRectangle (16.0f, 12.0f, 36.0f, 36.0f, 6.0f);
        g.setOpacity (1.0f);
        g.drawImage (mark, juce::Rectangle<float> (20.0f, 16.0f, 28.0f, 28.0f), juce::RectanglePlacement::centred);
    }
    g.setColour (brand::white);
    g.setFont (fonts->title (28.0f));
    g.drawText ("CLARABOYA TOMS", 62, 12, 230, 36, juce::Justification::centredLeft);

    g.setColour (brand::grey);
    g.setFont (fonts->semi (12.0f));
    g.drawText (familyText, getWidth() - 400, 12, 200, 36, juce::Justification::centredRight);

    g.setColour (messageWarn ? brand::yellow : brand::white);
    g.setFont (fonts->semi (12.5f));
    g.drawFittedText (message, 16, getHeight() - 44, getWidth() - (updateNow.isVisible() ? 270 : 32), 32, juce::Justification::centredLeft, 2);
}

void TomsEditor::resized()
{
    auto r = getLocalBounds().reduced (16, 12);
    auto top = r.removeFromTop (36);
    menu.setBounds (top.removeFromRight (40).reduced (0, 4));
    top.removeFromRight (8);
    group.setBounds (top.removeFromRight (120).reduced (0, 4));

    auto foot = r.removeFromBottom (32);
    updateLater.setBounds (foot.removeFromRight (100));
    foot.removeFromRight (8);
    updateNow.setBounds (foot.removeFromRight (120));
    r.removeFromBottom (6);

    auto row = r.removeFromBottom (104);
    const int w = row.getWidth() / (int) knobs.size();
    for (auto& k : knobs) k->setBounds (row.removeFromLeft (w).reduced (3, 0));

    r.removeFromBottom (10);
    auto buttons = r.removeFromBottom (34);
    learn.setBounds (buttons.removeFromLeft (150));
    buttons.removeFromLeft (10);
    listen.setBounds (buttons.removeFromLeft (200));
    r.removeFromBottom (10);
    r.removeFromTop (10);
    view.setBounds (r);
}
