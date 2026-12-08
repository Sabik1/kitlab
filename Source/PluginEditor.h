#pragma once
#include "PluginProcessor.h"

namespace kl
{
const juce::Colour bg      { 0xff0c0c0f };
const juce::Colour panel   { 0xff15151a };
const juce::Colour accent  { 0xffe5173f };
const juce::Colour dim     { 0xff8a8a96 };
}

class KitLabLookAndFeel : public juce::LookAndFeel_V4
{
public:
    KitLabLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
};

class WaveformView : public juce::Component
{
public:
    explicit WaveformView (bool editableTrim, juce::String emptyText) : editable (editableTrim), empty (std::move (emptyText)) {}
    // phase: 0 = begin, 1 = move, 2 = end
    std::function<void (bool isStart, float value, int phase)> onTrim;
    void setPeaksFrom (const juce::AudioBuffer<float>* buf);
    void setTrim (float s, float e);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    bool editable;
    juce::String empty;
    std::vector<float> peaks;
    float start = 0.0f, end = 1.0f;
    int dragging = 0; // 0 none, 1 start, 2 end
};

class KitLabEditor : public juce::AudioProcessorEditor,
                     public juce::FileDragAndDropTarget,
                     private juce::Timer
{
public:
    explicit KitLabEditor (KitLabProcessor&);
    ~KitLabEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    void timerCallback() override;
    void updateInfo();
    void chooseSample();
    void chooseFolder();
    void chooseBatch();
    void doExport();
    int bits() const { return bitBox.getSelectedId(); }

    KitLabProcessor& proc;
    KitLabLookAndFeel laf;

    WaveformView srcView { true, "Drop a sample here  (wav / aiff / flac / mp3)" };
    WaveformView resView { false, "" };
    juce::Label srcLabel, resLabel, infoLabel, folderLabel, statusLabel, nameCaption;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    std::array<Knob, 7> knobs;

    juce::ToggleButton reverseBtn { "Reverse" }, normalizeBtn { "Normalize" }, keytrackBtn { "Keytrack" }, autoBtn { "Auto-play" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> revAtt, normAtt, keyAtt;

    juce::TextButton loadBtn { "Load sample" }, playBtn { "Play" }, exportBtn { "EXPORT WAV" },
                     batchBtn { "Batch export" }, folderBtn { "Folder..." }, openBtn { "Open folder" };
    juce::TextEditor nameEditor;
    juce::ComboBox bitBox;

    std::unique_ptr<juce::FileChooser> chooser;
    int lastSource = -1, lastPreview = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KitLabEditor)
};
