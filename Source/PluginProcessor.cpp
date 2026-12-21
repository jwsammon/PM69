#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using namespace pm69;

String PM69AudioProcessor::userFolderOverride;

static NormalisableRange<float> logRange (float lo, float hi)
{
    return NormalisableRange<float> (lo, hi,
        [] (float a, float b, float x) { return a * std::pow (b / a, x); },
        [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
        [] (float a, float b, float v) { return jlimit (a, b, v); });
}
static StringArray names (const char* (*fn) (int), int n) { StringArray s; for (int i = 0; i < n; ++i) s.add (fn (i)); return s; }
static String hzText (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (roundToInt (v)) + " Hz"; }
static String pctText (float v, int) { return String (roundToInt (v)) + " %"; }
static String spctText (float v, int) { return (v > 0.5f ? "+" : "") + String (roundToInt (v)) + " %"; }
static String msText (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 2) + " s" : (v < 10.0f ? String (v, 1) : String (roundToInt (v))) + " ms"; }
static String dbText (float v, int) { return String (v, 1) + " dB"; }
static String sdbText (float v, int) { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; }
static String ratioText (float v, int) { return String (v, 1) + " : 1"; }

AudioProcessorValueTreeState::ParameterLayout PM69AudioProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout L;
    using F = AudioParameterFloat; using C = AudioParameterChoice; using Bo = AudioParameterBool; using A = AudioParameterFloatAttributes;
    auto flt = [&] (const String& id, const String& nm, NormalisableRange<float> r, float def, std::function<String (float, int)> f)
    { L.add (std::make_unique<F> (ParameterID { id, 1 }, nm, r, def, A().withStringFromValueFunction (f))); };
    auto chc = [&] (const String& id, const String& nm, const StringArray& s, int def) { L.add (std::make_unique<C> (ParameterID { id, 1 }, nm, s, def)); };
    auto bln = [&] (const String& id, const String& nm, bool def) { L.add (std::make_unique<Bo> (ParameterID { id, 1 }, nm, def)); };

    chc ("genre", "Genre", names (genreName, kNumGenres), gHouse);
    flt ("inDb", "Input", NormalisableRange<float> (-24, 24, 0.1f), 0, sdbText);
    flt ("lowCut", "Low Cut", logRange (10, 120), 25, hzText);
    flt ("kickHz", "Kick Frequency", logRange (35, 120), 55, hzText);
    flt ("kickDb", "Kick Punch", NormalisableRange<float> (-6, 9, 0.1f), 0, sdbText);
    flt ("crackDb", "Snare Crack", NormalisableRange<float> (-6, 9, 0.1f), 0, sdbText);
    flt ("airDb", "Air", NormalisableRange<float> (-6, 9, 0.1f), 0, sdbText);
    flt ("attack", "Attack", NormalisableRange<float> (-100, 100, 1), 0, spctText);
    flt ("sustain", "Sustain", NormalisableRange<float> (-100, 100, 1), 0, spctText);
    const auto types = names (typeName, kNumTypes);
    chc ("type1", "Low Type", types, stTape);  chc ("type2", "Mid Type", types, stTube);  chc ("type3", "High Type", types, stTape);
    flt ("drive1", "Low Drive", NormalisableRange<float> (0, 100, 0.1f), 0, pctText);
    flt ("drive2", "Mid Drive", NormalisableRange<float> (0, 100, 0.1f), 0, pctText);
    flt ("drive3", "High Drive", NormalisableRange<float> (0, 100, 0.1f), 0, pctText);
    flt ("xLow", "Low / Mid Split", logRange (60, 400), 150, hzText);
    flt ("xHigh", "Mid / High Split", logRange (1500, 9000), 4000, hzText);
    bln ("subSafe", "Sub Safe", true);
    flt ("satMix", "Saturation Mix", NormalisableRange<float> (0, 100, 0.1f), 100, pctText);
    bln ("glueOn", "Glue On", true);
    flt ("thr", "Glue Threshold", NormalisableRange<float> (-40, 0, 0.1f), -16, dbText);
    flt ("ratio", "Glue Ratio", NormalisableRange<float> (1, 10, 0.01f, 0.5f), 2, ratioText);
    flt ("glueAtk", "Glue Attack", logRange (0.1f, 100), 10, msText);
    flt ("glueRel", "Glue Release", logRange (10, 1000), 150, msText);
    flt ("scHp", "Glue Low Cut", logRange (20, 300), 90, hzText);
    flt ("makeup", "Glue Makeup", NormalisableRange<float> (0, 12, 0.1f), 0, sdbText);
    flt ("smash", "Smash", NormalisableRange<float> (0, 100, 0.1f), 0, pctText);
    flt ("louder", "Louder", NormalisableRange<float> (0, 18, 0.1f), 0, sdbText);
    flt ("clip", "Soft Clip", NormalisableRange<float> (0, 100, 0.1f), 30, pctText);
    flt ("ceiling", "Ceiling", NormalisableRange<float> (-12, 0, 0.1f), -0.3f, dbText);
    bln ("compare", "Compare", false);
    bln ("lockLow", "Lock Low", false);
    bln ("lockMid", "Lock Mid", false);
    bln ("lockHigh", "Lock High", false);
    bln ("bypass", "Bypass", false);
    return L;
}

