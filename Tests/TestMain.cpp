// Pruebas de Claraboya Toms con batería sintética (sin audio de clientes).
//   ClaraboyaTomsTests [captura.png]          -> además saca una captura de la ventana
//   ClaraboyaTomsTests captura.png t1 t2 t3   -> usa esos .raw (float mono, 48 kHz) para la captura
#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>
#include <thread>
#include "PluginProcessor.h"
#include "PluginEditor.h"

static int fails = 0;
static void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  ok   " : "  MAL  ") << what << std::endl;
    if (! ok) ++fails;
}

struct Head final : juce::AudioPlayHead
{
    juce::int64 pos = 0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    { PositionInfo i; i.setTimeInSamples (pos); i.setIsPlaying (playing); return i; }
};

struct Hit { double t; int tom; float amp; };
static const double notes[3] = { 130, 85, 63 };

static void ring (std::vector<float>& x, double sr, double t, double hz, double decay, float amp, float click, juce::Random& r)
{
    const auto s = (size_t) (t * sr);
    for (size_t i = 0; i < (size_t) (sr * 0.9) && s + i < x.size(); ++i)
    {
        const double k = (double) i / sr;
        x[s + i] += amp * (float) (std::sin (6.283185307 * hz * k) * std::exp (-k / decay))
                  + click * amp * (r.nextFloat() * 2 - 1) * (float) std::exp (-k / 0.004);
    }
}

/** Tres micrófonos de tom: cada golpe entra fuerte en el suyo y -22 dB en los otros; bombo y tambor en todos. */
static std::array<std::vector<float>, 3> kit (double sr, double secs, const std::vector<Hit>& hits)
{
    std::array<std::vector<float>, 3> m;
    juce::Random r (7);
    for (int i = 0; i < 3; ++i)
    {
        auto& x = m[(size_t) i];
        x.assign ((size_t) (sr * secs), 0.0f);
        for (auto& v : x) v = (r.nextFloat() * 2 - 1) * 0.0008f;
        for (double t = 0.2; t < secs - 1; t += 0.5)
        {
            ring (x, sr, t, 48, 0.09, 0.022f, 1.0f, r);
            ring (x, sr, t + 0.25, 195, 0.05, 0.035f, 1.6f, r);
        }
        for (auto& h : hits) ring (x, sr, h.t, notes[h.tom], 0.16, h.amp * (h.tom == i ? 1.0f : 0.08f), 0.6f, r);
    }
    return m;
}

static void setParam (TomsProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }

struct Rig
{
    std::array<std::unique_ptr<TomsProcessor>, 3> p;
    Head head;
    double sr; int block;
    Rig (double s, int b, bool grouped) : sr (s), block (b)
    {
        for (auto& q : p)
        {
            q = std::make_unique<TomsProcessor>();
            q->setPlayConfigDetails (1, 1, sr, block);
            q->setPlayHead (&head);
            setParam (*q, "grupo", grouped ? 1.0f : 0.0f);
            q->prepareToPlay (sr, block);
        }
    }
    std::array<std::vector<float>, 3> run (const std::array<std::vector<float>, 3>& in, juce::int64 start = 0)
    {
        auto out = in;
        const int lat = p[0]->getLatencySamples();
        for (auto& o : out) o.resize (o.size() + (size_t) lat, 0.0f);
        juce::MidiBuffer midi;
        for (size_t a = 0; a < out[0].size(); a += (size_t) block)
        {
            head.pos = start + (juce::int64) a;
            for (int i = 0; i < 3; ++i)
            {
                float* ch = out[(size_t) i].data() + a;
                juce::AudioBuffer<float> b (&ch, 1, (int) juce::jmin ((size_t) block, out[0].size() - a));
                p[(size_t) i]->processBlock (b, midi);
            }
        }
        for (auto& o : out) o.erase (o.begin(), o.begin() + lat);
        return out;
    }
};

