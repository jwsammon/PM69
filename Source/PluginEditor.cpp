#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;
using namespace pm69;

//==============================================================================
void LoudView::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0a0a0a)); g.fillRoundedRectangle (b, 6.0f);
    const auto r = b.reduced (10.0f).withTrimmedLeft (30).withTrimmedTop (34).withTrimmedBottom (4);
    auto yOf = [&] (float lufs) { return r.getBottom() - (jlimit (-36.0f, 0.0f, lufs) + 36.0f) / 36.0f * r.getHeight(); };
    g.setFont (Font (FontOptions (10.0f, Font::bold)));
    for (float db : { 0.0f, -6.0f, -12.0f, -18.0f, -24.0f, -30.0f })
    {
        const float y = yOf (db);
        g.setColour (Colour (0xff1e1e1e)); g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (pm::grey); g.drawText (String ((int) db), Rectangle<float> (b.getX() + 4, y - 6, 30, 12), Justification::left);
    }
    auto& e = proc.engine;
    const float target = genreTargetLufs ((int) proc.apvts.getRawParameterValue ("genre")->load());
    {
        const float y = yOf (target);
        Path d; d.startNewSubPath (r.getX(), y); d.lineTo (r.getRight(), y);
        Path dashed; const float dl[] = { 6.0f, 5.0f }; PathStrokeType (1.5f).createDashedStroke (dashed, d, dl, 2);
        g.setColour (Colours::white.withAlpha (0.6f)); g.fillPath (dashed);
        g.setFont (Font (FontOptions (10.5f, Font::bold)));
        g.drawText ("TARGET " + String ((int) target), Rectangle<float> (r.getRight() - 90, y - 15, 88, 12), Justification::right);
    }
    const int n = Engine::kHist, start = e.histPos.load();
    auto line = [&] (std::array<std::atomic<float>, Engine::kHist>& h, Colour c, float th)
    {
        Path p; bool pen = false;
        for (int k = 0; k < n; ++k)
        {
            const float v = h[(size_t) ((start + k) % n)].load();
            const float x = r.getX() + (float) k / (float) (n - 1) * r.getWidth();
            if (v < -60.0f) { pen = false; continue; }
            if (! pen) { p.startNewSubPath (x, yOf (v)); pen = true; } else p.lineTo (x, yOf (v));
        }
        g.setColour (c); g.strokePath (p, PathStrokeType (th));
    };
    line (e.histIn, Colours::white.withAlpha (0.45f), 1.5f);
    line (e.histOut, pm::yellow, 2.2f);
    // readouts
    auto txt = [] (float v) { return v < -60.0f ? String ("--") : String (v, 1); };
    g.setFont (Font (FontOptions (12.0f, Font::bold)));
    g.setColour (Colours::white.withAlpha (0.6f)); g.drawText ("IN  " + txt (e.inLufs.load()), Rectangle<float> (r.getX(), b.getY() + 10, 120, 18), Justification::left);
    g.setColour (pm::yellow); g.drawText ("OUT  " + txt (e.outLufs.load()) + " LUFS", Rectangle<float> (r.getX() + 120, b.getY() + 10, 180, 18), Justification::left);
    g.setColour (pm::grey); g.setFont (Font (FontOptions (10.5f, Font::bold)));
    g.drawText ("SHORT-TERM LUFS, LAST 10 SECONDS", Rectangle<float> (r.getRight() - 260, b.getY() + 12, 258, 14), Justification::right);
}

//==============================================================================
int PM69AudioProcessorEditor::openEditors = 0;

PM69AudioProcessorEditor::Look::Look()
{
    regular = Typeface::createSystemTypefaceFor (BinaryData::InterRegular_otf, BinaryData::InterRegular_otfSize);
    bold    = Typeface::createSystemTypefaceFor (BinaryData::InterBold_otf, BinaryData::InterBold_otfSize);
}