static const StringArray& allIds()
{
    static const StringArray s { "genre", "inDb", "lowCut", "kickHz", "kickDb", "crackDb", "airDb", "attack", "sustain",
                                 "type1", "type2", "type3", "drive1", "drive2", "drive3", "xLow", "xHigh", "subSafe", "satMix",
                                 "glueOn", "thr", "ratio", "glueAtk", "glueRel", "scHp", "makeup",
                                 "smash", "louder", "clip", "ceiling", "compare", "lockLow", "lockMid", "lockHigh", "bypass" };
    return s;
}
static constexpr int kBypassIdx = 34;

PM69AudioProcessor::PM69AudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PM69", createLayout())
{
    licence.check();
    for (auto& id : allIds()) { auto* r = apvts.getRawParameterValue (id); jassert (r != nullptr); ptr.push_back (r); }
    jassert (allIds()[kBypassIdx] == "bypass");
    loadFactory (1);    // House Drums
}

Params PM69AudioProcessor::snapshot() const
{
    size_t i = 0;
    auto g = [&] { return ptr[i++]->load(); };
    Params p;
    p.genre = (int) g(); p.inDb = g(); p.lowCut = g(); p.kickHz = g(); p.kickDb = g(); p.crackDb = g(); p.airDb = g(); p.attack = g(); p.sustain = g();
    for (int b = 0; b < 3; ++b) p.type[(size_t) b] = (int) g();
    for (int b = 0; b < 3; ++b) p.drive[(size_t) b] = g();
    p.xLow = g(); p.xHigh = g(); p.subSafe = g() > 0.5f; p.satMix = g();
    p.glueOn = g() > 0.5f; p.thr = g(); p.ratio = g(); p.atkMs = g(); p.relMs = g(); p.scHp = g(); p.makeup = g();
    p.smash = g(); p.louder = g(); p.clip = g(); p.ceiling = g(); p.compare = g() > 0.5f;
    p.bpm = bpm.load();
    return p;
}

bool PM69AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void PM69AudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (engine.latency());
    licBypass.prepare (2, engine.latency() + 8, samplesPerBlock);
    monoR.setSize (1, jmax (1, samplesPerBlock));
}

void PM69AudioProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals nd;
    midi.clear();
    for (auto c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm()) bpm = jlimit (20.0, 999.0, *b);
    if (licence.locked() || ptr[kBypassIdx]->load() > 0.5f) { licBypass.process (buffer, getLatencySamples()); return; }
    const int n = buffer.getNumSamples();
    const auto p = snapshot();
    if (buffer.getNumChannels() >= 2) engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), n, p);
    else
    {
        if (monoR.getNumSamples() < n) monoR.setSize (1, n, false, false, true);
        monoR.copyFrom (0, 0, buffer, 0, 0, n);
        engine.process (buffer.getWritePointer (0), monoR.getWritePointer (0), n, p);
        buffer.addFrom (0, 0, monoR, 0, 0, n); buffer.applyGain (0, 0, n, 0.5f);
    }
    // LEARN finished: move its settings onto the INPUT and LOUDER knobs (same block, so nothing jumps)
    if (engine.learnPhase.load() == 3)
    {
        const float in = p.inDb + engine.learnInOffset, ld = p.louder + engine.learnLouderOffset;
        if (auto* r = apvts.getParameter ("inDb")) r->setValueNotifyingHost (r->convertTo0to1 (in));
        if (auto* r = apvts.getParameter ("louder")) r->setValueNotifyingHost (r->convertTo0to1 (ld));
        engine.clearLearn();
    }
}

//==============================================================================
void PM69AudioProcessor::setValue (const String& id, float v)
{
    if (auto* r = apvts.getParameter (id)) { r->beginChangeGesture(); r->setValueNotifyingHost (r->convertTo0to1 (v)); r->endChangeGesture(); }
}

void PM69AudioProcessor::applyGenre (int genre)
{
    // the first preset of each genre is its starting point
    const auto& f = factoryPresets();
    for (int i = 0; i < (int) f.size(); ++i)
        if (String (f[(size_t) i].category) == genreName (genre)) { loadFactory (i); return; }
    setValue ("genre", (float) genre);
}

