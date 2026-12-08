#pragma once
#include <juce_audio_formats/juce_audio_formats.h>

// Offline rendering + clean WAV writing. Used for BOTH preview and export,
// so what you hear in the plugin is exactly what gets saved.
namespace SampleRender
{
// Minimal RBJ biquad (Butterworth Q) - no juce_dsp dependency.
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    void set (bool highpass, double rate, double freq)
    {
        const double w = 2.0 * juce::MathConstants<double>::pi * freq / rate;
        const double cw = std::cos (w), alpha = std::sin (w) / (2.0 * 0.70710678);
        const double a0 = 1.0 + alpha;
        if (highpass) { b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = (1 + cw) / 2; }
        else          { b0 = (1 - cw) / 2; b1 =  (1 - cw); b2 = (1 - cw) / 2; }
        a1 = -2.0 * cw / a0; a2 = (1.0 - alpha) / a0;
        b0 /= a0; b1 /= a0; b2 /= a0;
    }
    float process (float xf)
    {
        const double x = xf;
        const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return (float) y;
    }
};

struct Params
{
    float trimStart = 0.0f, trimEnd = 1.0f;   // 0..1 of source length
    float pitch = 0.0f;                        // semitones
    float gainDb = 0.0f;
    float fadeInMs = 0.0f, fadeOutMs = 0.0f;
    float lowCut = 20.0f, highCut = 20000.0f;  // Hz
    float drive = 0.0f;                        // 0..100 %
    bool reverse = false, normalize = false;
};

inline juce::AudioBuffer<float> render (const juce::AudioBuffer<float>& src, double rate, const Params& p)
{
    const int total = src.getNumSamples();
    const int nch   = juce::jmin (2, src.getNumChannels());
    if (total < 2 || nch < 1) return {};

    const int s = juce::jlimit (0, total - 1, (int) std::floor ((double) p.trimStart * total));
    const int e = juce::jlimit (s + 1, total, (int) std::ceil  ((double) p.trimEnd   * total));
    const int len = e - s;
    if (len < 2) return {};

    // 1. trim (+ reverse)
    juce::AudioBuffer<float> a (nch, len);
    for (int ch = 0; ch < nch; ++ch)
    {
        auto* d = a.getWritePointer (ch);
        auto* r = src.getReadPointer (ch);
        for (int i = 0; i < len; ++i)
            d[i] = p.reverse ? r[e - 1 - i] : r[s + i];
    }

    // 2. pitch (resampling, like a sampler: changes length)
    juce::AudioBuffer<float> b;
    if (std::abs (p.pitch) < 1.0e-4f)
    {
        b = std::move (a);
    }
    else
    {
        const double ratio = std::pow (2.0, (double) p.pitch / 12.0);
        const int outLen = juce::jmax (2, (int) std::floor ((len - 1) / ratio) + 1);
        b.setSize (nch, outLen);
        for (int ch = 0; ch < nch; ++ch)
        {
            auto* in  = a.getReadPointer (ch);
            auto* out = b.getWritePointer (ch);
            auto at = [&] (int i) { return in[juce::jlimit (0, len - 1, i)]; };
            for (int n = 0; n < outLen; ++n)
            {
                const double x = n * ratio;
                const int i = (int) x;
                const float f = (float) (x - i);
                const float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
                const float c1 = 0.5f * (y2 - y0);
                const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
                const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
                out[n] = ((c3 * f + c2) * f + c1) * f + y1;
            }
        }
    }

    const int n = b.getNumSamples();

    // 3. filters (24 dB/oct each)
    const bool useHP = p.lowCut  > 21.0f;
    const bool useLP = p.highCut < 19900.0f;
    if (useHP || useLP)
    {
        const float hp = juce::jlimit (10.0f, (float) (rate * 0.45), p.lowCut);
        const float lp = juce::jlimit (10.0f, (float) (rate * 0.45), p.highCut);
        for (int ch = 0; ch < nch; ++ch)
        {
            Biquad h1, h2, l1, l2;
            if (useHP) { h1.set (true, rate, hp);  h2.set (true, rate, hp); }
            if (useLP) { l1.set (false, rate, lp); l2.set (false, rate, lp); }
            auto* d = b.getWritePointer (ch);
            for (int i = 0; i < n; ++i)
            {
                float x = d[i];
                if (useHP) x = h2.process (h1.process (x));
                if (useLP) x = l2.process (l1.process (x));
                d[i] = x;
            }
        }
    }

    // 4. saturation
    if (p.drive > 0.5f)
    {
        const float k = 1.0f + (p.drive / 100.0f) * 19.0f;
        const float norm = 1.0f / std::tanh (k);
        for (int ch = 0; ch < nch; ++ch)
        {
            auto* d = b.getWritePointer (ch);
            for (int i = 0; i < n; ++i)
                d[i] = std::tanh (k * d[i]) * norm;
        }
    }

    // 5. fades + 6. gain
    const int fi = juce::jlimit (0, n, (int) (p.fadeInMs  * rate / 1000.0));
    const int fo = juce::jlimit (0, n, (int) (p.fadeOutMs * rate / 1000.0));
    const float g = juce::Decibels::decibelsToGain (p.gainDb);
    for (int ch = 0; ch < nch; ++ch)
    {
        auto* d = b.getWritePointer (ch);
        for (int i = 0; i < n; ++i)
        {
            float f = g;
            if (i < fi) f *= 0.5f * (1.0f - std::cos (juce::MathConstants<float>::pi * (float) i / (float) fi));
            if (fo > 0 && i >= n - fo)
            {
                const float t = (float) (i - (n - fo)) / (float) fo;
                f *= 0.5f * (1.0f + std::cos (juce::MathConstants<float>::pi * t));
            }
            d[i] *= f;
        }
    }

    // 7. normalize to -0.3 dBFS
    if (p.normalize)
    {
        float peak = 0.0f;
        for (int ch = 0; ch < nch; ++ch) peak = juce::jmax (peak, b.getMagnitude (ch, 0, n));
        if (peak > 1.0e-6f) b.applyGain (0.9661f / peak);
    }

    // 8. safety clamp
    for (int ch = 0; ch < nch; ++ch)
    {
        auto* d = b.getWritePointer (ch);
        for (int i = 0; i < n; ++i) d[i] = juce::jlimit (-1.0f, 1.0f, d[i]);
    }
    return b;
}

