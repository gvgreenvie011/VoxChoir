#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
    const char* keyNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    struct ScaleDef { const char* name; int degrees[7]; };
    const ScaleDef scaleDefs[] =
    {
        { "Maior",            { 0, 2, 4, 5, 7, 9, 11 } },
        { "Menor natural",    { 0, 2, 3, 5, 7, 8, 10 } },
        { "Menor harmonica",  { 0, 2, 3, 5, 7, 8, 11 } },
        { "Menor melodica",   { 0, 2, 3, 5, 7, 9, 11 } },
        { "Dorico",           { 0, 2, 3, 5, 7, 9, 10 } },
        { "Frigio",           { 0, 1, 3, 5, 7, 8, 10 } },
        { "Lidio",            { 0, 2, 4, 6, 7, 9, 11 } },
        { "Mixolidio",        { 0, 2, 4, 5, 7, 9, 10 } },
        { "Locrio",           { 0, 1, 3, 5, 6, 8, 10 } },
    };

    // indice 0 = voz desligada; os demais sao passos DENTRO da escala
    const char* intervalNames[16] = { "Off", "-Oitava", "-7a", "-6a", "-5a", "-4a", "-3a", "-2a",
                                      "Unissono", "+2a", "+3a", "+4a", "+5a", "+6a", "+7a", "+Oitava" };
    const int intervalSteps[16]   = { 0, -7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7 };

    const int   defaultInterval[6] = { 10, 12, 6, 1, 0, 0 };
    const float defaultPan[6]      = { -0.5f, 0.5f, -0.8f, 0.8f, -0.2f, 0.2f };
    const float defaultLevel[6]    = { -6.0f, -6.0f, -8.0f, -8.0f, -10.0f, -10.0f };

    inline int pitchClass (int n) { return ((n % 12) + 12) % 12; }
}

VoxChoirProcessor::VoxChoirProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    keyP      = apvts.getRawParameterValue ("key");
    scaleP    = apvts.getRawParameterValue ("scale");
    dryP      = apvts.getRawParameterValue ("dry");
    wetP      = apvts.getRawParameterValue ("wet");
    humanizeP = apvts.getRawParameterValue ("humanize");
    widthP    = apvts.getRawParameterValue ("width");

    for (int v = 0; v < numVoices; ++v)
    {
        const juce::String p = "v" + juce::String (v + 1) + "_";
        intervalP[v] = apvts.getRawParameterValue (p + "interval");
        levelP[v]    = apvts.getRawParameterValue (p + "level");
        panP[v]      = apvts.getRawParameterValue (p + "pan");
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout VoxChoirProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray keys, scaleNames, intervals;
    for (auto* k : keyNames) keys.add (k);
    for (auto& s : scaleDefs) scaleNames.add (s.name);
    for (auto* n : intervalNames) intervals.add (n);

    const auto dB = AudioParameterFloatAttributes().withLabel ("dB");

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 },   "Tonalidade", keys, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Escala", scaleNames, 0));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "dry", 1 },   "Voz original",
                    NormalisableRange<float> (-60.0f, 6.0f, 0.1f), 0.0f, dB));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "wet", 1 },   "Coral (volume geral)",
                    NormalisableRange<float> (-60.0f, 6.0f, 0.1f), 0.0f, dB));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "humanize", 1 }, "Humanizacao",
                    NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "width", 1 }, "Abertura estereo",
                    NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.8f));

    for (int v = 0; v < numVoices; ++v)
    {
        const String id   = "v" + String (v + 1) + "_";
        const String name = "Voz " + String (v + 1) + " ";
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id + "interval", 1 }, name + "Intervalo",
                        intervals, defaultInterval[v]));
        layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { id + "level", 1 }, name + "Volume",
                        NormalisableRange<float> (-36.0f, 6.0f, 0.1f), defaultLevel[v], dB));
        layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { id + "pan", 1 }, name + "Pan",
                        NormalisableRange<float> (-1.0f, 1.0f, 0.01f), defaultPan[v]));
    }
    return layout;
}