Typeface::Ptr PM69AudioProcessorEditor::Look::getTypefaceForFont (const Font& f)
{
    if (f.getTypefaceName() == Font::getDefaultSansSerifFontName() || f.getTypefaceName().isEmpty())
        if (auto t = f.isBold() ? bold : regular) return t;
    return pm::PMLookAndFeel::getTypefaceForFont (f);
}

PM69AudioProcessorEditor::PM69AudioProcessorEditor (PM69AudioProcessor& p)
    : AudioProcessorEditor (&p), view (p), proc (p)
{
    setLookAndFeel (&lnf);
    if (openEditors++ == 0) { LookAndFeel::setDefaultLookAndFeel (&lnf); Typeface::clearTypefaceCache(); }
    logo = ImageCache::getFromMemory (BinaryData::pianoman_logo_png, BinaryData::pianoman_logo_pngSize);
    addAndMakeVisible (main);
    main.addMouseListener (this, true);

    presetBtn.onClick = [this] { showPresetMenu(); };
    pm::setHelp (presetBtn, "PRESETS: a starting point and a HEAVY version for every genre, plus your own. < and > step through them.");
    prevBtn.onClick = [this] { stepPreset (-1); }; nextBtn.onClick = [this] { stepPreset (1); };
    saveBtn.onClick = [this]
    {
        auto* w = new AlertWindow ("SAVE PRESET", "Name your preset. It is saved in Documents > PIANOMAN > PM69 Presets.", MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", proc.presetName);
        w->addButton ("SAVE", 1, KeyPress (KeyPress::returnKey)); w->addButton ("CANCEL", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r) { if (r == 1) proc.saveUser (w->getTextEditorContents ("name")); refreshPreset(); }), true);
    };
    pm::setHelp (saveBtn, "SAVE: saves these settings as your own preset.");
    toggle (bypassBtn, "bypass", "BYPASS: switch PM69 off.");
    toggle (compareBtn, "compare", "COMPARE: hear your drums without PM69 at the SAME loudness, so louder can't fool your ears. Click again to go back.");
    for (auto* b : { &presetBtn, &prevBtn, &nextBtn, &saveBtn }) main.addAndMakeVisible (b);
    licBtn.onClick = [this] { showLicence (true); };
    pm::setHelp (licBtn, "Click to enter your serial and unlock PM69.");
    main.addAndMakeVisible (licBtn);

    // 1. GENRE
    for (int g = 0; g < kNumGenres; ++g) genreBox.addItem (genreName (g), g + 1);
    genreBox.onChange = [this] { if (! syncingGenre && genreBox.getSelectedItemIndex() >= 0) { proc.applyGenre (genreBox.getSelectedItemIndex()); refreshPreset(); } };
    pm::setHelp (genreBox, "GENRE: sets everything for that style of music: punch, saturation, glue and how loud it goes.");
    main.addAndMakeVisible (genreBox);
    learnBtn.onClick = [this]
    {
        const int ph = proc.engine.learnPhase.load();
        if (ph == 1 || ph == 2) { proc.cancelLearn(); learnMsg = "Stopped. Nothing changed."; }
        else { proc.startLearn(); learnMsg.clear(); }
    };
    pm::setHelp (learnBtn, "LEARN: press it, then play your drums. 8 bars to set INPUT, then 8 bars to set LOUDER so you hit the genre's target.");
    main.addAndMakeVisible (learnBtn);
    knob (inK, "inDb"); knob (lowCutK, "lowCut");

    // 2. PUNCH
    knob (kickK, "kickDb"); knob (kickHzK, "kickHz"); knob (crackK, "crackDb"); knob (airK, "airDb"); knob (atkK, "attack"); knob (susK, "sustain");

    main.addAndMakeVisible (view);
    pm::setHelp (view, "LOUDNESS VIEW: grey = your drums coming in, yellow = coming out, dashed line = the genre's target. Short-term LUFS, like a mastering meter.");

    // 3. SATURATE
    const char* typeHelp = "TYPE: TAPE, TUBE, CONSOLE (warm and smooth), TRANSISTOR, WARM, SOFT CLIP, HARD CLIP, DIODE (more edge), FUZZ, FOLD, CRUSH, RECTIFY (wild, keep them low).";
    const char* tIds[3] = { "type1", "type2", "type3" };
    for (int b = 0; b < 3; ++b)
    {
        for (int t = 0; t < kNumTypes; ++t) typeBoxes[(size_t) b].addItem (typeName (t), t + 1);
        combo (typeBoxes[(size_t) b], tIds[b], typeHelp);
    }
    knob (d1K, "drive1"); knob (d2K, "drive2"); knob (d3K, "drive3");
    const char* lIds[3] = { "lockLow", "lockMid", "lockHigh" };
    for (int b = 0; b < 3; ++b) { lockBtns[(size_t) b].setButtonText ("LOCK"); toggle (lockBtns[(size_t) b], lIds[b], "LOCK: RANDOMIZE leaves this band alone."); }
    randBtn.onClick = [this] { proc.randomizeDrive(); };
    pm::setHelp (randBtn, "RANDOMIZE: a new saturation type and amount for every band that isn't locked. Press until it sounds right.");
    main.addAndMakeVisible (randBtn);
    knob (mixK, "satMix"); knob (xLowK, "xLow"); knob (xHighK, "xHigh");
    toggle (subBtn, "subSafe", "SUB SAFE: keeps the deep sub (below 90 Hz) clean and mono, however hard you drive the low band.");

    // 4. GLUE
    toggle (glueOnBtn, "glueOn", "GLUE ON: the bus compressor that pulls the kit together.");
    knob (thrK, "thr"); knob (ratioK, "ratio"); knob (gAtkK, "glueAtk"); knob (gRelK, "glueRel"); knob (scK, "scHp"); knob (makeK, "makeup");

    // 5. LOUDNESS
    knob (smashK, "smash"); knob (louderK, "louder"); knob (clipK, "clip"); knob (ceilK, "ceiling");

    licPanel = std::make_unique<pm::LicencePanel> (proc.licence);
    licPanel->onClose = [this] { showLicence (false); };
    main.addChildComponent (*licPanel);

    Component::SafePointer<PM69AudioProcessorEditor> safeThis (this);
    proc.onPresetChanged = [safeThis] { MessageManager::callAsync ([safeThis] { if (safeThis != nullptr) safeThis->refreshPreset(); }); };
    refreshPreset();
    layout();
    updateLicence();
    setResizable (true, true);
    setResizeLimits (W * 6 / 10, H * 6 / 10, W * 3 / 2, H * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setSize (W, H);
    startTimerHz (30);
}

