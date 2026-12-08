#include "PluginEditor.h"

// ============================================================ look & feel
KitLabLookAndFeel::KitLabLookAndFeel()
{
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff23232b));
    setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    setColour (juce::ToggleButton::textColourId, juce::Colours::white);
    setColour (juce::ToggleButton::tickColourId, kl::accent);
    setColour (juce::ToggleButton::tickDisabledColourId, kl::dim);
    setColour (juce::Label::textColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TextEditor::backgroundColourId, kl::panel);
    setColour (juce::TextEditor::textColourId, juce::Colours::white);
    setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff2a2a31));
    setColour (juce::TextEditor::focusedOutlineColourId, kl::accent);
    setColour (juce::ComboBox::backgroundColourId, kl::panel);
    setColour (juce::ComboBox::textColourId, juce::Colours::white);
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff2a2a31));
    setColour (juce::PopupMenu::backgroundColourId, kl::panel);
}

void KitLabLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                          float a0, float a1, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (10.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float ang = a0 + pos * (a1 - a0);

    juce::Path track, val;
    track.addCentredArc (c.x, c.y, r, r, 0.0f, a0, a1, true);
    val.addCentredArc (c.x, c.y, r, r, 0.0f, a0, ang, true);
    g.setColour (juce::Colour (0xff2a2a31));
    g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (kl::accent);
    g.strokePath (val, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (juce::Colour (0xff1b1b21));
    g.fillEllipse (juce::Rectangle<float> (r * 1.45f, r * 1.45f).withCentre (c));

    juce::Path tick;
    tick.addRoundedRectangle (-1.5f, -r * 0.72f, 3.0f, r * 0.34f, 1.5f);
    tick.applyTransform (juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    g.setColour (juce::Colours::white);
    g.fillPath (tick);
}

// ============================================================ waveform
void WaveformView::setPeaksFrom (const juce::AudioBuffer<float>* buf)
{
    peaks.clear();
    if (buf != nullptr && buf->getNumSamples() > 1)
    {
        const int bins = 1024, n = buf->getNumSamples();
        peaks.assign ((size_t) bins, 0.0f);
        for (int ch = 0; ch < buf->getNumChannels(); ++ch)
        {
            auto* d = buf->getReadPointer (ch);
            for (int i = 0; i < n; ++i)
            {
                auto& pk = peaks[(size_t) ((juce::int64) i * bins / n)];
                pk = juce::jmax (pk, std::abs (d[i]));
            }
        }
    }
    repaint();
}

void WaveformView::setTrim (float s, float e)
{
    if (s != start || e != end) { start = s; end = e; repaint(); }
}

void WaveformView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (kl::panel);
    g.fillRoundedRectangle (b, 6.0f);

    if (peaks.empty())
    {
        g.setColour (kl::dim);
        g.setFont (15.0f);
        g.drawText (empty, getLocalBounds(), juce::Justification::centred);
        return;
    }

    const float w = b.getWidth(), mid = b.getCentreY(), hh = b.getHeight() * 0.46f;
    const int bins = (int) peaks.size();
    for (int x = 0; x < (int) w; ++x)
    {
        const float pk = peaks[(size_t) juce::jlimit (0, bins - 1, (int) (x / w * bins))];
        const float t = x / w;
        const bool inside = ! editable || (t >= start && t <= end);
        g.setColour (inside ? kl::accent : juce::Colour (0xff4a4a55));
        const float hgt = juce::jmax (1.0f, 2.0f * pk * hh);
        g.fillRect ((float) x, mid - hgt * 0.5f, 1.0f, hgt);
    }

    if (editable)
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRect (0.0f, 0.0f, start * w, b.getHeight());
        g.fillRect (end * w, 0.0f, w - end * w, b.getHeight());
        g.setColour (juce::Colours::white);
        for (float t : { start, end })
        {
            g.fillRect (t * w - 1.0f, 0.0f, 2.0f, b.getHeight());
            g.fillRoundedRectangle (t * w - 5.0f, 0.0f, 10.0f, 16.0f, 3.0f);
        }
    }
}