void PM69AudioProcessor::randomizeDrive()
{
    // heavier genres get more drive
    const int g = (int) ptr[0]->load();
    const bool heavy = g == gHardTechno || g == gDubstep || g == gTechno || g == gDnB;
    const float lo = heavy ? 25.0f : 15.0f, hi = heavy ? 75.0f : 55.0f;
    const char* lockIds[3] = { "lockLow", "lockMid", "lockHigh" };
    // the low band gets the gentler types, so the kick stays solid
    static const int lowTypes[] = { stTape, stTube, stConsole, stTransistor, stWarm, stSoftClip, stDiode };
    for (int b = 0; b < 3; ++b)
    {
        if (apvts.getRawParameterValue (lockIds[b])->load() > 0.5f) continue;
        const int t = b == 0 ? lowTypes[rnd.nextInt (7)] : rnd.nextInt (kNumTypes);
        // the wild ones (FOLD, CRUSH, RECTIFY, FUZZ) stay subtle
        const bool wild = t == stFold || t == stCrush || t == stRectify || t == stFuzz;
        setValue ("type" + String (b + 1), (float) t);
        setValue ("drive" + String (b + 1), wild ? 10.0f + rnd.nextFloat() * 25.0f : lo + rnd.nextFloat() * (hi - lo) * (b == 0 ? 0.7f : 1.0f));
    }
    presetName = "Random"; currentFactory = -1;
    if (onPresetChanged) onPresetChanged();
}


//==============================================================================
const String PM69AudioProcessor::getProgramName (int i)
{
    const auto& f = factoryPresets();
    return isPositiveAndBelow (i, (int) f.size()) ? String (f[(size_t) i].category) + ": " + f[(size_t) i].name : String();
}

static bool keepOnPreset (const String& id) { return id == "bypass" || id == "inDb" || id == "ceiling" || id.startsWith ("lock") || id == "compare"; }

void PM69AudioProcessor::applyValues (const String& values)
{
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
            if (! keepOnPreset (r->getParameterID())) r->setValueNotifyingHost (r->getDefaultValue());
    for (auto& kv : StringArray::fromTokens (values, ";", ""))
    {
        const auto id = kv.upToFirstOccurrenceOf ("=", false, false).trim();
        const float v = kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue();
        if (auto* r = apvts.getParameter (id)) r->setValueNotifyingHost (r->convertTo0to1 (v));
    }
}

void PM69AudioProcessor::loadFactory (int index)
{
    const auto& f = factoryPresets();
    if (! isPositiveAndBelow (index, (int) f.size())) return;
    applyValues (f[(size_t) index].values);
    currentFactory = index; presetName = f[(size_t) index].name;
    if (onPresetChanged) onPresetChanged();
}

File PM69AudioProcessor::userFolder()
{
    if (userFolderOverride.isNotEmpty()) return File (userFolderOverride);
    return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("PIANOMAN").getChildFile ("PM69 Presets");
}

Array<File> PM69AudioProcessor::userPresets() const
{
    auto a = userFolder().findChildFiles (File::findFiles, false, "*.pm69preset");
    a.sort();
    return a;
}

bool PM69AudioProcessor::saveUser (const String& name)
{
    const auto clean = File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    auto dir = userFolder(); dir.createDirectory();
    auto st = apvts.copyState(); st.setProperty ("presetName", clean, nullptr);
    std::unique_ptr<XmlElement> x (st.createXml());
    if (x == nullptr || ! x->writeTo (dir.getChildFile (clean + ".pm69preset"))) return false;
    presetName = clean; currentFactory = -1;
    if (onPresetChanged) onPresetChanged();
    return true;
}

bool PM69AudioProcessor::loadUser (const File& f)
{
    auto x = XmlDocument::parse (f);
    if (x == nullptr || ! x->hasTagName (apvts.state.getType())) return false;
    const auto st = ValueTree::fromXml (*x);
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
        {
            const auto id = r->getParameterID();
            if (keepOnPreset (id)) continue;
            bool found = false;
            for (int i = 0; i < st.getNumChildren(); ++i)
            {
                const auto c = st.getChild (i);
                if (c.getProperty ("id").toString() == id) { r->setValueNotifyingHost (r->convertTo0to1 ((float) c.getProperty ("value"))); found = true; break; }
            }
            if (! found) r->setValueNotifyingHost (r->getDefaultValue());
        }
    presetName = f.getFileNameWithoutExtension(); currentFactory = -1;
    if (onPresetChanged) onPresetChanged();
    return true;
}

void PM69AudioProcessor::getStateInformation (MemoryBlock& dest)
{
    auto st = apvts.copyState();
    st.setProperty ("presetName", presetName, nullptr);
    st.setProperty ("factory", currentFactory, nullptr);
    if (auto x = st.createXml()) copyXmlToBinary (*x, dest);
}

void PM69AudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto x = getXmlFromBinary (data, size))
        if (x->hasTagName (apvts.state.getType()))
        {
            auto st = ValueTree::fromXml (*x);
            presetName = st.getProperty ("presetName", presetName).toString();
            currentFactory = (int) st.getProperty ("factory", -1);
            apvts.replaceState (st);
            if (onPresetChanged) onPresetChanged();
        }
}

AudioProcessorEditor* PM69AudioProcessor::createEditor() { return new PM69AudioProcessorEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PM69AudioProcessor(); }