PM69AudioProcessorEditor::~PM69AudioProcessorEditor()
{
    proc.onPresetChanged = nullptr;
    main.removeMouseListener (this);
    setLookAndFeel (nullptr);
    if (--openEditors == 0 || &LookAndFeel::getDefaultLookAndFeel() == &lnf)
    {
        LookAndFeel::setDefaultLookAndFeel (nullptr); Typeface::clearTypefaceCache();
        openEditors = 0;
    }
}

void PM69AudioProcessorEditor::knob (pm::KnobBox& k, const char* id) { main.addAndMakeVisible (k); sa.push_back (std::make_unique<SA> (proc.apvts, id, k.s)); }
void PM69AudioProcessorEditor::combo (ComboBox& c, const char* id, const String& help) { pm::setHelp (c, help); main.addAndMakeVisible (c); ca.push_back (std::make_unique<CA> (proc.apvts, id, c)); }
void PM69AudioProcessorEditor::toggle (TextButton& b, const char* id, const String& help) { b.setClickingTogglesState (true); pm::setHelp (b, help); main.addAndMakeVisible (b); ba.push_back (std::make_unique<BA> (proc.apvts, id, b)); }

void PM69AudioProcessorEditor::layout()
{
    compareBtn.setBounds (836, 12, 158, 28);
    licBtn.setBounds (1000, 10, 150, 30); bypassBtn.setBounds (1160, 10, 102, 30);
    prevBtn.setBounds (800, 54, 32, 30); presetBtn.setBounds (836, 54, 310, 30); nextBtn.setBounds (1150, 54, 32, 30); saveBtn.setBounds (1188, 54, 74, 30);

    boxes[0] = { 18, 100, 300, 300 };     // genre
    boxes[1] = { 328, 100, 400, 300 };    // punch
    boxes[2] = { 738, 100, 524, 300 };    // loudness view
    boxes[3] = { 18, 410, 620, 290 };     // saturate
    boxes[4] = { 648, 410, 300, 290 };    // glue
    boxes[5] = { 958, 410, 304, 290 };    // loudness
    boxes[6] = { 18, 710, 1244, 40 };     // help

    auto b = boxes[0];
    genreBox.setBounds (b.getX() + 12, b.getY() + 42, b.getWidth() - 24, 32);
    learnBtn.setBounds (b.getX() + 12, b.getY() + 108, b.getWidth() - 24, 34);
    inK.setBounds (b.getX() + 20, b.getY() + 196, 120, 98); lowCutK.setBounds (b.getX() + 160, b.getY() + 196, 120, 98);

    b = boxes[1];
    int x = b.getX() + 6;
    for (auto* k : { &kickK, &kickHzK, &crackK, &airK }) { k->setBounds (x, b.getY() + 38, 96, 100); x += 97; }
    atkK.setBounds (b.getX() + 6, b.getY() + 176, 96, 100); susK.setBounds (b.getX() + 103, b.getY() + 176, 96, 100);

    b = boxes[2];
    view.setBounds (b.getX() + 12, b.getY() + 40, b.getWidth() - 24, b.getHeight() - 52);

    b = boxes[3];
    juce::Component* drives[3] = { &d1K, &d2K, &d3K };
    for (int k = 0; k < 3; ++k)
    {
        const int bx = b.getX() + 12 + k * 130;
        typeBoxes[(size_t) k].setBounds (bx, b.getY() + 74, 124, 26);
        drives[k]->setBounds (bx, b.getY() + 104, 124, 98);
        lockBtns[(size_t) k].setBounds (bx + 32, b.getY() + 210, 60, 22);
    }
    const int rx = b.getX() + 412;
    randBtn.setBounds (rx, b.getY() + 40, 196, 40);
    mixK.setBounds (rx, b.getY() + 88, 96, 94); subBtn.setBounds (rx + 102, b.getY() + 120, 94, 28);
    xLowK.setBounds (rx, b.getY() + 188, 96, 94); xHighK.setBounds (rx + 100, b.getY() + 188, 96, 94);

    b = boxes[4];
    glueOnBtn.setBounds (b.getRight() - 64, b.getY() + 10, 52, 22);
    x = b.getX() + 6;
    for (auto* k : { &thrK, &ratioK, &gAtkK }) { k->setBounds (x, b.getY() + 36, 96, 94); x += 97; }
    x = b.getX() + 6;
    for (auto* k : { &gRelK, &scK, &makeK }) { k->setBounds (x, b.getY() + 136, 96, 94); x += 97; }

    b = boxes[5];
    x = b.getX() + 6;
    for (auto* k : { &smashK, &louderK, &clipK }) { k->setBounds (x, b.getY() + 36, 96, 94); x += 98; }
    ceilK.setBounds (b.getX() + 6, b.getY() + 136, 96, 94);
}