static bool openAt (const std::vector<float>& y, double sr, double t, double secs)
{
    int n = 0;
    for (auto i = (size_t) (t * sr); i < (size_t) ((t + secs) * sr) && i < y.size(); ++i) n += y[i] != 0.0f;
    return n > (int) (secs * sr * 0.9);
}
static double openSeconds (const std::vector<float>& y, double sr)
{ return (double) std::count_if (y.begin(), y.end(), [] (float v) { return v != 0.0f; }) / sr; }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    const std::vector<Hit> hits { { 3.0, 0, 0.5f }, { 5.0, 1, 0.5f }, { 7.0, 2, 0.6f }, { 9.0, 0, 0.45f }, { 9.12, 0, 0.5f },
                                  { 11.0, 1, 0.4f }, { 11.25, 1, 0.5f }, { 13.0, 2, 0.5f }, { 15.0, 1, 0.05f }, { 17.0, 2, 0.5f } };

    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        std::cout << "\n" << sr << " Hz" << std::endl;
        const auto in = kit (sr, 20, hits);
        Rig rig (sr, 512, true);

        for (int i = 0; i < 3; ++i) rig.p[(size_t) i]->startLearning();
        rig.run (in);
        for (int i = 0; i < 3; ++i)
        {
            const auto r = rig.p[(size_t) i]->stopLearning();
            check (r.ok && std::abs (r.noteHz - notes[i]) <= 4, "aprende la nota " + juce::String (notes[i]) + " Hz -> " + juce::String (r.noteHz)
                                                                 + " (umbral " + juce::String (r.thresholdDb, 1) + ")");
        }

        const auto out = rig.run (in);
        for (auto& h : hits)
            check (openAt (out[(size_t) h.tom], sr, h.t, 0.12), "queda el golpe de " + juce::String (h.t) + " s, tom " + juce::String (h.tom + 1)
                                                                + (h.amp < 0.1f ? " (suave)" : ""));
        for (int i = 0; i < 3; ++i)
        {
            const double s = openSeconds (out[(size_t) i], sr);
            check (s > 0.5 && s < 5.0, "tom " + juce::String (i + 1) + ": quedan " + juce::String (s, 1) + " s de 20");
            float worst = 0;
            const auto& a = in[(size_t) i]; const auto& b = out[(size_t) i];
            for (auto& h : hits)
                if (h.tom == i)
                    for (auto k = (size_t) (h.t * sr); k < (size_t) ((h.t + 0.1) * sr); ++k) worst = juce::jmax (worst, std::abs (a[k] - b[k]));
            check (worst < 1.0e-6f, "tom " + juce::String (i + 1) + ": los golpes salen iguales y en su lugar");
        }
    }

    std::cout << "\nOtros" << std::endl;
    {
        const auto in = kit (48000, 20, hits);
        Rig a (48000, 64, true), b (48000, 2048, true);
        setParam (*a.p[0], "nota", 130); setParam (*b.p[0], "nota", 130);
        for (auto& q : b.p) setParam (*q, "grupo", 2.0f);
        check (a.run (in)[0] == b.run (in)[0], "da lo mismo el tamaño del buffer");
        const auto once = a.run (in), again = a.run (in);
        check (once[1] == again[1], "volver a pasar el tema da lo mismo");
    }
    {
        Rig r (48000, 512, true);
        const auto in = kit (48000, 6, hits);
        for (auto& q : r.p) setParam (*q, "bypass", 1.0f);
        const auto out = r.run (in);
        float worst = 0;
        for (size_t k = 0; k < in[0].size(); ++k) worst = juce::jmax (worst, std::abs (in[0][k] - out[0][k]));
        check (worst < 1.0e-6f, "en bypass no toca nada ni se corre");
    }
    {
        Rig r (48000, 512, false);
        std::array<std::vector<float>, 3> in;
        for (auto& x : in) x.assign (48000, 0.0f);
        in[0][1000] = std::numeric_limits<float>::quiet_NaN();
        in[0][2000] = std::numeric_limits<float>::infinity();
        for (auto& q : r.p) q->startLearning();
        const auto out = r.run (in);
        check (std::all_of (out[0].begin(), out[0].end(), [] (float v) { return std::isfinite (v); }), "no deja pasar NaN ni infinitos");
        check (! r.p[1]->stopLearning().ok, "con silencio, APRENDER avisa en vez de inventar");
    }
    {
        TomsProcessor a, b;
        setParam (a, "cola", 33.0f);
        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        check (std::abs (b.apvts.getRawParameterValue ("cola")->load() - 33.0f) < 0.01f, "el proyecto guarda los valores");
        b.setStateInformation ("basura", 6);
        check (true, "un estado roto no lo cuelga");
    }
    {
        toms::Updater::Release r;
        auto j = juce::JSON::parse (R"({"tag_name":"build-9","name":"Claraboya Toms 1.0.1 · build 9","body":"- a\n- b","assets":[
            {"name":"ClaraboyaToms-Instalador.exe","size":5,"digest":"sha256:aa","browser_download_url":"https://github.com/joaquinnachman/claraboya-toms/releases/download/build-9/ClaraboyaToms-Instalador.exe"}]})");
        check (toms::Updater::parseLatest (j, r) && r.build == 9 && r.changes.size() == 2 && r.installerUrl.isNotEmpty(), "lee la versión nueva");
        j = juce::JSON::parse (R"({"tag_name":"build-9","assets":[{"name":"X-Instalador.exe","browser_download_url":"https://otro.com/X-Instalador.exe"}]})");
        r = {};
        check (toms::Updater::parseLatest (j, r) && r.installerUrl.isEmpty(), "no acepta instaladores de otro sitio");
    }
    {
        // Tres instancias en hilos distintos, como las corre Cubase
        const auto in = kit (48000, 20, hits);
        Rig r (48000, 256, true);
        Head heads[3];
        std::vector<std::thread> th;
        for (int i = 0; i < 3; ++i)
            th.emplace_back ([&, i]
            {
                auto x = in[(size_t) i];
                auto& p = *r.p[(size_t) i];
                p.setPlayHead (&heads[i]);
                juce::MidiBuffer m;
                for (size_t a = 0; a + 256 <= x.size(); a += 256)
                {
                    heads[i].pos = (juce::int64) a;
                    float* ch = x.data() + a;
                    juce::AudioBuffer<float> b (&ch, 1, 256);
                    p.processBlock (b, m);
                }
            });
        for (auto& t : th) t.join();
        check (true, "varios hilos a la vez");
    }

    if (argc > 1)
    {
        Rig r (48000, 512, true);
        std::array<std::vector<float>, 3> in;
        if (argc > 4)
            for (int i = 0; i < 3; ++i)
            {
                juce::MemoryBlock mb;
                juce::File (juce::String (argv[2 + i])).loadFileAsData (mb);
                const auto* f = static_cast<const float*> (mb.getData());
                in[(size_t) i].assign (f, f + mb.getSize() / 4);
            }
        else in = kit (48000, 20, hits);

        for (auto& q : r.p) q->startLearning();
        r.run (in);
        for (auto& q : r.p) q->stopLearning();

        std::unique_ptr<juce::AudioProcessorEditor> ed (r.p[1]->createEditor());
        const size_t from = argc > 4 ? 48000 * 54 : 48000 * 4, len = 48000 * 8;
        std::array<std::vector<float>, 3> part;
        for (size_t i = 0; i < 3; ++i) part[i].assign (in[i].begin() + (long) from, in[i].begin() + (long) (from + len));
        for (size_t a = 0; a < len; a += 48000)
        {
            std::array<std::vector<float>, 3> sec;
            for (size_t i = 0; i < 3; ++i) sec[i].assign (part[i].begin() + (long) a, part[i].begin() + (long) (a + 48000));
            // seguido, sin la cola del Rig
            juce::MidiBuffer m;
            for (int k = 0; k + 480 <= 48000; k += 480)
            {
                r.head.pos = (juce::int64) (from + a) + k;
                for (size_t i = 0; i < 3; ++i) { float* ch = sec[i].data() + k; juce::AudioBuffer<float> b (&ch, 1, 480); r.p[i]->processBlock (b, m); }
            }
            static_cast<TomsEditor*> (ed.get())->refresh();
        }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        const auto f = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[1]));
        f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat().writeImageToStream (img, os);
    }

    std::cout << (fails == 0 ? "\nTODO BIEN" : "\nFALLARON " + std::to_string (fails)) << std::endl;
    return fails == 0 ? 0 : 1;
}