void WaveformView::mouseDown (const juce::MouseEvent& e)
{
    dragging = 0;
    if (! editable || peaks.empty()) return;
    const float w = (float) getWidth();
    const float ds = std::abs (e.position.x - start * w), de = std::abs (e.position.x - end * w);
    if (juce::jmin (ds, de) > 14.0f) return;
    dragging = ds <= de ? 1 : 2;
    if (onTrim) onTrim (dragging == 1, dragging == 1 ? start : end, 0);
}

void WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging == 0) return;
    float v = juce::jlimit (0.0f, 1.0f, e.position.x / (float) getWidth());
    if (dragging == 1) { v = juce::jmin (v, end - 0.005f);   setTrim (v, end); }
    else               { v = juce::jmax (v, start + 0.005f); setTrim (start, v); }
    if (onTrim) onTrim (dragging == 1, v, 1);
}

void WaveformView::mouseUp (const juce::MouseEvent&)
{
    if (dragging == 0) return;
    if (onTrim) onTrim (dragging == 1, dragging == 1 ? start : end, 2);
    dragging = 0;
}

// ============================================================ editor
KitLabEditor::KitLabEditor (KitLabProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    setSize (800, 590);

    addAndMakeVisible (srcView);
    addAndMakeVisible (resView);

    for (auto* l : { &srcLabel, &resLabel })
    {
        l->setColour (juce::Label::textColourId, kl::dim);
        l->setFont (juce::FontOptions (12.0f));
        addAndMakeVisible (*l);
    }
    srcLabel.setText ("SOURCE  (drag the handles to trim)", juce::dontSendNotification);
    resLabel.setText ("RESULT  (this is exactly what gets exported)", juce::dontSendNotification);

    infoLabel.setColour (juce::Label::textColourId, kl::dim);
    infoLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (infoLabel);

    srcView.onTrim = [this] (bool isStart, float v, int phase)
    {
        if (auto* prm = proc.apvts.getParameter (isStart ? "trimStart" : "trimEnd"))
        {
            if (phase == 0) prm->beginChangeGesture();
            if (phase <= 1) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
            if (phase == 2) { prm->endChangeGesture(); if (autoBtn.getToggleState()) proc.triggerPreview(); }
        }
    };

    struct K { const char* id; const char* name; };
    const K defs[7] = { { "pitch", "PITCH" }, { "gain", "GAIN" }, { "fadeIn", "FADE IN" }, { "fadeOut", "FADE OUT" },
                        { "lowCut", "LOW CUT" }, { "highCut", "HIGH CUT" }, { "drive", "DRIVE" } };
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 18);
        k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        k.slider.onDragEnd = [this] { if (autoBtn.getToggleState()) proc.triggerPreview(); };
        k.label.setText (defs[i].name, juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.label.setColour (juce::Label::textColourId, kl::dim);
        k.label.setFont (juce::FontOptions (12.0f));
        addAndMakeVisible (k.slider);
        addAndMakeVisible (k.label);
        k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, defs[i].id, k.slider);
    }

    for (auto* b : { &reverseBtn, &normalizeBtn, &keytrackBtn, &autoBtn }) addAndMakeVisible (*b);
    autoBtn.setToggleState (true, juce::dontSendNotification);
    revAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "reverse", reverseBtn);
    normAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "normalize", normalizeBtn);
    keyAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "keytrack", keytrackBtn);
    reverseBtn.onClick   = [this] { if (autoBtn.getToggleState()) proc.triggerPreview(); };
    normalizeBtn.onClick = [this] { if (autoBtn.getToggleState()) proc.triggerPreview(); };

    for (auto* b : { &loadBtn, &playBtn, &exportBtn, &batchBtn, &folderBtn, &openBtn }) addAndMakeVisible (*b);
    exportBtn.setColour (juce::TextButton::buttonColourId, kl::accent);
    loadBtn.onClick   = [this] { chooseSample(); };
    playBtn.onClick   = [this] { proc.triggerPreview(); };
    exportBtn.onClick = [this] { doExport(); };
    batchBtn.onClick  = [this] { chooseBatch(); };
    folderBtn.onClick = [this] { chooseFolder(); };
    openBtn.onClick   = [this] { auto d = proc.getExportDir(); d.createDirectory(); d.revealToUser(); };

    nameCaption.setText ("NEW NAME", juce::dontSendNotification);
    nameCaption.setColour (juce::Label::textColourId, kl::dim);
    nameCaption.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (nameCaption);

    nameEditor.setText (proc.getExportName(), false);
    nameEditor.setFont (juce::FontOptions (18.0f));
    nameEditor.setJustification (juce::Justification::centredLeft);
    nameEditor.onTextChange = [this] { proc.setExportName (nameEditor.getText()); };
    nameEditor.onReturnKey  = [this] { doExport(); };
    addAndMakeVisible (nameEditor);

    bitBox.addItem ("24-bit WAV", 24);
    bitBox.addItem ("16-bit WAV", 16);
    bitBox.setSelectedId (24, juce::dontSendNotification);
    addAndMakeVisible (bitBox);

    folderLabel.setColour (juce::Label::textColourId, kl::dim);
    folderLabel.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (folderLabel);
    statusLabel.setFont (juce::FontOptions (14.0f));
    statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xff6ee7a0));
    addAndMakeVisible (statusLabel);

    startTimerHz (30);
    timerCallback();
}

