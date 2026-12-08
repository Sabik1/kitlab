#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
const char* kParamIds[] = { "trimStart", "trimEnd", "pitch", "gain", "fadeIn", "fadeOut",
                            "lowCut", "highCut", "drive", "reverse", "normalize", "keytrack" };
}

juce::AudioProcessorValueTreeState::ParameterLayout KitLabProcessor::createLayout()
{
    using namespace juce;
    using F = AudioParameterFloat;
    using B = AudioParameterBool;
    using A = AudioParameterFloatAttributes;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    p.push_back (std::make_unique<F> (ParameterID { "trimStart", 1 }, "Trim Start", NormalisableRange<float> (0.0f, 1.0f, 0.0001f), 0.0f));
    p.push_back (std::make_unique<F> (ParameterID { "trimEnd",   1 }, "Trim End",   NormalisableRange<float> (0.0f, 1.0f, 0.0001f), 1.0f));
    p.push_back (std::make_unique<F> (ParameterID { "pitch",     1 }, "Pitch",      NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, A().withLabel ("st")));
    p.push_back (std::make_unique<F> (ParameterID { "gain",      1 }, "Gain",       NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, A().withLabel ("dB")));
    p.push_back (std::make_unique<F> (ParameterID { "fadeIn",    1 }, "Fade In",    NormalisableRange<float> (0.0f, 500.0f, 0.1f, 0.4f), 0.0f, A().withLabel ("ms")));
    p.push_back (std::make_unique<F> (ParameterID { "fadeOut",   1 }, "Fade Out",   NormalisableRange<float> (0.0f, 3000.0f, 1.0f, 0.4f), 0.0f, A().withLabel ("ms")));
    p.push_back (std::make_unique<F> (ParameterID { "lowCut",    1 }, "Low Cut",    NormalisableRange<float> (20.0f, 2000.0f, 1.0f, 0.35f), 20.0f, A().withLabel ("Hz")));
    p.push_back (std::make_unique<F> (ParameterID { "highCut",   1 }, "High Cut",   NormalisableRange<float> (1000.0f, 20000.0f, 1.0f, 0.35f), 20000.0f, A().withLabel ("Hz")));
    p.push_back (std::make_unique<F> (ParameterID { "drive",     1 }, "Drive",      NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, A().withLabel ("%")));
    p.push_back (std::make_unique<B> (ParameterID { "reverse",   1 }, "Reverse",   false));
    p.push_back (std::make_unique<B> (ParameterID { "normalize", 1 }, "Normalize", false));
    p.push_back (std::make_unique<B> (ParameterID { "keytrack",  1 }, "Keytrack",  false));
    return { p.begin(), p.end() };
}

KitLabProcessor::KitLabProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "KitLabState", createLayout())
{
    formatManager.registerBasicFormats();
    for (auto* id : kParamIds) apvts.addParameterListener (id, this);
    startTimerHz (30);
}

KitLabProcessor::~KitLabProcessor()
{
    stopTimer();
    for (auto* id : kParamIds) apvts.removeParameterListener (id, this);
}

void KitLabProcessor::prepareToPlay (double sr, int) { hostRate = sr; }

bool KitLabProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

// ------------------------------------------------------------------ audio
void KitLabProcessor::startVoice (int note, float vel, bool keytrack)
{
    std::shared_ptr<const PreviewData> d;
    {
        juce::SpinLock::ScopedTryLockType l (previewLock);
        if (l.isLocked()) d = preview;
    }
    if (d == nullptr || d->buf.getNumSamples() < 2) return;
    voice.data = d;
    voice.pos = 0.0;
    const double ratio = keytrack ? std::pow (2.0, (note - 60) / 12.0) : 1.0;
    voice.step = d->rate / hostRate * ratio;
    voice.gain = vel;
    voice.active = true;
}

void KitLabProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    const bool keytrack = apvts.getRawParameterValue ("keytrack")->load() > 0.5f;
    const int numSamples = buffer.getNumSamples();

    if (previewRequested.exchange (false)) startVoice (60, 1.0f, false);

    auto renderVoice = [&] (int from, int to)
    {
        if (! voice.active || voice.data == nullptr) return;
        const auto& b = voice.data->buf;
        const int len = b.getNumSamples(), nc = b.getNumChannels();
        auto* L = buffer.getWritePointer (0);
        auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
        for (int i = from; i < to; ++i)
        {
            const int i0 = (int) voice.pos;
            if (i0 >= len - 1) { voice.active = false; return; }
            const float f = (float) (voice.pos - i0);
            const float l = b.getSample (0, i0) * (1.0f - f) + b.getSample (0, i0 + 1) * f;
            const float r = nc > 1 ? b.getSample (1, i0) * (1.0f - f) + b.getSample (1, i0 + 1) * f : l;
            L[i] += l * voice.gain;
            if (R != nullptr) R[i] += r * voice.gain;
            voice.pos += voice.step;
        }
    };

    int pos = 0;
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        const int t = juce::jlimit (pos, numSamples, meta.samplePosition);
        renderVoice (pos, t);
        pos = t;
        if (msg.isNoteOn())
            startVoice (msg.getNoteNumber(), msg.getFloatVelocity(), keytrack);
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            voice.active = false;
    }
    renderVoice (pos, numSamples);
}