void PM69AudioProcessorEditor::resized()
{
    main.setBounds (0, 0, W, H);
    main.setTransform (AffineTransform::scale ((float) getWidth() / (float) W));
    if (licPanel) licPanel->setBounds (0, 0, W, H);
}

void PM69AudioProcessorEditor::paint (Graphics& g) { g.fillAll (pm::black); }

void PM69AudioProcessorEditor::paintMain (Graphics& g)
{
    g.fillAll (pm::black);
    if (logo.isValid()) g.drawImage (logo, Rectangle<float> (20, 22, 290, 50), RectanglePlacement::xLeft | RectanglePlacement::yMid);
    g.setColour (Colour (0xff333333)); g.drawVerticalLine (326, 20, 76);
    g.setColour (Colours::white); g.setFont (Font (FontOptions (52.0f, Font::bold)));
    g.drawText ("PM69", 340, 18, 140, 60, Justification::centredLeft);
    g.setColour (pm::yellow); g.setFont (Font (FontOptions (19.0f, Font::bold)));
    g.drawText ("DRUM MASTER", 490, 22, 300, 24, Justification::centredLeft);
    g.setColour (Colours::white.withAlpha (0.8f)); g.setFont (Font (FontOptions (13.5f, Font::bold)));
    g.drawText ("PUNCH  |  SATURATE  |  GLUE  |  LOUDNESS", 490, 46, 330, 18, Justification::centredLeft);
    g.setColour (pm::grey); g.setFont (Font (FontOptions (12.5f)));
    g.drawText ("Pianoman Productions  |  Est. 1991", 490, 64, 300, 16, Justification::centredLeft);
    g.setFont (Font (FontOptions (11.0f, Font::bold)));
    g.drawText ("PRESET", 800, 40, 80, 12, Justification::left);
    g.setColour (Colour (0xff222222)); g.drawHorizontalLine (92, 18, 1262);

    static const char* titles[6] = { "1. GENRE", "2. PUNCH", "LOUDNESS VIEW", "3. SATURATE", "4. GLUE", "5. LOUDNESS" };
    for (int i = 0; i < 6; ++i)
    {
        auto b = boxes[(size_t) i];
        g.setColour (pm::panel); g.fillRoundedRectangle (b.toFloat(), 8.0f);
        g.setColour (pm::yellow); g.setFont (Font (FontOptions (16.0f, Font::bold)));
        g.drawText (titles[i], b.getX() + 12, b.getY() + 10, 300, 24, Justification::centredLeft);
    }
    auto label = [&] (int x, int y, const String& t, int w = 140, Colour c = pm::grey, float sz = 10.5f)
    { g.setColour (c); g.setFont (Font (FontOptions (sz, Font::bold))); g.drawText (t, x, y, w, 14, Justification::left); };
    auto meter = [&] (int x, int y, int w, const String& name, float db, float full)
    {
        label (x, y, name, 44);
        auto r = Rectangle<float> ((float) x + 46, (float) y + 3, (float) (w - 46 - 50), 8);
        g.setColour (Colour (0xff222222)); g.fillRect (r);
        g.setColour (Colours::orange); g.fillRect (r.withWidth (r.getWidth() * jlimit (0.0f, 1.0f, db / full)));
        label ((int) r.getRight() + 6, y, String (db, 1) + " dB", 48, Colours::white.withAlpha (0.8f));
    };
    // genre: target + learn
    {
        auto b = boxes[0];
        const int gsel = (int) val ("genre");
        label (b.getX() + 12, b.getY() + 82, "TARGET " + String ((int) genreTargetLufs (gsel)) + " LUFS (PM69 starting point)", 276, Colours::white.withAlpha (0.75f), 11.0f);
        const int ph = proc.engine.learnPhase.load();
        String status = learnMsg;
        if (ph == 1) status = "LISTENING (8 bars) - sets INPUT";
        else if (ph == 2) status = "MATCHING (8 bars) - sets LOUDER";
        else if (status.isEmpty()) status = "Press LEARN and play your drums";
        auto bar = Rectangle<float> ((float) b.getX() + 12, (float) b.getY() + 150, (float) b.getWidth() - 24, 5);
        g.setColour (Colour (0xff222222)); g.fillRect (bar);
        if (ph == 1 || ph == 2) { g.setColour (pm::yellow); g.fillRect (bar.withWidth (bar.getWidth() * proc.engine.learnProgress.load())); }
        label (b.getX() + 12, b.getY() + 162, status, 276, ph == 1 || ph == 2 ? pm::yellow : Colours::white.withAlpha (0.7f), 11.0f);
    }
    // punch: transient label
    {
        auto b = boxes[1];
        label (b.getX() + 212, b.getY() + 200, "TRANSIENTS", 180, Colours::white.withAlpha (0.7f), 11.5f);
        g.setColour (Colours::white.withAlpha (0.45f)); g.setFont (Font (FontOptions (11.0f)));
        g.drawFittedText ("ATTACK shapes the hit, SUSTAIN the tail. Kick, crack and air sit before the drive.", b.getX() + 212, b.getY() + 218, 176, 50, Justification::topLeft, 3, 0.9f);
    }
    // saturate: band headings
    {
        auto b = boxes[3];
        auto hz = [] (float v) { return v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String (roundToInt (v)) + " Hz"; };
        const String xl = hz (val ("xLow")), xh = hz (val ("xHigh"));
        const String nm[3] = { "LOW", "MID", "HIGH" }, rg[3] = { "below " + xl, xl + " to " + xh, "above " + xh };
        for (int k = 0; k < 3; ++k)
        {
            const int bx = b.getX() + 12 + k * 130;
            label (bx, b.getY() + 38, nm[k], 124, Colours::white, 13.0f);
            label (bx, b.getY() + 54, rg[k], 124);
        }
        label (b.getX() + 12, b.getY() + 252, "Each band: its own TYPE and DRIVE. Saturation runs at 2x for a cleaner top end.", 390, Colours::white.withAlpha (0.45f), 10.5f);
    }
    {
        auto b = boxes[4];
        meter (b.getX() + 12, b.getY() + 250, b.getWidth() - 24, "GR", proc.engine.glueGr.load(), 12.0f);
    }
    {
        auto b = boxes[5];
        meter (b.getX() + 112, b.getY() + 160, 180, "CLIP", proc.engine.clipDb.load(), 6.0f);
        meter (b.getX() + 112, b.getY() + 186, 180, "LIMIT", -proc.engine.limGr.load(), 6.0f);
        const bool cmp = val ("compare") > 0.5f;
        label (b.getX() + 112, b.getY() + 214, cmp ? "COMPARE: YOU HEAR THE DRY DRUMS" : "", 190, pm::yellow, 10.5f);
        label (b.getX() + 12, b.getY() + 252, "Nothing ever goes over the CEILING.", 280, Colours::white.withAlpha (0.45f), 10.5f);
    }
    // help
    {
        auto hb = boxes[6];
        g.setColour (Colour (0xff1a1a00)); g.fillRoundedRectangle (hb.toFloat(), 6.0f);
        g.setColour (pm::yellow.withAlpha (0.6f)); g.drawRoundedRectangle (hb.toFloat(), 6.0f, 1.0f);
        g.setColour (pm::yellow); g.setFont (Font (FontOptions (15.0f, Font::bold)));
        g.drawText ("HELP", hb.getX() + 12, hb.getY(), 50, hb.getHeight(), Justification::centredLeft);
        g.setColour (Colours::white); g.setFont (Font (FontOptions (13.5f)));
        g.drawFittedText (helpText.isEmpty() ? String ("Point at anything to see what it does. Quick start: put PM69 on your drum group, pick your GENRE, press LEARN and play 16 bars.") : helpText,
                          hb.getX() + 62, hb.getY() + 2, hb.getWidth() - 74, hb.getHeight() - 4, Justification::centredLeft, 2, 0.9f);
    }
}

