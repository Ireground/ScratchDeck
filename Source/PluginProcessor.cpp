#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

static constexpr double kBufferSeconds = 30.0;   // how much of the track the "record" remembers
static constexpr double kSpinStartSpeed = 4.0;   // spin-back starts at 4x backwards

//==============================================================================
AudioProcessorValueTreeState::ParameterLayout ScratchDeckProcessor::createLayout()
{
    using P = AudioProcessorValueTreeState::ParameterLayout;
    P layout;
    auto msRange = [] (float lo, float hi, float centre) { NormalisableRange<float> r (lo, hi); r.setSkewForCentre (centre); return r; };

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::platter, 1 }, "Scratch Position",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.5f));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::touch, 1 }, "Hand On Record", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::cut, 1 }, "Cut", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::brake, 1 }, "Brake", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::spin, 1 }, "Spin Back", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::resync, 1 }, "Resync", false));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::sweep, 1 }, "Sweep Length", sweepNames, 4));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::freeMs, 1 }, "Free Length",
                                                       msRange (20.0f, 4000.0f, 400.0f), 400.0f,
                                                       AudioParameterFloatAttributes().withLabel ("ms")
                                                           .withStringFromValueFunction ([] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 2) + " s" : String (roundToInt (v)) + " ms"; })));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::release, 1 }, "On Release",
                                                        StringArray { "Snap back to live", "Keep playing (vinyl)" }, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::smooth, 1 }, "Smoothing",
                                                       msRange (1.0f, 40.0f, 10.0f), 12.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " ms"; })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::brakeTime, 1 }, "Brake Time",
                                                       msRange (0.1f, 6.0f, 1.0f), 1.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " s"; })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::spinTime, 1 }, "Spin Back Time",
                                                       msRange (0.1f, 3.0f, 0.8f), 0.8f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " s"; })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::startTime, 1 }, "Motor Start",
                                                       msRange (0.0f, 1.5f, 0.2f), 0.15f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 1000.0f)) + " ms"; })));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::cutMode, 1 }, "Cut Mode",
                                                        StringArray { "Right-click mutes", "Right-click opens" }, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::output, 1 }, "Output",
                                                       NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::autoScratch, 1 }, "Auto Scratch", false));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::autoRate, 1 }, "Auto Rate", autoRateNames, 3));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::autoShape, 1 }, "Auto Shape", autoShapeNames, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::autoDepth, 1 }, "Auto Depth",
                                                       NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; })));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::autoCut, 1 }, "Auto Cut", autoCutNames, 0));
    return layout;
}

ScratchDeckProcessor::ScratchDeckProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ScratchDeck", createLayout())
{
    pPlatter = apvts.getRawParameterValue (ParamIDs::platter);
    pTouch   = apvts.getRawParameterValue (ParamIDs::touch);
    pCut     = apvts.getRawParameterValue (ParamIDs::cut);
    pBrake   = apvts.getRawParameterValue (ParamIDs::brake);
    pSpin    = apvts.getRawParameterValue (ParamIDs::spin);
    pResync  = apvts.getRawParameterValue (ParamIDs::resync);
    pSweep   = apvts.getRawParameterValue (ParamIDs::sweep);
    pFree    = apvts.getRawParameterValue (ParamIDs::freeMs);
    pRelease = apvts.getRawParameterValue (ParamIDs::release);
    pSmooth  = apvts.getRawParameterValue (ParamIDs::smooth);
    pBrakeT  = apvts.getRawParameterValue (ParamIDs::brakeTime);
    pSpinT   = apvts.getRawParameterValue (ParamIDs::spinTime);
    pStartT  = apvts.getRawParameterValue (ParamIDs::startTime);
    pCutMode = apvts.getRawParameterValue (ParamIDs::cutMode);
    pOut     = apvts.getRawParameterValue (ParamIDs::output);
    pAuto      = apvts.getRawParameterValue (ParamIDs::autoScratch);
    pAutoRate  = apvts.getRawParameterValue (ParamIDs::autoRate);
    pAutoShape = apvts.getRawParameterValue (ParamIDs::autoShape);
    pAutoDepth = apvts.getRawParameterValue (ParamIDs::autoDepth);
    pAutoCut   = apvts.getRawParameterValue (ParamIDs::autoCut);
}

