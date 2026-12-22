#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

/*  Motor de Claraboya Toms. Sin JUCE: se prueba solo.

    No abre por volumen general: mira la nota del tom (su fundamental), busca hacia
    atrás dónde arrancó el ataque y deja la cola hasta que la nota se apaga.
    Para poder "ver" el ataque antes de abrir trabaja con 150 ms de latencia
    (Cubase la compensa solo).

    Las instancias del mismo grupo se comparan entre sí: un golpe suave se conserva
    solo si suena más fuerte en este micrófono que en los de los otros toms.
*/
namespace toms
{
    constexpr float silenceDb = -120.0f;
    constexpr int lookaheadMs = 150;

    inline float powDb (double p) { return p > 1.0e-12 ? (float) (10.0 * std::log10 (p)) : silenceDb; }

    //==========================================================================
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

        void set (bool high, double f, double q, double sr)
        {
            const double w = 2.0 * 3.14159265358979323846 * std::min (f, sr * 0.45) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
            const double k = high ? (1.0 + c) : (1.0 - c);
            b0 = k * 0.5 / a0; b1 = (high ? -k : k) / a0; b2 = b0; a1 = -2.0 * c / a0; a2 = (1.0 - al) / a0;
        }
        double tick (double x)
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y;
            return y;
        }
        void reset() { z1 = z2 = 0; }
    };

    /** Pasabanda alrededor de la nota del tom (4.º orden de cada lado). */
    struct NoteFilter
    {
        std::array<Biquad, 4> s;
        void set (double hz, double sr)
        {
            s[0].set (true, hz * 0.80, 0.5412, sr);  s[1].set (true, hz * 0.80, 1.3066, sr);
            s[2].set (false, hz * 1.25, 0.5412, sr); s[3].set (false, hz * 1.25, 1.3066, sr);
        }
        double tick (double x) { for (auto& b : s) x = b.tick (x); return x; }
        void reset() { for (auto& b : s) b.reset(); }
    };

    //==========================================================================
    /** Pizarra compartida por las instancias que viven en el mismo Cubase. Sin candados. */
    class Family
    {
    public:
        static constexpr int slots = 32, ring = 8192;

        struct Slot
        {
            std::atomic<bool> used { false };
            std::atomic<int> group { 0 };
            std::atomic<std::int64_t> newest { -1 };
            std::array<std::atomic<std::int64_t>, ring> stamp;
            std::array<std::atomic<float>, ring> level;
        };

        static Family& get() { static Family f; return f; }

        int join()
        {
            for (int i = 0; i < slots; ++i)
            {
                bool expected = false;
                if (all[(size_t) i].used.compare_exchange_strong (expected, true))
                {
                    for (auto& t : all[(size_t) i].stamp) t.store (-1);
                    all[(size_t) i].newest.store (-1);
                    all[(size_t) i].group.store (0);
                    return i;
                }
            }
            return -1;
        }
        void leave (int i)              { if (i >= 0) { all[(size_t) i].group.store (0); all[(size_t) i].used.store (false); } }
        void setGroup (int i, int g)    { if (i >= 0) all[(size_t) i].group.store (g); }

        void post (int i, std::int64_t tick, float db)
        {
            if (i < 0 || tick < 0) return;
            auto& s = all[(size_t) i];
            const auto k = (size_t) (tick % ring);
            s.stamp[k].store (-1, std::memory_order_release);
            s.level[k].store (db, std::memory_order_release);
            s.stamp[k].store (tick, std::memory_order_release);
            s.newest.store (tick, std::memory_order_release);
        }

        /** Nivel más alto de los OTROS toms del grupo entre dos momentos.
            false = no hay con quién comparar, o alguno todavía no pasó por ahí (hay que esperarlo). */
        bool loudestOther (int me, int group, std::int64_t from, std::int64_t to, float& db) const
        {
            if (me < 0 || group <= 0 || from < 0) return false;
            bool any = false;
            db = silenceDb;
            for (int i = 0; i < slots; ++i)
            {
                auto& s = all[(size_t) i];
                if (i == me || ! s.used.load() || s.group.load() != group) continue;
                if (std::llabs (s.newest.load (std::memory_order_acquire) - to) > 2000) continue;   // parada o en otra parte del tema
                int seen = 0;
                float m = silenceDb;
                for (auto t = from; t <= to; ++t)
                {
                    const auto k = (size_t) (t % ring);
                    if (s.stamp[k].load (std::memory_order_acquire) != t) continue;
                    m = std::max (m, s.level[k].load (std::memory_order_acquire));
                    ++seen;
                }
                if (seen * 10 < (to - from + 1) * 8) return false;
                any = true;
                db = std::max (db, m);
            }
            return any;
        }

        int companions (int me, int group) const
        {
            int n = 0;
            if (group > 0)
                for (int i = 0; i < slots; ++i)
                    n += (i != me && all[(size_t) i].used.load() && all[(size_t) i].group.load() == group) ? 1 : 0;
            return n;
        }

    private:
        std::array<Slot, slots> all;
    };

    //==========================================================================
    struct Settings
    {
        float noteHz = 85.0f;
        float thresholdDb = -33.0f;
        float tailDb = 25.0f;         // cuánto tiene que caer la nota para cerrar
        float fadeMs = 150.0f;
        float preMs = 6.0f;
        float rangeDb = -100.0f;      // <= -99: silencio absoluto
        float softDb = 11.0f;          // cuánto por debajo del umbral se buscan golpes suaves (0 = no)
        int group = 1;
        bool listenRemoved = false;
    };

    class Engine
    {
    public:
        struct Point { float level, note, gain; };

        Engine() : slot (Family::get().join()) {}
        ~Engine() { Family::get().leave (slot); }
        Engine (const Engine&) = delete;
        Engine& operator= (const Engine&) = delete;

        void prepare (double sampleRate, int channels)
        {
            sr = sampleRate;
            hop = std::max (1, (int) std::lround (sr / 1000.0));
            latency = lookaheadMs * hop;
            delay.assign ((size_t) std::max (1, channels), std::vector<float> ((size_t) latency, 0.0f));
            applied = {};
            reset();
        }

        void reset()
        {
            for (auto& d : delay) std::fill (d.begin(), d.end(), 0.0f);
            filter.reset();
            level.fill (silenceDb); attack.fill (silenceDb); note.fill (silenceDb);
            notePow.fill (0); rawPow.fill (0);
            accRaw = accNote = sumNote = sumRaw = 0;
            write = 0; inHop = 0; now = 0; softSince = -1; open = false; hitCount = 0;
            count = 0;
            lastPos = -1;
        }

        int latencySamples() const { return latency; }
        int getSlot() const        { return slot; }

        void apply (const Settings& s)
        {
            if (s.noteHz != applied.noteHz || ! filterReady)
            {
                filter.set (s.noteHz, sr);
                filterReady = true;
            }
            if (s.group != applied.group || ! groupReady)
            {
                Family::get().setGroup (slot, s.group);
                groupReady = true;
            }
            applied = s;
            floorGain = s.rangeDb <= -99.0f ? 0.0f : std::pow (10.0f, s.rangeDb / 20.0f);
        }

        /** pos = posición en la línea de tiempo (samples), o -1 si el DAW no la da. */
        template <typename OnPoint>
        void process (float* const* ch, int numCh, int n, std::int64_t pos, OnPoint&& onPoint)
        {
            // Salto en la línea de tiempo (loop, relocalizar): lo que quedó en la memoria no vale más.
            if (pos >= 0 && lastPos >= 0 && std::llabs (pos - lastPos) > hop)
            {
                const auto keep = pos;
                reset();
                lastPos = keep;
            }

            numCh = std::min (numCh, (int) delay.size());
            for (int i = 0; i < n; ++i)
            {
                double m = 0;
                for (int c = 0; c < numCh; ++c) m += ch[c][i];
                m /= std::max (1, numCh);
                if (! std::isfinite (m)) m = 0;

                const double f = filter.tick (m);
                accRaw += m * m; accNote += f * f;

                const float g = gainNow (inHop);
                const float out = applied.listenRemoved ? 1.0f - g : floorGain + (1.0f - floorGain) * g;

                for (int c = 0; c < numCh; ++c)
                {
                    auto& d = delay[(size_t) c][(size_t) write];
                    const float y = d;
                    d = ch[c][i];
                    ch[c][i] = out <= 0.0f ? 0.0f : y * out;
                }
                if (++write >= latency) write = 0;

                if (++inHop >= hop)
                {
                    tick (pos >= 0 ? (pos + i) / hop : -1);
                    onPoint (Point { at (level, now - lookaheadMs), at (note, now - lookaheadMs), g });
                    inHop = 0;
                }
            }
            lastPos = pos >= 0 ? pos + n : -1;
        }

        int hits() const { return hitCount; }

    private:
        static constexpr int hist = 512, maxHits = 16;
        struct Interval { std::int64_t from, closeAt; };   // en ms: abre en from, empieza a apagarse en closeAt

        template <typename A> static auto at (const A& a, std::int64_t t) { return a[(size_t) (((t % hist) + hist) % hist)]; }
        template <typename A, typename V> static void put (A& a, std::int64_t t, V v) { a[(size_t) (t % hist)] = v; }

        float gainNow (int sub) const
        {
            const double t = (double) (now - lookaheadMs + 1) + (double) sub / hop;
            double g = 0;
            for (int i = 0; i < count; ++i)
            {
                const auto& v = iv[(size_t) i];
                const double a = t - (double) v.from;
                if (a <= 0) continue;
                const double up = a >= 4.0 ? 1.0 : 0.5 - 0.5 * std::cos (3.14159265358979 * a / 4.0);
                const double r = t - (double) v.closeAt, fade = std::max (1.0f, applied.fadeMs);
                const double down = r <= 0 ? 1.0 : (r >= fade ? 0.0 : 0.5 + 0.5 * std::cos (3.14159265358979 * r / fade));
                g = std::max (g, std::min (up, down));
            }
            return (float) g;
        }

        void hit (std::int64_t t)   // t: cuándo se notó el golpe (puede ser un poco antes que ahora)
        {
            // El ataque: el pico de banda ancha de los últimos ms y, desde ahí, para atrás hasta que empieza.
            auto q = t;
            for (auto k = t; k > t - 95 && k >= 0; --k) if (at (attack, k) > at (attack, q)) q = k;
            auto o = q;
            const float top = at (attack, q);
            while (o > q - 45 && o > t - 135 && o > 0 && at (attack, o) > top - 22.0f) --o;
            const auto from = std::max (o - (std::int64_t) std::lround (applied.preMs), now - lookaheadMs + 2);
            ++hitCount;

            // Pegado al anterior y todavía no salió: es la misma frase, no se cierra en el medio.
            if (count > 0 && from <= iv[(size_t) (count - 1)].closeAt + (std::int64_t) applied.fadeMs
                          && iv[(size_t) (count - 1)].closeAt > now - lookaheadMs + 1)
            {
                iv[(size_t) (count - 1)].closeAt = never;
            }
            else
            {
                if (count == maxHits) { std::move (iv.begin() + 1, iv.end(), iv.begin()); --count; }
                iv[(size_t) count++] = { from, never };
            }
            open = true;
            peak = low = at (note, t);
            peakAt = t;
        }

        void tick (std::int64_t absolute)
        {
            const auto t = ++now;
            const double raw = accRaw / hop, nb = accNote / hop;
            accRaw = accNote = 0;

            // 30 ms para la nota, 10 ms para el nivel, 2 ms para el ataque
            put (notePow, t, nb); put (rawPow, t, raw);
            double sn = 0, srw = 0;
            for (int k = 0; k < 30; ++k) sn += at (notePow, t - k);
            for (int k = 0; k < 10; ++k) srw += at (rawPow, t - k);
            const float b = powDb (sn / 30), lv = powDb (srw / 10);
            put (note, t, b);
            put (level, t, lv);
            put (attack, t, powDb ((raw + at (rawPow, t - 1)) * 0.5));
            Family::get().post (slot, absolute, lv);

            while (count > 0 && (double) (t - lookaheadMs - 2) > (double) iv[0].closeAt + applied.fadeMs)
            {
                std::move (iv.begin() + 1, iv.begin() + count, iv.begin());
                --count;
            }

            const float thr = applied.thresholdDb, soft = thr - applied.softDb;

            if (open)
            {
                low = std::min (low, b);
                if (b > peak || (b > low + 5.0f && b > soft))   // creció de nuevo: otro golpe
                {
                    if (b > low + 5.0f && t - peakAt > 60) ++hitCount;
                    peak = low = b;
                    peakAt = t;
                }
                if (b < std::max (peak - applied.tailDb, thr - 14.0f) || t - peakAt > 2500)
                {
                    iv[(size_t) (count - 1)].closeAt = t - 15;   // 15 ms: la demora propia de la medición
                    open = false;
                    softSince = -1;
                }
                return;
            }

            if (b > thr) { hit (t); softSince = -1; return; }

            // Golpes suaves: solo si hay otros toms con quienes comparar y acá suena más fuerte.
            if (applied.softDb > 0.0f && b > soft)
            {
                if (softSince < 0) softSince = t;
                if (absolute >= 0 && t - softSince >= 12 && t - softSince <= 75)
                {
                    const auto late = t - (softSince + 12);   // se juzga siempre el mismo instante
                    float before = 0.0f, mine = silenceDb, other = silenceDb;
                    for (int k = 38; k <= 88; ++k) before = std::min (before, at (note, softSince - k));
                    for (int k = 0; k < 40; ++k) mine = std::max (mine, at (level, t - late - k));
                    const float then = at (note, t - late);
                    if (then > before + 8.0f
                        && Family::get().loudestOther (slot, applied.group, absolute - late - 39, absolute - late, other)
                        && mine > other + 4.0f)
                    {
                        hit (t - late);
                        softSince = -1;
                    }
                }
            }
            else softSince = -1;
        }

        static constexpr std::int64_t never = INT64_MAX / 4;

        double sr = 48000;
        int hop = 48, latency = 7200, write = 0, inHop = 0, slot = -1, count = 0, hitCount = 0;
        std::vector<std::vector<float>> delay;
        NoteFilter filter;
        Settings applied;
        bool filterReady = false, groupReady = false, open = false;
        float floorGain = 0, peak = 0, low = 0;
        double accRaw = 0, accNote = 0, sumNote = 0, sumRaw = 0;
        std::int64_t now = 0, softSince = -1, peakAt = 0, lastPos = -1;
        std::array<float, hist> level, attack, note;
        std::array<double, hist> notePow, rawPow;
        std::array<Interval, maxHits> iv {};
    };

    //==========================================================================
    /** Lo que se escuchó mientras "APRENDER" estaba encendido -> nota y umbral. */
    class Learner
    {
    public:
        struct Result { bool ok = false; float noteHz = 0, thresholdDb = 0; int hits = 0; };

        void prepare (double sampleRate)
        {
            factor = std::max (1, (int) std::floor (sampleRate / 2000.0));
            rate = sampleRate / factor;
            lp[0].set (false, 420, 0.5412, sampleRate); lp[1].set (false, 420, 1.3066, sampleRate);
            data.assign ((size_t) (rate * 60 * 12), 0.0f);
            clear();
        }
        void clear()             { size.store (0); phase = 0; for (auto& b : lp) b.reset(); }
        double seconds() const   { return size.load() / rate; }

        void push (float x)      // hilo de audio: no pide memoria
        {
            const double y = lp[1].tick (lp[0].tick (std::isfinite (x) ? x : 0.0f));
            if (++phase < factor) return;
            phase = 0;
            const auto n = size.load (std::memory_order_relaxed);
            if (n < (int) data.size()) { data[(size_t) n] = (float) y; size.store (n + 1, std::memory_order_release); }
        }

        Result analyse() const
        {
            Result r;
            const int n = size.load (std::memory_order_acquire);
            if (n < rate * 1.5) return r;

            const auto energy = envelope (data, n, 0.030);
            auto pk = peaks (energy, 0.12);
            if (pk.empty()) return r;
            std::sort (pk.begin(), pk.end(), [&] (int a, int b) { return energy[(size_t) a] > energy[(size_t) b]; });

            // La nota: lo que queda sonando después de los golpes más fuertes.
            std::vector<double> spec (201, 0.0);
            const int win = (int) (rate * 0.25), skip = (int) (rate * 0.03);
            int used = 0;
            for (size_t i = 0; i < pk.size() && used < 6; ++i)
            {
                const int s = pk[i] * step() + skip;
                if (s + win >= n) continue;
                ++used;
                for (int hz = 45; hz <= 200; ++hz)
                {
                    double re = 0, im = 0;
                    for (int k = 0; k < win; ++k)
                    {
                        const double w = 0.5 - 0.5 * std::cos (6.283185307 * k / win), ph = 6.283185307 * hz * k / rate;
                        re += w * data[(size_t) (s + k)] * std::cos (ph);
                        im += w * data[(size_t) (s + k)] * std::sin (ph);
                    }
                    spec[(size_t) hz] += std::sqrt (re * re + im * im);
                }
            }
            if (used == 0) return r;
            const int best = (int) (std::max_element (spec.begin(), spec.end()) - spec.begin());

            // Los golpes y el bleed forman dos montones: el umbral va en el hueco.
            NoteFilter f;
            f.set (best, rate);
            std::vector<float> y ((size_t) n);
            for (int i = 0; i < n; ++i) y[(size_t) i] = (float) f.tick (data[(size_t) i]);
            const auto env = envelope (y, n, 0.030);
            const auto np = peaks (env, 0.06);
            std::vector<float> v;
            for (auto p : np) if (env[(size_t) p] > -85.0f) v.push_back (env[(size_t) p]);
            if (v.size() < 2) return r;
            std::sort (v.begin(), v.end());

            const float top = v.back(), mid = v[v.size() / 2];
            if (top < -55.0f) return r;

            float thr = top - 18.0f;
            if (top - mid > 12.0f)
            {
                float gap = 4.0f;
                thr = std::max (mid + 10.0f, top - 24.0f);
                for (size_t i = 1; i < v.size(); ++i)
                    if (v[i - 1] > mid + 4.0f && v[i] < top - 1.0f && v[i] - v[i - 1] > gap)
                    { gap = v[i] - v[i - 1]; thr = (v[i] + v[i - 1]) * 0.5f; }
                // un hueco grande justo encima del bleed también vale
                for (size_t i = 1; i < v.size(); ++i)
                    if (v[i - 1] >= mid && v[i] - v[i - 1] > std::max (gap, 8.0f))
                    { gap = v[i] - v[i - 1]; thr = (v[i] + v[i - 1]) * 0.5f; }
            }
            thr = std::max (thr, top - 14.0f);   // más abajo ya es resonancia por simpatía: eso lo resuelven los golpes suaves
            r.ok = true;
            r.noteHz = (float) best;
            r.thresholdDb = std::min (-12.0f, std::max (-60.0f, thr));
            for (auto x : v) r.hits += x > r.thresholdDb ? 1 : 0;
            return r;
        }

    private:
        int step() const { return std::max (1, (int) (rate * 0.005)); }

        std::vector<float> envelope (const std::vector<float>& x, int n, double secs) const
        {
            const int w = (int) (rate * secs), st = step();
            std::vector<double> c ((size_t) n + 1, 0.0);
            for (int i = 0; i < n; ++i) c[(size_t) i + 1] = c[(size_t) i] + (double) x[(size_t) i] * x[(size_t) i];
            std::vector<float> e;
            e.reserve ((size_t) (n / st + 1));
            for (int i = 0; i < n; i += st)
            {
                const int a = std::max (0, i - w / 2), b = std::min (n, i + w / 2);
                e.push_back (powDb ((c[(size_t) b] - c[(size_t) a]) / w));
            }
            return e;
        }
        std::vector<int> peaks (const std::vector<float>& e, double secs) const
        {
            const int d = std::max (1, (int) (secs * rate / step()));
            std::vector<int> p;
            for (int i = 1; i + 1 < (int) e.size(); ++i)
            {
                bool top = e[(size_t) i] > -90.0f;
                for (int k = std::max (0, i - d); top && k <= std::min ((int) e.size() - 1, i + d); ++k)
                    top = k == i || e[(size_t) k] < e[(size_t) i] || (e[(size_t) k] == e[(size_t) i] && k > i);
                if (top) p.push_back (i);
            }
            return p;
        }

        double rate = 2000;
        int factor = 24, phase = 0;
        std::array<Biquad, 2> lp;
        std::vector<float> data;
        std::atomic<int> size { 0 };
    };
}