void PM69AudioProcessorEditor::mouseEnter (const MouseEvent& e)
{
    for (auto* c = e.eventComponent; c != nullptr && c != &main; c = c->getParentComponent())
        if (c->getProperties().contains ("help"))
        {
            helpText = c->getProperties()["help"].toString();
            main.repaint (boxes[5]); return;
        }
}

void PM69AudioProcessorEditor::refreshPreset()
{
    String n = proc.presetName;
    if (proc.currentFactory >= 0 && proc.currentFactory < (int) factoryPresets().size()) n = String (factoryPresets()[(size_t) proc.currentFactory].category) + ":  " + n;
    else if (n != "Random") n = "USER:  " + n;
    presetBtn.setButtonText (n);
}

void PM69AudioProcessorEditor::showPresetMenu()
{
    PopupMenu m;
    const auto& f = factoryPresets();
    StringArray cats; for (auto& p : f) cats.addIfNotAlreadyThere (p.category);
    for (auto& c : cats)
    {
        PopupMenu sub;
        for (int i = 0; i < (int) f.size(); ++i) if (c == f[(size_t) i].category) sub.addItem (i + 1, f[(size_t) i].name, true, i == proc.currentFactory);
        m.addSubMenu (c, sub);
    }
    const auto user = proc.userPresets();
    PopupMenu um;
    for (int i = 0; i < user.size(); ++i) um.addItem (10000 + i, user[i].getFileNameWithoutExtension());
    if (user.isEmpty()) um.addItem (-1, "(none yet - press SAVE)", false);
    m.addSeparator(); m.addSubMenu ("USER", um);
    m.addItem (20000, "Open my presets folder");
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (presetBtn).withMinimumWidth (presetBtn.getWidth()),
        [this, user] (int r)
        {
            if (r >= 1 && r <= (int) factoryPresets().size()) proc.loadFactory (r - 1);
            else if (r >= 10000 && r < 20000) proc.loadUser (user[r - 10000]);
            else if (r == 20000) { auto d = PM69AudioProcessor::userFolder(); d.createDirectory(); d.startAsProcess(); }
            refreshPreset();
        });
}