bool ScratchDeckProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void ScratchDeckProcessor::prepareToPlay (double sampleRate, int)
{
    fs = sampleRate;
    currentRate = fs;
    bufLen = (int) std::ceil (kBufferSeconds * fs) + 8;
    for (auto& b : buf) b.assign ((size_t) bufLen, 0.0f);
    mono.assign ((size_t) bufLen, 0.0f);

    // start the write counter one buffer in, so every index we use is positive
    w = bufLen;
    writeCount = w;
    readPos = (double) (w - 3);
    speed = 1.0f;
    isLive = true;
    r = t1 = t2 = anchorR = (double) (w - 3);
    vel = 1.0;
    live = true; returning = false;
    prevMode = modeNone; prevResync = false;
    autoPhase = 0.0; autoEnv = 0.0;
    bufMix = 0.0f; cutGain = 1.0f; spinGain = 1.0f;
    outGain = Decibels::decibelsToGain (pOut->load());
    pPrev = pPlatter->load();
    for (int c = 0; c < 2; ++c) dcX[c] = dcY[c] = lp[c] = 0.0f;
}

float ScratchDeckProcessor::hermite (int ch, double pos) const
{
    const double fl = std::floor (pos);
    const auto i = (int64_t) fl;
    const float f = (float) (pos - fl);
    const auto& b = buf[ch];
    auto at = [&] (int64_t k) { return b[(size_t) (k % bufLen)]; };
    const float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}

float ScratchDeckProcessor::sampleAt (int64_t absIndex) const
{
    const int64_t now = writeCount.load();
    if (bufLen <= 0 || absIndex >= now || absIndex < now - bufLen + 1) return 0.0f;
    return mono[(size_t) (absIndex % bufLen)];
}