bool VoxChoirProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    const auto in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void VoxChoirProcessor::prepareToPlay (double sampleRate, int)
{
    fs = sampleRate;
    detector.prepare (fs);
    maxPeriod = detector.getTauMax() + 2;
    latency = PsolaVoice::latencyFor (maxPeriod);
    setLatencySamples (latency);

    const int size = juce::nextPowerOfTwo ((int) (fs * 0.5));
    inMask = size - 1;
    ringL.assign ((size_t) size, 0.0f);
    ringR.assign ((size_t) size, 0.0f);
    ringM.assign ((size_t) size, 0.0f);
    detectBuf.assign ((size_t) detector.getRequiredSamples(), 0.0f);

    hop = juce::jmax (64, (int) (fs * 0.006));
    hopCounter = 0;
    writePos = 0;

    period = (float) (fs * 0.008);
    voicedState = false;
    unvoicedCount = 0;
    haveNote = false;
    lastKey = lastScale = -1;
    dryGain = 1.0f;
    gate = 1.0f;

    for (int v = 0; v < numVoices; ++v)
    {
        voices[v].prepare (maxPeriod);
        juce::Random rng (1234 + v * 77);
        detuneStatic[v] = rng.nextFloat() * 2.0f - 1.0f;
        delayStatic[v]  = rng.nextFloat();
        lfoRate[v]      = 0.3f + rng.nextFloat() * 0.5f;
        lfoPhase[v]     = rng.nextFloat() * 6.2831853f;
        voiceRatio[v] = 1.0f;
        voiceExtra[v] = 0;
        voiceGain[v] = 0.0f;
        voiceActive[v] = false;
        voiceStep[v] = 0;
    }
}

void VoxChoirProcessor::rebuildScale (int key, int scale)
{
    for (auto& b : inScale) b = false;
    for (int d : scaleDefs[juce::jlimit (0, (int) std::size (scaleDefs) - 1, scale)].degrees)
        inScale[(key + d) % 12] = true;
    lastKey = key;
    lastScale = scale;
    haveNote = false;
}

int VoxChoirProcessor::nearestScaleNote (float midi) const
{
    const int c = (int) std::lround (midi);
    int best = c;
    float bestD = 1.0e9f;
    for (int n = c - 6; n <= c + 6; ++n)
    {
        if (! inScale[pitchClass (n)]) continue;
        const float d = std::fabs (midi - (float) n);
        if (d < bestD) { bestD = d; best = n; }
    }
    return best;
}

int VoxChoirProcessor::stepInScale (int note, int steps) const
{
    const int dir = steps > 0 ? 1 : -1;
    for (int i = 0; i < std::abs (steps); ++i)
        do { note += dir; } while (! inScale[pitchClass (note)]);
    return note;
}

void VoxChoirProcessor::analyse()
{
    // 1) detectar o tom da voz
    const int req = detector.getRequiredSamples();
    const int64_t start = writePos - req;
    for (int j = 0; j < req; ++j)
        detectBuf[(size_t) j] = ringM[(size_t) ((start + j) & (int64_t) inMask)];

    {
        double e = 0.0;
        const int n = juce::jmin (1024, req);
        for (int j = req - n; j < req; ++j) e += (double) detectBuf[(size_t) j] * detectBuf[(size_t) j];
        dbgLevelDb.store (juce::Decibels::gainToDecibels ((float) std::sqrt (e / n), -100.0f));
    }

    const auto res = detector.detect (detectBuf.data());
    if (res.voiced)
    {
        unvoicedCount = 0;
        if (voicedState && std::fabs (res.period - period) < 0.1f * period)
            period = 0.5f * (period + res.period);
        else
            period = res.period;
        voicedState = true;
    }
    else if (++unvoicedCount >= 3)
    {
        voicedState = false;
    }

    // 2) nota atual dentro da escala (com histerese para nao ficar tremendo)
    if (voicedState)
    {
        const float freq = (float) fs / period;
        const float midi = 69.0f + 12.0f * std::log2 (freq / 440.0f);
        if (! haveNote || std::fabs (midi - (float) curNote) > 0.65f)
        {
            curNote = nearestScaleNote (midi);
            haveNote = true;
        }
    }

    dbgVoiced.store (voicedState ? 1 : 0);
    dbgFreq.store (voicedState ? (float) fs / period : 0.0f);
    dbgNote.store (voicedState && haveNote ? curNote : -1);

    // 3) razao de transposicao de cada voz
    const float hopSec = (float) hop / (float) fs;
    for (int v = 0; v < numVoices; ++v)
    {
        lfoPhase[v] += 6.2831853f * lfoRate[v] * hopSec;
        if (lfoPhase[v] > 6.2831853f) lfoPhase[v] -= 6.2831853f;

        float ratio = 1.0f;
        if (voiceActive[v] && voicedState && haveNote)
        {
            const int target = stepInScale (curNote, voiceStep[v]);
            const float cents = humanizeAmt * (8.0f * detuneStatic[v] + 6.0f * std::sin (lfoPhase[v]));
            ratio = std::pow (2.0f, (float) (target - curNote) / 12.0f + cents / 1200.0f);
        }
        voiceRatio[v] = ratio;
        voiceExtra[v] = (int) (humanizeAmt * 0.020 * fs * delayStatic[v]);
    }
}

void VoxChoirProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels();
    const int numSamples = buffer.getNumSamples();
    for (int ch = numIn; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    const int key   = (int) keyP->load();
    const int scale = (int) scaleP->load();
    if (key != lastKey || scale != lastScale)
        rebuildScale (key, scale);

    const float dryTarget = juce::Decibels::decibelsToGain (dryP->load(), -59.0f);
    const float wet       = juce::Decibels::decibelsToGain (wetP->load(), -59.0f);
    const float width     = widthP->load();
    humanizeAmt           = humanizeP->load();

    float targetGain[numVoices], gL[numVoices], gR[numVoices];
    for (int v = 0; v < numVoices; ++v)
    {
        const int idx = juce::jlimit (0, 15, (int) intervalP[v]->load());
        const bool active = idx > 0;
        if (active && ! voiceActive[v])
            voices[v].reset();
        voiceActive[v] = active;
        voiceStep[v] = intervalSteps[idx];

        targetGain[v] = active ? wet * juce::Decibels::decibelsToGain (levelP[v]->load(), -35.9f) : 0.0f;
        const float angle = (juce::jlimit (-1.0f, 1.0f, panP[v]->load() * width) + 1.0f) * 0.78539816f;
        gL[v] = std::cos (angle);
        gR[v] = std::sin (angle);
    }

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const float l = L[i];
        const float r = (numIn > 1 && R != nullptr) ? R[i] : l;

        const size_t wi = (size_t) (writePos & (int64_t) inMask);
        ringL[wi] = l;
        ringR[wi] = r;
        ringM[wi] = 0.5f * (l + r);
        ++writePos;

        if (++hopCounter >= hop)
        {
            hopCounter = 0;
            analyse();
        }

        // voz original, atrasada para alinhar com o coral
        const size_t di = (size_t) ((writePos - 1 - latency) & (int64_t) inMask);
        dryGain += (dryTarget - dryGain) * 0.002f;
        float outL = ringL[di] * dryGain;
        float outR = ringR[di] * dryGain;

        gate += ((voicedState ? 1.0f : 0.4f) - gate) * 0.002f;

        for (int v = 0; v < numVoices; ++v)
        {
            voiceGain[v] += (targetGain[v] * gate - voiceGain[v]) * 0.002f;
            if (! voiceActive[v] && voiceGain[v] < 1.0e-4f)
            {
                voiceGain[v] = 0.0f;
                continue;
            }
            const float s = voices[v].tick (ringM.data(), inMask, writePos, period, voiceRatio[v], voiceExtra[v]) * voiceGain[v];
            outL += s * gL[v];
            outR += s * gR[v];
        }

        L[i] = outL;
        if (R != nullptr) R[i] = outR;
    }
}

juce::AudioProcessorEditor* VoxChoirProcessor::createEditor()
{
    return new VoxChoirEditor (*this);
}

void VoxChoirProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void VoxChoirProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VoxChoirProcessor();
}
