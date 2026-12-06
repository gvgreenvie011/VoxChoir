#pragma once
#include "PluginProcessor.h"

// Interface simples: painel de diagnostico + controles
class VoxChoirEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VoxChoirEditor (VoxChoirProcessor& p)
        : juce::AudioProcessorEditor (&p), proc (p)
    {
        addAndMakeVisible (status);
        status.setJustificationType (juce::Justification::centredLeft);
        status.setFont (juce::Font (juce::FontOptions (15.0f)));
        status.setColour (juce::Label::backgroundColourId, juce::Colour (0xff1b2a3a));
        status.setColour (juce::Label::textColourId, juce::Colours::white);

        addCombo (keyBox, keyLabel, "key", "Tonalidade");
        addCombo (scaleBox, scaleLabel, "scale", "Escala");

        addSlider (dry, "dry", "Voz original (dB)");
        addSlider (wet, "wet", "Coral geral (dB)");
        addSlider (hum, "humanize", "Humanizacao");
        addSlider (wid, "width", "Abertura estereo");

        for (int v = 0; v < VoxChoirProcessor::numVoices; ++v)
        {
            const juce::String id = "v" + juce::String (v + 1) + "_";
            const juce::String nm = "Voz " + juce::String (v + 1);
            addCombo (vInterval[v], vLabel[v], id + "interval", nm);
            addSlider (vLevel[v], id + "level", "Volume (dB)");
            addSlider (vPan[v], id + "pan", "Pan");
        }

        setSize (640, 80 + 40 + 4 * 30 + 6 * 36 + 20);
        startTimerHz (10);
        timerCallback();
    }

    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff12161c)); }

    void resized() override
    {
        auto area = getLocalBounds().reduced (10);
        status.setBounds (area.removeFromTop (70));
        area.removeFromTop (8);

        auto row = area.removeFromTop (30);
        keyLabel.setBounds (row.removeFromLeft (90));
        keyBox.setBounds (row.removeFromLeft (110));
        row.removeFromLeft (20);
        scaleLabel.setBounds (row.removeFromLeft (60));
        scaleBox.setBounds (row.removeFromLeft (170));
        area.removeFromTop (6);

        layoutSlider (area.removeFromTop (28), dryLabel, dry);
        layoutSlider (area.removeFromTop (28), wetLabel, wet);
        layoutSlider (area.removeFromTop (28), humLabel, hum);
        layoutSlider (area.removeFromTop (28), widLabel, wid);
        area.removeFromTop (8);

        for (int v = 0; v < VoxChoirProcessor::numVoices; ++v)
        {
            auto r = area.removeFromTop (36);
            vLabel[v].setBounds (r.removeFromLeft (60));
            vInterval[v].setBounds (r.removeFromLeft (110).reduced (0, 4));
            r.removeFromLeft (10);
            vLevel[v].setBounds (r.removeFromLeft (200));
            r.removeFromLeft (10);
            vPan[v].setBounds (r);
        }
    }

private:
    static juce::String noteName (int midi)
    {
        static const char* n[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
        return juce::String (n[((midi % 12) + 12) % 12]) + juce::String (midi / 12 - 1);
    }

    void timerCallback() override
    {
        const float level = proc.dbgLevelDb.load();
        juce::String line1 = "Nivel de entrada: " + juce::String (level, 1) + " dB";
        juce::String line2;

        if (level < -70.0f)
            line2 = "SEM SINAL chegando no plugin (confira se ele esta no efeito da faixa de voz).";
        else if (proc.dbgVoiced.load() == 0)
            line2 = "Sinal chegando, mas nenhuma nota clara detectada (voz muito baixa, com ruido, eco ou varios sons juntos).";
        else
        {
            const float f = proc.dbgFreq.load();
            const int note = proc.dbgNote.load();
            line2 = "Voz detectada: " + juce::String (f, 1) + " Hz";
            if (note >= 0) line2 += "   |   Nota da escala: " + noteName (note);
        }
        status.setText (line1 + "\n" + line2, juce::dontSendNotification);
    }

    void addCombo (juce::ComboBox& box, juce::Label& label, const juce::String& id, const juce::String& text)
    {
        label.setText (text, juce::dontSendNotification);
        label.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
        addAndMakeVisible (label);
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
            box.addItemList (p->choices, 1);
        addAndMakeVisible (box);
        comboAtt.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, box));
    }

    void addSlider (juce::Slider& s, const juce::String& id, const juce::String& text)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 20);
        addAndMakeVisible (s);
        sliderAtt.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, s));

        juce::Label* lab = nullptr;
        if (id == "dry") lab = &dryLabel;
        else if (id == "wet") lab = &wetLabel;
        else if (id == "humanize") lab = &humLabel;
        else if (id == "width") lab = &widLabel;
        if (lab != nullptr)
        {
            lab->setText (text, juce::dontSendNotification);
            lab->setColour (juce::Label::textColourId, juce::Colours::lightgrey);
            addAndMakeVisible (*lab);
        }
    }

    static void layoutSlider (juce::Rectangle<int> r, juce::Label& label, juce::Slider& s)
    {
        label.setBounds (r.removeFromLeft (160));
        s.setBounds (r);
    }

    VoxChoirProcessor& proc;
    juce::Label status;
    juce::ComboBox keyBox, scaleBox, vInterval[VoxChoirProcessor::numVoices];
    juce::Label keyLabel, scaleLabel, dryLabel, wetLabel, humLabel, widLabel, vLabel[VoxChoirProcessor::numVoices];
    juce::Slider dry, wet, hum, wid, vLevel[VoxChoirProcessor::numVoices], vPan[VoxChoirProcessor::numVoices];
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAtt;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxChoirEditor)
};