void ScratchDeckProcessor::processBlock (AudioBuffer<float>& audio, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = audio.getNumSamples();
    const int numCh = jmin (2, audio.getNumChannels());
    if (bufLen <= 0 || n == 0 || numCh == 0) return;

    // ---- tempo and sweep length
    double tempo = 120.0;
    std::optional<double> ppq;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) tempo = jlimit (20.0, 400.0, *b);
            if (pos->getIsPlaying()) if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    bpm = tempo;
    const int sweepIdx = jlimit (0, sweepNames.size() - 1, (int) pSweep->load());
    const double range = sweepIdx == sweepFreeIndex ? pFree->load() * 0.001 * fs
                                                   : sweepBeats[sweepIdx] * 60.0 / tempo * fs;
    rangeSamples = range;

    // ---- controls
    const bool touch = pTouch->load() > 0.5f, spin = pSpin->load() > 0.5f, brake = pBrake->load() > 0.5f;
    const bool cut = pCut->load() > 0.5f, resync = pResync->load() > 0.5f;
    const bool keepPlaying = pRelease->load() > 0.5f;
    const bool cutOpens = pCutMode->load() > 0.5f;
    const double pNow = pPlatter->load();

    if (resync && ! prevResync && ! live) returning = true;
    prevResync = resync;

    const double smoothTau = jmax (0.0005, pSmooth->load() * 0.001 * 0.5);   // two poles share the time
    const double a = 1.0 - std::exp (-1.0 / (smoothTau * fs));
    const double aAuto = 1.0 - std::exp (-1.0 / (0.0008 * fs));   // the wave is already smooth: barely filter it
    const double startT = pStartT->load();
    const double kMotor = startT < 0.001 ? 1.0 : 1.0 - std::exp (-1.0 / (startT / 3.0 * fs));
    const double brakeStep = 1.0 / (jmax (0.05f, pBrakeT->load()) * fs);
    const double spinT = jmax (0.05f, pSpinT->load());
    const double spinDecay = std::exp (-1.0 / (spinT / 3.0 * fs));
    const float spinStep = (float) (1.0 / (spinT * fs));
    const float spinRecover = (float) (1.0 / (0.02 * fs));
    const float mixStep = (float) (1.0 / (0.010 * fs));
    const float cutStep = (float) (1.0 / (0.002 * fs));
    const float targetOut = Decibels::decibelsToGain (pOut->load());
    const float outStep = (targetOut - outGain) / (float) n;
    const float dcR = (float) (1.0 - MathConstants<double>::twoPi * 5.0 / fs);
    const bool autoOn = pAuto->load() > 0.5f;
    const bool handsOn = touch || spin || brake || autoOn;
    const float manualCut = cutOpens ? ((handsOn && ! cut) ? 0.0f : 1.0f) : (cut ? 0.0f : 1.0f);

    // auto scratch: phase locked to the song position while the transport runs
    const double autoBeats = autoRateBeats[jlimit (0, autoRateNames.size() - 1, (int) pAutoRate->load())];
    const double phaseInc = tempo / 60.0 / fs / autoBeats;
    if (ppq.has_value())
    {
        const double ph = *ppq / autoBeats;
        autoPhase = ph - std::floor (ph);
    }
    const int autoShapeIdx = (int) pAutoShape->load();
    const int autoCutMode = (int) pAutoCut->load();
    const double autoDepthSamples = pAutoDepth->load() * 0.01 * range;
    const double autoEnvStep = 1.0 / jmax (1.0, autoBeats * 60.0 / tempo * fs * 0.25);   // fades in over a quarter cycle
    bool mutedNow = false;

    for (int i = 0; i < n; ++i)
    {
        // write the incoming audio onto the "record"
        const size_t wi = (size_t) (w % bufLen);
        float m = 0.0f;
        for (int c = 0; c < numCh; ++c) { const float x = audio.getSample (c, i); buf[c][wi] = x; m += x; }
        if (numCh == 1) buf[1][wi] = buf[0][wi];
        mono[wi] = m / (float) numCh;
        ++w;

        const double rMax = (double) (w - 3);          // newest position we can interpolate around
        const double rMin = (double) (w - bufLen + 4); // oldest
        const double p = pPrev + (pNow - pPrev) * (double) (i + 1) / (double) n;

        const int mode = touch ? modeTouch : autoOn ? modeAuto : spin ? modeSpin : brake ? modeBrake : modeNone;
        const bool entered = mode != prevMode;
        float cutTarget = manualCut;

        if (mode == modeTouch)
        {
            if (entered)
            {
                if (live || returning) r = rMax;
                anchorR = r; anchorP = p; t1 = t2 = r;
                live = false; returning = false;
            }
            const double target = jlimit (rMin, rMax, anchorR + (p - anchorP) * range);
            t1 += a * (target - t1);
            t2 += a * (t1 - t2);
            const double nr = jlimit (rMin, rMax, t2);
            vel = nr - r;
            r = nr;
        }
        else if (mode == modeAuto)
        {
            if (entered)
            {
                if (live || returning) r = rMax;
                autoAnchor = r; t1 = t2 = r; autoEnv = 0.0;
                if (! ppq.has_value()) autoPhase = 0.0;
                live = false; returning = false;
            }
            autoEnv = jmin (1.0, autoEnv + autoEnvStep);
            const double ph = autoPhase;
            double shape, peak;
            switch (autoShapeIdx)
            {
                case 1:  shape = 1.0 - std::abs (1.0 - 2.0 * ph); peak = 0.5; break;                  // triangle
                case 2:  shape = ph < 0.85 ? ph / 0.85 : (1.0 - ph) / 0.15; peak = 0.85; break;       // saw: slow pull, fast return
                default: shape = 0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * ph); peak = 0.5; // sine
            }
            const bool pullingBack = ph < peak;
            if ((autoCutMode == 1 && pullingBack) || (autoCutMode == 2 && ! pullingBack)) { cutTarget = 0.0f; mutedNow = true; }

            const double target = jlimit (rMin, rMax, autoAnchor - autoEnv * autoDepthSamples * shape);
            t1 += aAuto * (target - t1);
            t2 += aAuto * (t1 - t2);
            const double nr = jlimit (rMin, rMax, t2);
            vel = nr - r;
            r = nr;
        }
        else if (mode == modeSpin)
        {
            if (entered)
            {
                if (live || returning) r = rMax;
                vel = -kSpinStartSpeed;
                spinGain = 1.0f;
                live = false; returning = false;
            }
            vel *= spinDecay;
            spinGain = jmax (0.0f, spinGain - spinStep);
            r = jlimit (rMin, rMax, r + vel);
        }
        else if (mode == modeBrake)
        {
            if (entered)
            {
                if (live || returning) { r = rMax; vel = 1.0; }
                live = false; returning = false;
            }
            vel = vel > 0.0 ? jmax (0.0, vel - brakeStep) : jmin (0.0, vel + brakeStep);
            r = jlimit (rMin, rMax, r + vel);
        }
        else if (! live)
        {
            if (! keepPlaying) returning = true;
            if (returning)
            {
                vel += (1.0 - vel) * 0.01;
                r = jlimit (rMin, rMax, r + vel);
            }
            else
            {
                vel += (1.0 - vel) * kMotor;
                r = jlimit (rMin, rMax, r + vel);
                if (r >= rMax - 0.5 && vel > 0.98) live = true;   // caught up with the track
            }
        }

        if (live) { r = rMax; vel = 1.0; }
        autoPhase += phaseInc;
        if (autoPhase >= 1.0) autoPhase -= 1.0;
        if (mode != modeSpin) spinGain = jmin (1.0f, spinGain + spinRecover);

        const float mixTarget = (live || returning) ? 0.0f : 1.0f;
        bufMix = bufMix < mixTarget ? jmin (mixTarget, bufMix + mixStep) : jmax (mixTarget, bufMix - mixStep);
        if (returning && bufMix <= 0.0f) { returning = false; live = true; r = rMax; vel = 1.0; }

        cutGain = cutGain < cutTarget ? jmin (cutTarget, cutGain + cutStep) : jmax (cutTarget, cutGain - cutStep);
        outGain += outStep;

        // gentle anti-alias filter when the record runs faster than normal
        const double av = std::abs (vel);
        const float lpC = av > 1.05 ? (float) (1.0 - std::exp (-MathConstants<double>::twoPi * jmin (0.45, 0.45 / av))) : 1.0f;

        const float wetGain = spinGain * bufMix;
        const float dryGain = 1.0f - bufMix;
        const float g = cutGain * outGain;

        for (int c = 0; c < numCh; ++c)
        {
            float wet = hermite (c, r);
            lp[c] += lpC * (wet - lp[c]);
            wet = lp[c];
            // DC blocker: a record held still makes no sound
            const float y = wet - dcX[c] + dcR * dcY[c];
            dcX[c] = wet; dcY[c] = y;
            const float dry = audio.getSample (c, i);
            audio.setSample (c, i, (dry * dryGain + y * wetGain) * g);
        }

        prevMode = mode;
    }

    pPrev = pNow;
    outGain = targetOut;
    writeCount = w;
    readPos = r;
    speed = (float) vel;
    isLive = live;
    autoActive = prevMode == modeAuto;
    autoFrac = prevMode == modeAuto ? (float) ((r - autoAnchor) / jmax (1.0, range)) : 0.0f;
    autoMuted = mutedNow;
}

void ScratchDeckProcessor::setParam (const String& id, float realValue)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
}

void ScratchDeckProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("editorW", editorWidth, nullptr);
    state.setProperty ("editorH", editorHeight, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ScratchDeckProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = ValueTree::fromXml (*xml);
            editorWidth = (int) state.getProperty ("editorW", editorWidth);
            editorHeight = (int) state.getProperty ("editorH", editorHeight);
            apvts.replaceState (state);
            // momentary controls never come back "pressed"
            for (auto* id : { &ParamIDs::touch, &ParamIDs::cut, &ParamIDs::brake, &ParamIDs::spin, &ParamIDs::resync, &ParamIDs::autoScratch })
                if (auto* p = apvts.getParameter (*id)) p->setValueNotifyingHost (0.0f);
        }
}

AudioProcessorEditor* ScratchDeckProcessor::createEditor() { return new ScratchDeckEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ScratchDeckProcessor(); }
