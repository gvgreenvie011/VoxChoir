#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PitchDetector.h"
#include "PsolaVoice.h"

class VoxChoirProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numVoices = 6;

    VoxChoirProcessor();
    ~VoxChoirProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Vox Choir"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // diagnostico (lido pela interface)
    std::atomic<float> dbgLevelDb { -100.0f };
    std::atomic<float> dbgFreq { 0.0f };
    std::atomic<int>   dbgVoiced { 0 };
    std::atomic<int>   dbgNote { -1 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    void rebuildScale (int key, int scale);
    int  nearestScaleNote (float midi) const;
    int  stepInScale (int note, int steps) const;
    void analyse();

    // parametros
    std::atomic<float> *keyP = nullptr, *scaleP = nullptr, *dryP = nullptr, *wetP = nullptr,
                       *humanizeP = nullptr, *widthP = nullptr;
    std::atomic<float> *intervalP[numVoices] {}, *levelP[numVoices] {}, *panP[numVoices] {};

    // audio
    double fs = 44100.0;
    int maxPeriod = 640, latency = 1800, inMask = 0, hop = 256, hopCounter = 0;
    int64_t writePos = 0;
    std::vector<float> ringL, ringR, ringM, detectBuf;
    YinDetector detector;
    PsolaVoice voices[numVoices];

    // estado da analise
    float period = 350.0f;
    bool voicedState = false;
    int unvoicedCount = 0;
    bool haveNote = false;
    int curNote = 60;
    int lastKey = -1, lastScale = -1;
    bool inScale[12] {};
    float humanizeAmt = 0.0f;

    // estado das vozes
    int   voiceStep[numVoices] {};
    bool  voiceActive[numVoices] {};
    float voiceRatio[numVoices] {};
    int   voiceExtra[numVoices] {};
    float voiceGain[numVoices] {};
    float detuneStatic[numVoices] {}, delayStatic[numVoices] {}, lfoPhase[numVoices] {}, lfoRate[numVoices] {};
    float dryGain = 1.0f, gate = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxChoirProcessor)
};