KitLabEditor::~KitLabEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void KitLabEditor::paint (juce::Graphics& g)
{
    g.fillAll (kl::bg);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawText ("KIT", 20, 12, 60, 34, juce::Justification::centredLeft);
    g.setColour (kl::accent);
    g.drawText ("LAB", 62, 12, 70, 34, juce::Justification::centredLeft);
}

void KitLabEditor::resized()
{
    auto r = getLocalBounds().reduced (20);
    auto top = r.removeFromTop (38);
    top.removeFromLeft (120);
    loadBtn.setBounds (top.removeFromRight (120));
    top.removeFromRight (10);
    playBtn.setBounds (top.removeFromRight (70));
    infoLabel.setBounds (top);
    r.removeFromTop (6);

    srcLabel.setBounds (r.removeFromTop (16));
    srcView.setBounds (r.removeFromTop (130));
    r.removeFromTop (6);
    resLabel.setBounds (r.removeFromTop (16));
    resView.setBounds (r.removeFromTop (70));
    r.removeFromTop (8);

    auto krow = r.removeFromTop (120);
    const int kw = krow.getWidth() / 7;
    for (auto& k : knobs)
    {
        auto col = krow.removeFromLeft (kw);
        k.label.setBounds (col.removeFromTop (16));
        k.slider.setBounds (col);
    }
    r.removeFromTop (4);

    auto trow = r.removeFromTop (28);
    const int tw = trow.getWidth() / 4;
    reverseBtn.setBounds (trow.removeFromLeft (tw));
    normalizeBtn.setBounds (trow.removeFromLeft (tw));
    keytrackBtn.setBounds (trow.removeFromLeft (tw));
    autoBtn.setBounds (trow);
    r.removeFromTop (10);

    nameCaption.setBounds (r.removeFromTop (16));
    auto nrow = r.removeFromTop (40);
    exportBtn.setBounds (nrow.removeFromRight (150));
    nrow.removeFromRight (8);
    bitBox.setBounds (nrow.removeFromRight (120));
    nrow.removeFromRight (8);
    nameEditor.setBounds (nrow);
    r.removeFromTop (8);

    auto frow = r.removeFromTop (28);
    openBtn.setBounds (frow.removeFromRight (110));
    frow.removeFromRight (6);
    batchBtn.setBounds (frow.removeFromRight (120));
    frow.removeFromRight (6);
    folderBtn.setBounds (frow.removeFromRight (100));
    folderLabel.setBounds (frow);
    r.removeFromTop (4);
    statusLabel.setBounds (r.removeFromTop (22));
}