// ----------------------------------------------------------- sample logic
SampleRender::Params KitLabProcessor::currentParams() const
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    SampleRender::Params p;
    p.trimStart = get ("trimStart");
    p.trimEnd = get ("trimEnd");
    p.pitch = get ("pitch");
    p.gainDb = get ("gain");
    p.fadeInMs = get ("fadeIn");
    p.fadeOutMs = get ("fadeOut");
    p.lowCut = get ("lowCut");
    p.highCut = get ("highCut");
    p.drive = get ("drive");
    p.reverse = get ("reverse") > 0.5f;
    p.normalize = get ("normalize") > 0.5f;
    return p;
}

bool KitLabProcessor::loadSample (const juce::File& f, bool resetTrim)
{
    juce::AudioBuffer<float> tmp;
    double rate = 44100.0;
    if (! SampleRender::readAudioFile (formatManager, f, tmp, rate)) return false;

    sourceBuffer = std::move (tmp);
    sourceRate = rate;
    sourceFile = f;
    apvts.state.setProperty ("samplePath", f.getFullPathName(), nullptr);

    if (resetTrim)
    {
        for (auto* id : { "trimStart", "trimEnd" })
            if (auto* prm = apvts.getParameter (id))
                prm->setValueNotifyingHost (prm->getDefaultValue());
    }
    rerender();
    ++sourceVersion;
    return true;
}

void KitLabProcessor::rerender()
{
    if (! hasSample()) return;
    auto d = std::make_shared<PreviewData>();
    d->buf = SampleRender::render (sourceBuffer, sourceRate, currentParams());
    d->rate = sourceRate;
    {
        juce::SpinLock::ScopedLockType l (previewLock);
        preview = d;
    }
    ++previewVersion;
}

std::shared_ptr<const PreviewData> KitLabProcessor::getPreview() const
{
    juce::SpinLock::ScopedLockType l (previewLock);
    return preview;
}

void KitLabProcessor::triggerPreview()
{
    previewAfterRender = true;
    needsRender = true;
}

void KitLabProcessor::timerCallback()
{
    if (needsRender.exchange (false)) rerender();
    if (previewAfterRender.exchange (false)) previewRequested = true;
}

// ----------------------------------------------------------------- export
juce::String KitLabProcessor::getExportName() const
{
    auto n = apvts.state.getProperty ("exportName").toString();
    return n.isEmpty() ? juce::String ("my_sound") : n;
}
void KitLabProcessor::setExportName (const juce::String& n) { apvts.state.setProperty ("exportName", n, nullptr); }

juce::File KitLabProcessor::getExportDir() const
{
    juce::File d (apvts.state.getProperty ("exportDir").toString());
    if (d.getFullPathName().isEmpty())
        d = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("KitLab");
    return d;
}
void KitLabProcessor::setExportDir (const juce::File& d) { apvts.state.setProperty ("exportDir", d.getFullPathName(), nullptr); }

juce::File KitLabProcessor::exportCurrent (const juce::File& dir, const juce::String& name, int bits)
{
    if (! hasSample()) return {};
    auto out = SampleRender::render (sourceBuffer, sourceRate, currentParams());
    auto file = SampleRender::uniqueFile (dir, SampleRender::sanitiseName (name));
    return SampleRender::writeCleanWav (out, sourceRate, file, bits) ? file : juce::File();
}

int KitLabProcessor::exportBatch (const juce::Array<juce::File>& files, const juce::File& dir, const juce::String& prefix, int bits)
{
    int done = 0;
    const auto base = SampleRender::sanitiseName (prefix);
    for (const auto& f : files)
    {
        juce::AudioBuffer<float> src;
        double rate = 44100.0;
        if (! SampleRender::readAudioFile (formatManager, f, src, rate)) continue;
        auto out = SampleRender::render (src, rate, currentParams());
        auto file = SampleRender::uniqueFile (dir, base + "_" + juce::String (done + 1).paddedLeft ('0', 2));
        if (SampleRender::writeCleanWav (out, rate, file, bits)) ++done;
    }
    return done;
}

// ------------------------------------------------------------------ state
void KitLabProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void KitLabProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            juce::File f (apvts.state.getProperty ("samplePath").toString());
            if (f.existsAsFile()) loadSample (f, false);
            needsRender = true;
        }
}

juce::AudioProcessorEditor* KitLabProcessor::createEditor() { return new KitLabEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KitLabProcessor(); }
