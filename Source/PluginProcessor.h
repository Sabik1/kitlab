#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "SampleRender.h"

struct PreviewData
{
    juce::AudioBuffer<float> buf;
    double rate = 44100.0;
};

class KitLabProcessor : public juce::AudioProcessor,
                        private juce::Timer,
                        private juce::AudioProcessorValueTreeState::Listener
{
public:
    KitLabProcessor();
    ~KitLabProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "KitLab"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- message-thread API ----
    bool loadSample (const juce::File& f, bool resetTrim = true);
    bool hasSample() const { return sourceBuffer.getNumSamples() > 1; }
    const juce::AudioBuffer<float>& getSourceBuffer() const { return sourceBuffer; }
    double getSourceRate() const { return sourceRate; }
    juce::String getSampleName() const { return sourceFile.getFileName(); }
    std::shared_ptr<const PreviewData> getPreview() const;

    void triggerPreview();

    juce::String getExportName() const;
    void setExportName (const juce::String&);
    juce::File getExportDir() const;
    void setExportDir (const juce::File&);

    juce::File exportCurrent (const juce::File& dir, const juce::String& name, int bits);
    int exportBatch (const juce::Array<juce::File>& files, const juce::File& dir, const juce::String& prefix, int bits);

    SampleRender::Params currentParams() const;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<int> sourceVersion { 0 }, previewVersion { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String&, float) override { needsRender = true; }
    void timerCallback() override;
    void rerender();
    void startVoice (int note, float velocity, bool keytrack);

    juce::AudioFormatManager formatManager;
    juce::AudioBuffer<float> sourceBuffer;
    double sourceRate = 44100.0;
    juce::File sourceFile;

    mutable juce::SpinLock previewLock;
    std::shared_ptr<const PreviewData> preview;

    std::atomic<bool> needsRender { false }, previewAfterRender { false }, previewRequested { false };

    struct Voice
    {
        std::shared_ptr<const PreviewData> data;
        double pos = 0.0, step = 1.0;
        float gain = 1.0f;
        bool active = false;
    } voice;
    double hostRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KitLabProcessor)
};