bool KitLabEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a")) return true;
    return false;
}

void KitLabEditor::filesDropped (const juce::StringArray& files, int, int)
{
    if (files.isEmpty()) return;
    if (proc.loadSample (juce::File (files[0])))
    {
        nameEditor.setText (juce::File (files[0]).getFileNameWithoutExtension() + "_mine", true);
        statusLabel.setText ("", juce::dontSendNotification);
        if (autoBtn.getToggleState()) proc.triggerPreview();
    }
    else
        statusLabel.setText ("Could not read that file.", juce::dontSendNotification);
}

void KitLabEditor::chooseSample()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a sample", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f != juce::File())
            filesDropped (juce::StringArray (f.getFullPathName()), 0, 0);
    });
}

void KitLabEditor::chooseFolder()
{
    chooser = std::make_unique<juce::FileChooser> ("Where to save your new WAV files", proc.getExportDir());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [this] (const juce::FileChooser& fc)
    {
        auto d = fc.getResult();
        if (d != juce::File()) { proc.setExportDir (d); updateInfo(); }
    });
}

void KitLabEditor::chooseBatch()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose samples (settings above are applied to all of them)", juce::File(),
                                                   "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::canSelectMultipleItems,
                          [this] (const juce::FileChooser& fc)
    {
        auto files = fc.getResults();
        if (files.isEmpty()) return;
        auto prefix = nameEditor.getText().isEmpty() ? juce::String ("kit") : nameEditor.getText();
        const int n = proc.exportBatch (files, proc.getExportDir(), prefix, bits());
        statusLabel.setText ("Batch: saved " + juce::String (n) + " of " + juce::String (files.size())
                                 + " files as " + SampleRender::sanitiseName (prefix) + "_01, _02 ...",
                             juce::dontSendNotification);
    });
}

void KitLabEditor::doExport()
{
    if (! proc.hasSample()) { statusLabel.setText ("Load a sample first.", juce::dontSendNotification); return; }
    auto f = proc.exportCurrent (proc.getExportDir(), nameEditor.getText(), bits());
    statusLabel.setText (f.existsAsFile() ? "Saved: " + f.getFileName() + "  (clean WAV, no tags)"
                                          : "Export failed - check the folder.",
                         juce::dontSendNotification);
}

void KitLabEditor::updateInfo()
{
    juce::String s;
    if (proc.hasSample())
    {
        const double len = proc.getSourceBuffer().getNumSamples() / proc.getSourceRate();
        s = proc.getSampleName() + "   |   " + juce::String (len, 2) + " s   |   "
            + juce::String (proc.getSourceRate() / 1000.0, 1) + " kHz";
    }
    infoLabel.setText (s, juce::dontSendNotification);
    folderLabel.setText ("Saves to: " + proc.getExportDir().getFullPathName(), juce::dontSendNotification);
}

void KitLabEditor::timerCallback()
{
    if (lastSource != proc.sourceVersion.load())
    {
        lastSource = proc.sourceVersion.load();
        srcView.setPeaksFrom (&proc.getSourceBuffer());
        updateInfo();
    }
    if (lastPreview != proc.previewVersion.load())
    {
        lastPreview = proc.previewVersion.load();
        if (auto pv = proc.getPreview())
        {
            resView.setPeaksFrom (&pv->buf);
            resLabel.setText ("RESULT  " + juce::String (pv->buf.getNumSamples() / pv->rate, 2)
                                  + " s   (this is exactly what gets exported)", juce::dontSendNotification);
        }
    }
    srcView.setTrim (proc.apvts.getRawParameterValue ("trimStart")->load(),
                     proc.apvts.getRawParameterValue ("trimEnd")->load());
}