inline juce::String sanitiseName (juce::String n)
{
    n = n.trim();
    for (auto c : juce::String ("\\/:*?\"<>|"))
        n = n.replaceCharacter (c, '_');
    while (n.startsWithChar ('.')) n = n.substring (1);
    if (n.endsWithIgnoreCase (".wav")) n = n.dropLastCharacters (4);
    return n.isEmpty() ? juce::String ("untitled") : n;
}

inline juce::File uniqueFile (const juce::File& dir, const juce::String& name)
{
    auto f = dir.getChildFile (name + ".wav");
    for (int i = 2; f.exists(); ++i)
        f = dir.getChildFile (name + "_" + juce::String (i) + ".wav");
    return f;
}

// Writes ONLY the audio: no author / album / cover / bext / LIST chunks.
inline bool writeCleanWav (const juce::AudioBuffer<float>& buf, double rate, const juce::File& file, int bits)
{
    if (buf.getNumSamples() < 1) return false;
    file.getParentDirectory().createDirectory();
    file.deleteFile();
    std::unique_ptr<juce::FileOutputStream> stream (file.createOutputStream());
    if (stream == nullptr || stream->failedToOpen()) return false;

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (stream.get(), rate,
                                                                     (unsigned int) buf.getNumChannels(),
                                                                     bits, juce::StringPairArray(), 0));
    if (w == nullptr) return false;
    stream.release();   // writer owns it now
    return w->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
}

inline bool readAudioFile (juce::AudioFormatManager& fm, const juce::File& f, juce::AudioBuffer<float>& out, double& rate)
{
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
    if (r == nullptr || r->lengthInSamples < 2) return false;
    const int len = (int) juce::jmin<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * 120.0));
    const int nch = juce::jmin (2, (int) r->numChannels);
    juce::AudioBuffer<float> tmp (nch, len);
    if (! r->read (&tmp, 0, len, 0, true, nch > 1)) return false;
    out = std::move (tmp);
    rate = r->sampleRate;
    return true;
}
} // namespace SampleRender
