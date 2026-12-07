#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <vector>

namespace ParamIDs
{
    static const juce::String platter = "platter", touch = "touch", cut = "cut", brake = "brake", spin = "spin",
        resync = "resync", sweep = "sweep", freeMs = "freeMs", release = "release", smooth = "smooth",
        brakeTime = "brakeTime", spinTime = "spinTime", startTime = "startTime", cutMode = "cutMode", output = "output",
        autoScratch = "autoScratch", autoRate = "autoRate", autoShape = "autoShape", autoDepth = "autoDepth", autoCut = "autoCut";
}

// Sweep choices: what one full width of the scratch strip covers
static const juce::StringArray sweepNames { "1/16 beat", "1/8 beat", "1/4 beat", "1/2 beat", "1 beat", "2 beats", "1 bar", "Free" };
static constexpr double sweepBeats[] = { 0.0625, 0.125, 0.25, 0.5, 1.0, 2.0, 4.0, 0.0 };
static constexpr int sweepFreeIndex = 7;

// Auto scratch (the wave button): one full back-and-forth per note value, locked to the beat
static const juce::StringArray autoRateNames { "1/1", "1/2", "1/4", "1/8", "1/16", "1/32" };
static constexpr double autoRateBeats[] = { 4.0, 2.0, 1.0, 0.5, 0.25, 0.125 };
static const juce::StringArray autoShapeNames { "Sine", "Triangle", "Saw" };
static const juce::StringArray autoCutNames { "Off", "Mute pull-back", "Mute push-forward" };

class ScratchDeckProcessor : public juce::AudioProcessor
{
public:
    ScratchDeckProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ScratchDeck"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // helpers for the GUI
    void setParam (const juce::String& id, float realValue);
    void beginGesture (const juce::String& id) { if (auto* p = apvts.getParameter (id)) p->beginChangeGesture(); }
    void endGesture (const juce::String& id)   { if (auto* p = apvts.getParameter (id)) p->endChangeGesture(); }
    float getParam (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }

    // read-only view of the record for drawing (benign races; display only)
    float sampleAt (int64_t absIndex) const;
    std::atomic<int64_t> writeCount { 0 };   // absolute index of the next sample to be written
    std::atomic<double> readPos { 0.0 };     // absolute play position (fractional)
    std::atomic<float> speed { 1.0f };       // current playback speed (1 = normal, negative = backwards)
    std::atomic<bool> isLive { true };       // true = passing the track straight through
    std::atomic<double> rangeSamples { 24000.0 };
    std::atomic<double> bpm { 120.0 };
    std::atomic<double> currentRate { 48000.0 };
    std::atomic<bool> autoActive { false };   // the wave button is scratching right now
    std::atomic<float> autoFrac { 0.0f };     // how far back it has pulled, as a fraction of the strip width
    std::atomic<bool> autoMuted { false };
    int64_t bufferLength() const { return (int64_t) bufLen; }

    juce::AudioProcessorValueTreeState apvts;
    int editorWidth = 1000, editorHeight = 560;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    float hermite (int ch, double pos) const;

    std::vector<float> buf[2];
    std::vector<float> mono;   // mono copy for the display
    int bufLen = 0;
    double fs = 48000.0;
    int64_t w = 0;

    // engine state
    double r = 0.0, vel = 1.0, t1 = 0.0, t2 = 0.0, anchorR = 0.0, anchorP = 0.5, pPrev = 0.5;
    enum Mode { modeNone, modeTouch, modeAuto, modeSpin, modeBrake };
    int prevMode = modeNone;
    bool live = true, returning = false, prevResync = false;
    double autoPhase = 0.0, autoAnchor = 0.0, autoEnv = 0.0;
    float bufMix = 0.0f, cutGain = 1.0f, spinGain = 1.0f, outGain = 1.0f;
    float dcX[2] {}, dcY[2] {}, lp[2] {};

    std::atomic<float>* pPlatter = nullptr; std::atomic<float>* pTouch = nullptr; std::atomic<float>* pCut = nullptr;
    std::atomic<float>* pBrake = nullptr; std::atomic<float>* pSpin = nullptr; std::atomic<float>* pResync = nullptr;
    std::atomic<float>* pSweep = nullptr; std::atomic<float>* pFree = nullptr; std::atomic<float>* pRelease = nullptr;
    std::atomic<float>* pSmooth = nullptr; std::atomic<float>* pBrakeT = nullptr; std::atomic<float>* pSpinT = nullptr;
    std::atomic<float>* pStartT = nullptr; std::atomic<float>* pCutMode = nullptr; std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pAuto = nullptr; std::atomic<float>* pAutoRate = nullptr; std::atomic<float>* pAutoShape = nullptr;
    std::atomic<float>* pAutoDepth = nullptr; std::atomic<float>* pAutoCut = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScratchDeckProcessor)
};