void PM69AudioProcessorEditor::stepPreset (int dir)
{
    const int nf = (int) factoryPresets().size();
    const auto user = proc.userPresets();
    const int total = nf + user.size();
    int cur = proc.currentFactory;
    if (cur < 0) { cur = nf; for (int i = 0; i < user.size(); ++i) if (user[i].getFileNameWithoutExtension() == proc.presetName) cur = nf + i; }
    if (cur >= total) cur = 0;
    const int next = ((cur + dir) % total + total) % total;
    if (next < nf) proc.loadFactory (next); else proc.loadUser (user[next - nf]);
    refreshPreset();
}

void PM69AudioProcessorEditor::timerCallback()
{
    const int g = (int) val ("genre");
    if (genreBox.getSelectedItemIndex() != g) { syncingGenre = true; genreBox.setSelectedItemIndex (g, dontSendNotification); syncingGenre = false; }
    const int ph = proc.engine.learnPhase.load();
    if ((lastLearn == 1 || lastLearn == 2) && ph == 0 && learnMsg.isEmpty())
        learnMsg = "DONE: INPUT " + proc.apvts.getParameter ("inDb")->getCurrentValueAsText() + ", LOUDER " + proc.apvts.getParameter ("louder")->getCurrentValueAsText();
    lastLearn = ph;
    learnBtn.setButtonText (ph == 1 || ph == 2 ? "LEARNING " + String (roundToInt (proc.engine.learnProgress.load() * 100)) + " %  (click to stop)" : "LEARN");
    learnBtn.setToggleState (ph == 1 || ph == 2, dontSendNotification);
    const bool gOn = val ("glueOn") > 0.5f;
    for (auto* k : { &thrK, &ratioK, &gAtkK, &gRelK, &scK, &makeK }) k->setAlpha (gOn ? 1.0f : 0.35f);
    view.repaint();
    for (int i : { 0, 3, 4, 5 }) main.repaint (boxes[(size_t) i]);
    updateLicence();
}

void PM69AudioProcessorEditor::showLicence (bool show)
{
    licPanel->setBounds (0, 0, W, H);
    licPanel->setVisible (show);
    if (show) { licPanel->toFront (true); licPanel->email.grabKeyboardFocus(); }
}

void PM69AudioProcessorEditor::updateLicence()
{
    auto& lic = proc.licence;
    if (! lic.isLicensed() && ++licTicks >= 75) { licTicks = 0; lic.check(); }
    const bool on = lic.isLicensed();
    licBtn.setVisible (! on);
    if (! on)
    {
        licBtn.setButtonText (pm::LicencePanel::trialButtonText (lic));
        if (lic.trialOver() && ! licShownOnce) { licShownOnce = true; showLicence (true); }
    }
    else if (licPanel->isVisible() && licPanel->message.isEmpty()) showLicence (false);
    if (licPanel->isVisible()) licPanel->repaint();
}
