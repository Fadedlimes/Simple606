#include <array>
#include <cmath>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_core/juce_core.h>

#include "S116Theme.h"
#include "SkinManager.h"
#include "SilverLookAndFeel.h"
#include "S116Widgets.h"
#include "S116Layout.h"

#include "BinaryData.h"

using namespace S116;

class DummyProcessor : public juce::AudioProcessor
{
public:
    DummyProcessor() : juce::AudioProcessor (BusesProperties()) {}
    const juce::String getName() const override { return "Dummy"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}
};

static juce::AudioProcessorValueTreeState::ParameterLayout createParams()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("knob", "Knob", 0.0f, 1.0f, 0.5f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("mode", "Mode", juce::StringArray { "A", "B", "C" }, 0));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("toggle", "Toggle", false));
    return { params.begin(), params.end() };
}

//==============================================================================
// Debug-only bounds audit. Checks every parent/child pair:
//  - child bounds inside the parent
//  - no two siblings intersect
//  - a Label's text fits inside its own bounds
static double relativeLuminance (juce::Colour c)
{
    auto linear = [] (float x) { return x <= 0.04045f ? x / 12.92f : std::pow ((x + 0.055f) / 1.055f, 2.4f); };
    return 0.2126 * linear (c.getFloatRed()) + 0.7152 * linear (c.getFloatGreen()) + 0.0722 * linear (c.getFloatBlue());
}

static double contrastRatio (juce::Colour a, juce::Colour b)
{
    const double la = relativeLuminance (a), lb = relativeLuminance (b);
    return (juce::jmax (la, lb) + 0.05) / (juce::jmin (la, lb) + 0.05);
}

static juce::Colour compositeOver (juce::Colour fg, juce::Colour bg, float alpha)
{
    return juce::Colour::fromFloatRGBA (fg.getFloatRed() * alpha + bg.getFloatRed() * (1.0f - alpha),
                                        fg.getFloatGreen() * alpha + bg.getFloatGreen() * (1.0f - alpha),
                                        fg.getFloatBlue() * alpha + bg.getFloatBlue() * (1.0f - alpha),
                                        1.0f);
}

static juce::Font labelFont (const juce::Label& l)
{
    const auto style = l.getProperties().getWithDefault ("style", "caption").toString();
    float size = 13.0f, kern = 0.085f;
    if (style == "field" || style == "sub") { size = 12.0f; kern = 0.10f; }
    else if (style == "accent")
    {
        size = (float) (double) l.getProperties().getWithDefault ("captionSize", 13.0);
        kern = 0.085f;
    }
    return S116::skin().ui (size, kern);
}

static bool auditComponent (juce::Component& parent, const juce::String& labelIn, bool verbose)
{
    bool ok = true;
    const auto& kids = parent.getChildren();
    const auto parentBounds = parent.getLocalBounds();

    if (verbose)
        std::cout << "  " << labelIn << " " << parentBounds.getWidth() << "x" << parentBounds.getHeight() << std::endl;

    for (int i = 0; i < kids.size(); ++i)
    {
        auto* c = kids[i];
        const auto b = c->getBounds();
        const auto name = c->getName().isNotEmpty() ? c->getName() : juce::String ("child ") + juce::String (i);

        if (! parentBounds.contains (b))
        {
            std::cout << "  FAIL " << labelIn << " / " << name << " leaves parent: " << b.toString() << std::endl;
            ok = false;
        }

        if (auto* label = dynamic_cast<juce::Label*> (c))
        {
            const auto tw = S116::textWidth (labelFont (*label), label->getText());
            if (tw > (float) label->getWidth() + 0.5f)
            {
                std::cout << "  FAIL " << labelIn << " / " << name << " text width " << tw
                          << " > cell " << label->getWidth() << " (" << label->getText() << ")" << std::endl;
                ok = false;
            }
        }

        for (int j = i + 1; j < kids.size(); ++j)
        {
            if (b.intersects (kids[j]->getBounds()))
            {
                std::cout << "  FAIL " << labelIn << " / " << name << " overlaps "
                          << (kids[j]->getName().isNotEmpty() ? kids[j]->getName() : juce::String ("child ") + juce::String (j))
                          << " " << b.toString() << " vs " << kids[j]->getBounds().toString() << std::endl;
                ok = false;
            }
        }

        if (verbose)
            std::cout << "    " << name << " " << b.toString() << std::endl;

        if (! auditComponent (*c, name, verbose))
            ok = false;
    }

    return ok;
}

static bool auditFaderTickContrast (bool verbose)
{
    struct Entry { S116::ThemeId id; const char* name; };
    const Entry entries[] = {
        { S116::ThemeId::GraphiteRed, "Graphite" },
        { S116::ThemeId::JP8000Blue, "JP-8000 Blue" },
        { S116::ThemeId::ClassicSilver, "Classic Silver" },
        { S116::ThemeId::SH101Red, "SH-101 Red" },
        { S116::ThemeId::MetaphysicalBlack, "Metaphysical Black" }
    };

    bool ok = true;
    for (const auto& e : entries)
    {
        const auto t = S116::Theme::make (e.id);
        const auto tickTop = compositeOver (t.tick, t.panelTop, 0.9f);
        const auto tickBottom = compositeOver (t.tick, t.panelBottom, 0.9f);
        const auto ct = contrastRatio (tickTop, t.panelTop);
        const auto cb = contrastRatio (tickBottom, t.panelBottom);
        const bool pass = ct >= 3.0 && cb >= 3.0;
        if (verbose)
            std::cout << "TICK CONTRAST " << e.name << ": top " << juce::String (ct, 2)
                      << ":1, bottom " << juce::String (cb, 2) << ":1 "
                      << (pass ? "PASS" : "FAIL") << " (min 3.00:1)" << std::endl;
        ok = ok && pass;
    }
    return ok;
}

static bool auditLedIndicatorContrast (bool verbose)
{
    struct Entry { S116::ThemeId id; const char* name; juce::Colour base; };
    const Entry entries[] = {
        { S116::ThemeId::GraphiteRed, "Graphite", juce::Colour (0xffff3047) },
        { S116::ThemeId::JP8000Blue, "JP-8000 Blue", juce::Colour (0xffff3047) },
        { S116::ThemeId::ClassicSilver, "Classic Silver", juce::Colour (0xffff3047) },
        { S116::ThemeId::SH101Red, "SH-101 Red", juce::Colour (0xffff3047) },
        { S116::ThemeId::MetaphysicalBlack, "Metaphysical Black", juce::Colour (0xffff2a85) }
    };

    bool ok = true;
    for (const auto& e : entries)
    {
        auto t = S116::Theme::make (e.id);
        t.applyLed (e.base);
        const auto ratio = contrastRatio (t.ledOn, t.ledOff);
        const bool pass = ratio >= 3.0;
        if (verbose)
            std::cout << "LED INDICATOR CONTRAST " << e.name << ": on "
                      << t.ledOn.toDisplayString (false) << " vs off "
                      << t.ledOff.toDisplayString (false) << " = "
                      << juce::String (ratio, 2) << ":1 "
                      << (pass ? "PASS" : "FAIL") << " (min 3.00:1)" << std::endl;
        ok = ok && pass;
    }
    return ok;
}

// Step indicator on/off contrast (kit requirement, decision 4): ledOn vs ledOff
// must be >= 3:1 in all four chassis themes and all six LED colours.
// The dim-lit state (decision 3) is printed as ADVISORY: a pairwise 3:1 dim is
// only possible where off/lit >= 9:1 (see report), so it is not gated here.
static bool auditStepIndicatorContrast (bool verbose)
{
    struct ThemeEntry { S116::ThemeId id; const char* name; };
    const ThemeEntry themes[] = {
        { S116::ThemeId::GraphiteRed, "Graphite" },
        { S116::ThemeId::JP8000Blue, "JP-8000 Blue" },
        { S116::ThemeId::ClassicSilver, "Classic Silver" },
        { S116::ThemeId::SH101Red, "SH-101 Red" }
    };
    struct LedEntry { const char* name; juce::Colour base; };
    const LedEntry leds[] = {
        { "Red",    juce::Colour (0xffff3047) },
        { "Green",  juce::Colour (0xff39ff14) },
        { "Cyan",   juce::Colour (0xff00f5d4) },
        { "Violet", juce::Colour (0xffc084fc) },
        { "Amber",  juce::Colour (0xffff9e00) },
        { "Pink",   juce::Colour (0xffff2a85) }
    };

    bool ok = true;
    for (const auto& te : themes)
        for (const auto& le : leds)
        {
            auto t = S116::Theme::make (te.id);
            t.applyLed (le.base);
            const auto panel = t.panelTop.interpolatedWith (t.panelBottom, 0.5f);
            const auto off = t.ledOff, lit = t.ledOn;
            const auto dim = t.ledOn.overlaidWith (panel.withAlpha (0.45f));
            const double rOL = contrastRatio (off, lit);
            const double rOD = contrastRatio (off, dim);
            const double rDL = contrastRatio (dim, lit);
            const bool pass = rOL >= 3.0;                       // decision 4 gate
            const bool dimPossible = (rOL >= 9.0);              // decision 3 feasibility
            if (verbose)
                std::cout << "STEP INDICATOR " << te.name << " / " << le.name
                          << ": on/off " << juce::String (rOL, 2)
                          << " " << (pass ? "PASS" : "FAIL") << " (min 3.00:1)"
                          << "  [dim off/dim " << juce::String (rOD, 2)
                          << " dim/lit " << juce::String (rDL, 2)
                          << (dimPossible ? " dim-3:1-feasible" : " dim-3:1-impossible") << "]"
                          << std::endl;
            ok = ok && pass;
        }
    return ok;
}

// Off-state boundary: the 1 px edge outline vs the panel it sits on must be
// >= 3:1 in all four chassis themes x six LED colours. The outline is chosen by
// panel brightness (near-black on light panels, white on dark panels).
static bool auditStepOffBoundaryContrast (bool verbose)
{
    struct ThemeEntry { S116::ThemeId id; const char* name; };
    const ThemeEntry themes[] = {
        { S116::ThemeId::GraphiteRed, "Graphite" },
        { S116::ThemeId::JP8000Blue, "JP-8000 Blue" },
        { S116::ThemeId::ClassicSilver, "Classic Silver" },
        { S116::ThemeId::SH101Red, "SH-101 Red" }
    };
    struct LedEntry { const char* name; juce::Colour base; };
    const LedEntry leds[] = {
        { "Red", juce::Colour (0xffff3047) }, { "Green", juce::Colour (0xff39ff14) },
        { "Cyan", juce::Colour (0xff00f5d4) }, { "Violet", juce::Colour (0xffc084fc) },
        { "Amber", juce::Colour (0xffff9e00) }, { "Pink", juce::Colour (0xffff2a85) }
    };
    bool ok = true;
    for (const auto& te : themes)
        for (const auto& le : leds)
        {
            auto t = S116::Theme::make (te.id);
            t.applyLed (le.base);
            const auto panel = t.panelTop.interpolatedWith (t.panelBottom, 0.5f);
            const bool lightPanel = panel.getPerceivedBrightness() > 0.45f;
            const auto edge = lightPanel ? juce::Colour (0xff14171a) : juce::Colours::white;
            const double r = contrastRatio (edge, panel);
            const bool pass = r >= 3.0;
            if (verbose)
                std::cout << "STEP OFF-BOUNDARY " << te.name << " / " << le.name
                          << ": edge " << edge.toDisplayString (false) << " vs panel "
                          << panel.toDisplayString (false) << " = " << juce::String (r, 2)
                          << ":1 " << (pass ? "PASS" : "FAIL") << " (min 3.00:1)" << std::endl;
            ok = ok && pass;
        }
    return ok;
}

// Per-component LED override (v1.7, decision 4, simple version): the override
// changes only the lit lens / strip colour. Gate: on (override) vs off (ledOff)
// >= 3:1, and the off-state boundary edge vs panel >= 3:1, for every override
// colour on all four chassis themes. ledOff uses the kit default red LED base.
static bool auditLedOverrideContrast (bool verbose)
{
    struct ThemeEntry { S116::ThemeId id; const char* name; };
    const ThemeEntry themes[] = {
        { S116::ThemeId::GraphiteRed, "Graphite" },
        { S116::ThemeId::JP8000Blue, "JP-8000 Blue" },
        { S116::ThemeId::ClassicSilver, "Classic Silver" },
        { S116::ThemeId::SH101Red, "SH-101 Red" }
    };
    struct Override { const char* name; juce::Colour colour; };
    const Override overrides[] = {
        { "Mute red",        juce::Colour (0xffef4444) },
        { "Solo yellow",     juce::Colour (0xffeab308) },
        { "Transport go",    juce::Colour (0xff22c55e) },
        { "Accent orange",   juce::Colour (0xfff97316) },
        { "Pride pink",      juce::Colour (0xffff2a85) }
    };

    bool ok = true;
    for (const auto& te : themes)
    {
        auto t = S116::Theme::make (te.id);
        t.applyLed (juce::Colour (0xffff3047));            // kit default red base -> ledOff
        const auto panel = t.panelTop.interpolatedWith (t.panelBottom, 0.5f);
        const bool lightPanel = panel.getPerceivedBrightness() > 0.45f;
        const auto edge = lightPanel ? juce::Colour (0xff14171a) : juce::Colours::white;
        const double rBoundary = contrastRatio (edge, panel);
        const bool boundaryOk = rBoundary >= 3.0;
        if (verbose)
            std::cout << "LED-OVERRIDE BOUNDARY " << te.name << ": edge "
                      << edge.toDisplayString (false) << " vs panel " << panel.toDisplayString (false)
                      << " = " << juce::String (rBoundary, 2) << ":1 "
                      << (boundaryOk ? "PASS" : "FAIL") << " (min 3.00:1)" << std::endl;
        ok = ok && boundaryOk;

        for (const auto& o : overrides)
        {
            const double rOnOff = contrastRatio (o.colour, t.ledOff);
            const bool pass = rOnOff >= 3.0;
            if (verbose)
                std::cout << "LED-OVERRIDE " << te.name << " / " << o.name
                          << ": on " << o.colour.toDisplayString (false) << " vs off "
                          << t.ledOff.toDisplayString (false) << " = " << juce::String (rOnOff, 2)
                          << ":1 " << (pass ? "PASS" : "FAIL") << " (min 3.00:1)" << std::endl;
            ok = ok && pass;
        }
    }
    return ok;
}

// v1.7.1: the lit strip and lens vs the pixels directly around them. The strip
// sits in a 2 px dark bezel (v1.7.1) and the lens in its black bezel, so the
// "around" colour is the bezel; the strip/face ratio is printed as ADVISORY to
// show why the bezel was needed (face colours alone fail on mid/light chassis).
static bool auditLedSurroundingsContrast (bool verbose)
{
    struct ThemeEntry { S116::ThemeId id; const char* name; };
    const ThemeEntry themes[] = {
        { S116::ThemeId::GraphiteRed, "Graphite" },
        { S116::ThemeId::JP8000Blue, "JP-8000 Blue" },
        { S116::ThemeId::ClassicSilver, "Classic Silver" },
        { S116::ThemeId::SH101Red, "SH-101 Red" }
    };
    struct Col { const char* name; juce::Colour colour; };
    const Col cols[] = {
        { "Mute red", juce::Colour (0xffef4444) }, { "Solo yellow", juce::Colour (0xffeab308) },
        { "Transport go", juce::Colour (0xff22c55e) }, { "Accent orange", juce::Colour (0xfff97316) },
        { "Pride pink", juce::Colour (0xffff2a85) }, { "Default LED red", juce::Colour (0xffff3047) }
    };
    const juce::Colour bezel (0xff060607);              // the 2 px around the strip / lens
    bool ok = true;
    double lowest = 99.0;
    for (const auto& te : themes)
    {
        auto t = S116::Theme::make (te.id);
        for (const auto& c : cols)
        {
            const double rAround = contrastRatio (c.colour, bezel);   // strip & lens
            const double rFace   = contrastRatio (c.colour, t.btnTop); // advisory
            lowest = juce::jmin (lowest, rAround);
            const bool pass = rAround >= 3.0;
            if (verbose)
                std::cout << "LED-SURROUND " << te.name << " / " << c.name
                          << ": strip/lens vs bezel " << juce::String (rAround, 2)
                          << " " << (pass ? "PASS" : "FAIL") << " (min 3.00:1)"
                          << "  [strip vs face " << juce::String (rFace, 2) << " advisory]"
                          << std::endl;
            ok = ok && pass;
        }
    }
    if (verbose)
        std::cout << "LED-SURROUND LOWEST strip/lens vs bezel = " << juce::String (lowest, 2)
                  << ":1 (all colours, all chassis)" << std::endl;
    return ok;
}

// v1.7.1 pad contrast: face vs panel >= 1.5:1 (per-panel solver) and
// caption / key hint / lit caption vs the face >= 4.5:1, all four chassis.
static bool auditPadContrast (bool verbose)
{
    struct ThemeEntry { S116::ThemeId id; const char* name; };
    const ThemeEntry themes[] = {
        { S116::ThemeId::GraphiteRed, "Graphite" },
        { S116::ThemeId::JP8000Blue, "JP-8000 Blue" },
        { S116::ThemeId::ClassicSilver, "Classic Silver" },
        { S116::ThemeId::SH101Red, "SH-101 Red" }
    };
    bool ok = true;
    for (const auto& te : themes)
    {
        auto t = S116::Theme::make (te.id);
        const auto panel = t.panelTop.interpolatedWith (t.panelBottom, 0.5f);
        const bool lightPanel = panel.getPerceivedBrightness() > 0.45f;
        auto adjust = [&] (juce::Colour c)
        {
            auto okNow = [&] { return S116::contrastRatioOf (c, panel) >= 1.5f
                                    && S116::contrastRatioOf (S116::readableTextColour (c), c) >= 4.5f; };
            if (okNow()) return c;
            for (int i = 0; i < 24; ++i)
            {
                c = lightPanel ? c.interpolatedWith (juce::Colours::black, 0.15f)
                               : c.interpolatedWith (juce::Colours::white, 0.15f);
                if (okNow()) break;
            }
            return c;
        };
        const auto mid = adjust (t.capA).interpolatedWith (adjust (t.capB), 0.5f);
        const auto ink = S116::readableTextColour (mid);
        const double rFace = S116::contrastRatioOf (mid, panel);
        const double rText = S116::contrastRatioOf (ink, mid);
        const bool pass = rFace >= 1.5 && rText >= 4.5;
        if (verbose)
            std::cout << "PAD CONTRAST " << te.name << ": face/panel " << juce::String (rFace, 2)
                      << " caption/keyhint/lit " << juce::String (rText, 2) << " "
                      << (pass ? "PASS" : "FAIL") << " (face>=1.50, text>=4.50)" << std::endl;
        ok = ok && pass;
    }
    return ok;
}

static bool auditCompactTextWidths (bool verbose)
{
    struct Entry { const char* text; int width; };
    const Entry entries[] = { { "SAVE", 48 }, { "INIT", 48 }, { "CLR", 48 }, { "REST", 48 } };
    const auto f = S116::skin().ui (12.0f, 0.10f);
    bool ok = true;
    for (const auto& e : entries)
    {
        const auto tw = S116::textWidth (f, e.text);
        const bool pass = tw + 16.0f <= (float) e.width;
        if (verbose)
            std::cout << "COMPACT TEXT " << e.text << ": " << juce::String (tw, 1)
                      << " + 16 <= " << e.width << " " << (pass ? "PASS" : "FAIL") << std::endl;
        ok = ok && pass;
    }
    return ok;
}

//==============================================================================
class FaderCell : public juce::Component
{
public:
    explicit FaderCell (const juce::String& caption)
    {
        title.setText (caption, juce::dontSendNotification);
        S116::layout::styleCaption (title);
        title.setName ("TITLE");

        fader.setSliderStyle (juce::Slider::LinearVertical);
        fader.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        fader.setRange (0.0, 1.0, 0.01);
        fader.setValue (0.55, juce::dontSendNotification);
        fader.getProperties().set ("s116Fader", true);
        fader.setName ("FADER");

        rec.setButtonText ("REC");
        rec.setClickingTogglesState (true);
        rec.setToggleState (true, juce::dontSendNotification);
        rec.getProperties().set ("s116Compact", true);
        rec.setName ("REC");

        speed.setButtonText ("1x");
        speed.getProperties().set ("s116Compact", true);
        speed.setName ("1x");

        addAndMakeVisible (title);
        addAndMakeVisible (fader);
        addAndMakeVisible (rec);
        addAndMakeVisible (speed);
        setName ("FADER CELL " + caption);
    }

    void resized() override
    {
        auto area = getLocalBounds();
        title.setBounds (area.removeFromTop (16));

        auto buttons = area.removeFromBottom (68);
        rec.setBounds (buttons.removeFromTop (34));
        speed.setBounds (buttons);

        area.removeFromBottom (4);
        fader.setBounds (area);
    }

    juce::Label title;
    juce::Slider fader;
    juce::TextButton rec, speed;
};

class BankPanelPreview : public juce::Component
{
public:
    BankPanelPreview() : panel ("BANK A: VOICES & FINE TRIM")
    {
        panel.setCompactPadding (true);
        panel.setSubtitle ("SINE / TRI / BIPOLAR / NOISE");
        panel.setName ("BANK PANEL");
        addAndMakeVisible (panel);

        static const char* labels[] = { "SIN 1", "SIN 2", "SIN 3", "TRI", "PULSE", "LP NOISE" };
        for (int i = 0; i < 6; ++i)
        {
            trims[(size_t) i].setSliderStyle (juce::Slider::RotaryVerticalDrag);
            trims[(size_t) i].setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            trims[(size_t) i].setRange (0.0, 1.0, 0.01);
            trims[(size_t) i].setValue (0.5, juce::dontSendNotification);
            trims[(size_t) i].setName ("TRIM " + juce::String (i + 1));
            panel.addAndMakeVisible (trims[(size_t) i]);

            cells[(size_t) i] = std::make_unique<FaderCell> (labels[i]);
            panel.addAndMakeVisible (*cells[(size_t) i]);
        }

        setSize (426, 296);
    }

    void resized() override
    {
        panel.setBounds (getLocalBounds());
        auto a = panel.getContentArea();

        const int cellW = 68, cellGap = 2;
        const int cellTotal = 6 * cellW + 5 * cellGap;
        const int cellX = a.getX() + (a.getWidth() - cellTotal) / 2;
        const int cellY = a.getY() + 64;
        const int cellH = a.getHeight() - 64;

        for (int i = 0; i < 6; ++i)
        {
            const int x = cellX + i * (cellW + cellGap);
            S116::layout::placeBareKnob (trims[(size_t) i], x, a.getY(), cellW, 42);
            cells[(size_t) i]->setBounds (x, cellY, cellW, cellH);
        }
    }

    bool auditLayout (bool verbose) const
    {
        bool ok = auditComponent (const_cast<SectionPanel&> (panel), "BANK", verbose);
        const auto tf = S116::skin().ui (16.0f, 0.15f);
        const auto sf = S116::skin().ui (12.0f, 0.10f);
        const auto tw = S116::textWidth (tf, "BANK A: VOICES & FINE TRIM");
        const auto sw = S116::textWidth (sf, "SINE / TRI / BIPOLAR / NOISE");
        if (tw + sw + 24.0f > (float) panel.getWidth() - 12.0f)
        {
            std::cout << "  FAIL BANK title+subtitle do not fit: " << tw + sw + 24.0f
                      << " > " << panel.getWidth() - 12 << std::endl;
            ok = false;
        }

        for (int i = 0; i < 6; ++i)
        {
            const int knobCentre = trims[(size_t) i].getBounds().getCentreX();
            const int cellCentre = cells[(size_t) i]->getBounds().getCentreX();
            const bool aligned = knobCentre == cellCentre;
            if (verbose)
                std::cout << "  KNOB ALIGN " << (i + 1) << ": " << knobCentre
                          << " == " << cellCentre << " " << (aligned ? "PASS" : "FAIL") << std::endl;
            ok = ok && aligned;
        }

        return ok;
    }

    SectionPanel panel;
    std::array<juce::Slider, 6> trims;
    std::array<std::unique_ptr<FaderCell>, 6> cells;
};

static int upperRowHeight (int windowH)
{
    const int body = windowH - 84 - 24;
    return (int) ((float) (body - 10) * 0.485f);
}

static int lowerRowHeight (int windowH)
{
    const int body = windowH - 84 - 24;
    return body - 10 - upperRowHeight (windowH);
}

class MainComponent : public juce::Component
{
public:
    MainComponent (juce::AudioProcessorValueTreeState& apvts)
        : panel ("STANDARD PANEL"),
          compactPanel ("COMPACT PANEL"),
          knob (apvts, "knob", "KNOB"),
          bigKnob (apvts, "knob", "BIG", KnobCell::Options { KnobCell::Size::Big }),
          momentary ("MOM", false),
          toggle ("TOG", true),
          combo (apvts, "mode", "COMPACT PANEL MODE"),
          lcd ()
    {
        lcd.setLines ({ "LCD TEST", "1.00" });
        headerLcd.setLines ({ "DCO1 MORPH", "TRI-SAW" });
        headerLcd.setName ("HEADER LCD");
        header.setLogo ("S", "-", "106");
        compactPanel.setCompactPadding (true);
        compactPanel.setSubtitle ("24 / 4 / 4 + SUBTITLE");

        arrowNote.setText ("ARROWS 32x34 / TEXT 48 px", juce::dontSendNotification);
        S116::layout::styleField (arrowNote);
        arrowNote.setJustificationType (juce::Justification::centredLeft);
        arrowNote.setName ("ARROW NOTE");

        static const char* arrowTexts[] = { "<", ">", "<", ">" };
        for (int i = 0; i < 4; ++i)
        {
            arrows[(size_t) i].setButtonText (arrowTexts[i]);
            arrows[(size_t) i].getProperties().set ("s116Arrow", true);
            arrows[(size_t) i].setName ("ARROW " + juce::String (i + 1));
        }

        static const char* textLabels[] = { "SAVE", "INIT", "CLR", "REST" };
        for (int i = 0; i < 4; ++i)
        {
            compactTexts[(size_t) i].setButtonText (textLabels[i]);
            compactTexts[(size_t) i].getProperties().set ("s116Compact", true);
            compactTexts[(size_t) i].setName (juce::String (textLabels[i]) + " 48");
        }

        faderTitle.setText ("MOTION", juce::dontSendNotification);
        S116::layout::styleCaption (faderTitle);
        bareCaption.setText ("BARE KNOB", juce::dontSendNotification);
        S116::layout::styleCaption (bareCaption);
        accentText.setText ("ROOT: A2", juce::dontSendNotification);
        S116::layout::styleAccent (accentText);
        compactNote.setText ("COMPACT BUTTONS / 26 PX FACE", juce::dontSendNotification);
        S116::layout::styleField (compactNote);
        compactNote.setJustificationType (juce::Justification::centredLeft);

        buttonStatesLabel.setText ("BUTTON STATES (OFF / ON)", juce::dontSendNotification);
        S116::layout::styleField (buttonStatesLabel);
        buttonStatesLabel.setJustificationType (juce::Justification::centredLeft);
        buttonStatesLabel.setName ("BUTTON STATES");

        auto setupStateButton = [] (juce::TextButton& b, const juce::String& text,
                                    bool on, const juce::String& name)
        {
            b.setButtonText (text);
            b.setClickingTogglesState (true);
            b.setToggleState (on, juce::dontSendNotification);
            b.getProperties().set ("s116Compact", true);
            b.setName (name);
        };
        setupStateButton (recOff,   "REC", false, "REC OFF");
        setupStateButton (recOn,    "REC", true,  "REC ON");
        setupStateButton (speedOff, "1x",  false, "1x OFF");
        setupStateButton (speedOn,  "1x",  true,  "1x ON");

        fader.setSliderStyle (juce::Slider::LinearVertical);
        fader.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        fader.setRange (0.0, 1.0, 0.01);
        fader.setValue (0.62, juce::dontSendNotification);
        fader.getProperties().set ("s116Fader", true);

        bareKnob.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        bareKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        bareKnob.setRange (0.0, 1.0, 0.01);
        bareKnob.setValue (0.4, juce::dontSendNotification);
        bareKnob.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                                      juce::MathConstants<float>::pi * 2.8f, true);

        compactRec.setButtonText ("REC");
        compactRec.setClickingTogglesState (true);
        compactRec.setToggleState (true, juce::dontSendNotification);
        compactRec.getProperties().set ("s116Compact", true);

        compactSpeed.setButtonText ("1x");
        compactSpeed.getProperties().set ("s116Compact", true);

        addAndMakeVisible (chassis);
        addAndMakeVisible (header);
        addAndMakeVisible (panel);
        addAndMakeVisible (compactPanel);

        header.addAndMakeVisible (headerLcd);
        panel.setName ("STANDARD PANEL");
        compactPanel.setName ("COMPACT PANEL");
        header.setName ("HEADER BAR");
        panel.addAndMakeVisible (knob);
        panel.addAndMakeVisible (bigKnob);
        panel.addAndMakeVisible (momentary);
        panel.addAndMakeVisible (toggle);
        panel.addAndMakeVisible (combo);
        panel.addAndMakeVisible (lcd);
        panel.addAndMakeVisible (scope);
        compactPanel.addAndMakeVisible (faderTitle);
        compactPanel.addAndMakeVisible (fader);
        compactPanel.addAndMakeVisible (compactRec);
        compactPanel.addAndMakeVisible (compactSpeed);
        compactPanel.addAndMakeVisible (bareKnob);
        compactPanel.addAndMakeVisible (bareCaption);
        compactPanel.addAndMakeVisible (accentText);
        compactPanel.addAndMakeVisible (compactNote);
        compactPanel.addAndMakeVisible (buttonStatesLabel);
        compactPanel.addAndMakeVisible (recOff);
        compactPanel.addAndMakeVisible (recOn);
        compactPanel.addAndMakeVisible (speedOff);
        compactPanel.addAndMakeVisible (speedOn);
        compactPanel.addAndMakeVisible (arrowNote);
        for (auto& a : arrows)      compactPanel.addAndMakeVisible (a);
        for (auto& t : compactTexts) compactPanel.addAndMakeVisible (t);

        knob.setName ("KNOB"); bigKnob.setName ("BIG"); momentary.setName ("MOM");
        toggle.setName ("TOG"); combo.setName ("MODE"); lcd.setName ("LCD");
        scope.setName ("SCOPE"); fader.setName ("FADER"); faderTitle.setName ("MOTION");
        compactRec.setName ("REC"); compactSpeed.setName ("1x");
        bareKnob.setName ("BARE KNOB"); bareCaption.setName ("BARE CAPTION");
        accentText.setName ("ROOT ACCENT"); compactNote.setName ("COMPACT NOTE");
        buttonStatesLabel.setName ("BUTTON STATES");

        scope.setLabels ("TEST CRT // RED", "ZOOM 1.00x");
        setSize (1280, 820);
    }

    void resized() override
    {
        chassis.setBounds (getLocalBounds());
        header.setBounds (36, 14, getWidth() - 72, 72);
        headerLcd.setBounds (header.getWidth() - 176, 13, 160, 46);
        panel.setBounds (36, 100, 600, getHeight() - 136);
        compactPanel.setBounds (660, 100, getWidth() - 696, getHeight() - 136);

        auto a = panel.getContentArea();
        knob.setBounds (a.getX(), a.getY(), 120, knob.getIdealHeight());
        bigKnob.setBounds (a.getX() + 140, a.getY(), 140, bigKnob.getIdealHeight());
        momentary.setBounds (buttonBoundsFromFace ({ a.getX() + 300, a.getY() + 10, 100, 34 }));
        toggle.setBounds (buttonBoundsFromFace ({ a.getX() + 300, a.getY() + 60, 100, 34 }));
        combo.setBounds (a.getX() + 300, a.getY() + 120, 180, 52);
        lcd.setBounds (a.getX() + 300, a.getY() + 190, 180, 60);
        scope.setBounds (a.getX() + 300, a.getY() + 270, 200, 200);

        auto c = compactPanel.getContentArea();
        faderTitle.setBounds (c.getX() + 40, c.getY() + 20, 54, 16);
        fader.setBounds (c.getX() + 40, c.getY() + 40, 54, 240);
        compactRec.setBounds (c.getX() + 40, c.getY() + 288, 54, 34);
        compactSpeed.setBounds (c.getX() + 40, c.getY() + 326, 54, 34);

        S116::layout::placeBareKnob (bareKnob, c.getX() + 140, c.getY() + 40, 64, 42);
        bareCaption.setBounds (c.getX() + 120, c.getY() + 110, 104, 16);
        accentText.setBounds (c.getX() + 240, c.getY() + 40, 220, 16);
        compactNote.setBounds (c.getX() + 240, c.getY() + 88, 280, 16);

        buttonStatesLabel.setBounds (c.getX() + 40, c.getY() + 400, 300, 16);
        const int stateW = 54, stateGap = 6, stateY = c.getY() + 420;
        recOff.setBounds   (c.getX() + 40 + 0 * (stateW + stateGap), stateY, stateW, 34);
        recOn.setBounds    (c.getX() + 40 + 1 * (stateW + stateGap), stateY, stateW, 34);
        speedOff.setBounds (c.getX() + 40 + 2 * (stateW + stateGap), stateY, stateW, 34);
        speedOn.setBounds  (c.getX() + 40 + 3 * (stateW + stateGap), stateY, stateW, 34);

        arrowNote.setBounds (c.getX() + 40, c.getY() + 480, 368, 16);
        const int rowY = c.getY() + 500;
        int x = c.getX() + 40;
        for (auto& a : arrows)
        {
            a.setBounds (x, rowY, 32, 34);
            x += 32 + 6;
        }
        x += 6;
        for (auto& t : compactTexts)
        {
            t.setBounds (x, rowY, 48, 34);
            x += 48 + 6;
        }
    }

    bool auditLayout (bool verbose)
    {
        bool ok = auditComponent (panel, "STANDARD", verbose);
        ok = auditComponent (compactPanel, "COMPACT", verbose) && ok;
        ok = auditComponent (header, "HEADER", verbose) && ok;

        for (int i = 0; i < 4; ++i)
        {
            const auto& a = arrows[(size_t) i];
            const bool sizeOk = a.getWidth() == 32 && a.getHeight() == 34;
            if (verbose)
                std::cout << "  ARROW SIZE " << (i + 1) << ": "
                          << a.getWidth() << "x" << a.getHeight() << " "
                          << (sizeOk ? "PASS" : "FAIL") << std::endl;
            ok = ok && sizeOk;
        }

        return ok;
    }

private:
    ChassisBackground chassis;
    HeaderBar header;
    SectionPanel panel;
    SectionPanel compactPanel;
    KnobCell knob;
    KnobCell bigKnob;
    LedButton momentary;
    LedButton toggle;
    LabelledCombo combo;
    LcdText lcd;
    LcdText headerLcd;
    CrtScopeFrame scope;
    juce::Slider fader;
    juce::Label faderTitle;
    juce::TextButton compactRec, compactSpeed;
    juce::Slider bareKnob;
    juce::Label bareCaption;
    juce::Label accentText;
    juce::Label compactNote;
    juce::Label buttonStatesLabel;
    juce::TextButton recOff, recOn, speedOff, speedOn;
    juce::Label arrowNote;
    std::array<juce::TextButton, 4> arrows;
    std::array<juce::TextButton, 4> compactTexts;
};

class PreviewWindow : public juce::DocumentWindow
{
public:
    explicit PreviewWindow (const juce::String& title)
        : juce::DocumentWindow (title, juce::Colours::black, juce::DocumentWindow::allButtons) {}

    void closeButtonPressed() override
    {
        juce::MessageManager::getInstance()->stopDispatchLoop();
    }
};

// ==============================================================================
// --steps preview: 3 rows x 16 step toggles (34x34) in 72 px columns.
// Shows the GATE / ACC / SLIDE rows, a lit / dim / off mix, the column-centre
// guide, and prints the on/off/dim contrast for every chassis theme x LED colour.
// ==============================================================================
class StepRowPreview : public juce::Component
{
public:
    StepRowPreview()
    {
        static const char* rowNames[] = { "GATE", "ACC", "SLIDE" };
        for (int r = 0; r < 3; ++r)
        {
            rowLabels[(size_t) r].setText (rowNames[r], juce::dontSendNotification);
            S116::layout::styleField (rowLabels[(size_t) r]);
            rowLabels[(size_t) r].getProperties().set ("s116Size", 14.0f);
            rowLabels[(size_t) r].setJustificationType (juce::Justification::centredRight);
            rowLabels[(size_t) r].setName (juce::String (rowNames[r]) + " LABEL");
            addAndMakeVisible (rowLabels[(size_t) r]);

            for (int c = 0; c < 16; ++c)
            {
                auto& b = steps[(size_t) r][(size_t) c];
                b.setButtonText ("");
                b.setClickingTogglesState (true);
                b.getProperties().set ("s116Step", true);
                // a deterministic lit / dim / off mix so the three states are visible
                const int state = (c + r * 3) % 7;
                b.setToggleState (state < 3, juce::dontSendNotification);
                b.setName ("STEP r" + juce::String (r) + " c" + juce::String (c));
                addAndMakeVisible (b);
            }
        }
        setSize (1244, 260);
    }

    void resized() override
    {
        const int colW = 72, rowH = 44, labelW = 64, x0 = 24, y0 = 24;
        for (int r = 0; r < 3; ++r)
        {
            const int y = y0 + r * rowH;
            rowLabels[(size_t) r].setBounds (x0, y + 9, labelW, 20);
            for (int c = 0; c < 16; ++c)
                S116::layout::placeStepButton (steps[(size_t) r][(size_t) c],
                                               x0 + labelW + c * colW, y + 5, colW);
        }
    }

    void paint (juce::Graphics& g) override
    {
        const int colW = 72, rowH = 44, labelW = 64, x0 = 24, y0 = 24;
        // column-centre guide down the first row
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        for (int c = 0; c < 16; ++c)
        {
            const int cx = x0 + labelW + c * colW + colW / 2;
            g.drawLine ((float) cx, (float) y0, (float) cx, (float) (y0 + 3 * rowH), 1.0f);
        }
    }

    bool audit (bool verbose)
    {
        bool ok = true;
        const int colW = 72, x0 = 24, labelW = 64;
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 16; ++c)
            {
                const auto& b = steps[(size_t) r][(size_t) c];
                const int colX = x0 + labelW + c * colW;
                const int cx = b.getBounds().getCentreX();
                const int colCentre = colX + colW / 2;
                const bool sizeOk = b.getWidth() == 34 && b.getHeight() == 34;
                const bool centreOk = (cx == colCentre);
                if (verbose && (! sizeOk || ! centreOk))
                    std::cout << "  STEP r" << r << " c" << c << " size "
                              << b.getWidth() << "x" << b.getHeight() << " "
                              << (sizeOk ? "PASS" : "FAIL") << " centre "
                              << cx << " vs " << colCentre << " "
                              << (centreOk ? "PASS" : "FAIL") << std::endl;
                ok = ok && sizeOk && centreOk;
            }

        // explicit column-16 centre check (the last column must fit and align)
        {
            const int colW = 72, x0 = 24, labelW = 64, c = 15;
            const int colX = x0 + labelW + c * colW;
            const int colCentre = colX + colW / 2;
            bool col16Ok = true;
            for (int r = 0; r < 3; ++r)
            {
                const auto& b = steps[(size_t) r][(size_t) c];
                const bool fits = b.getBounds().getRight() <= getWidth();
                const bool centre = (b.getBounds().getCentreX() == colCentre);
                if (verbose)
                    std::cout << "  COLUMN 16 r" << r << " centre "
                              << b.getBounds().getCentreX() << " vs " << colCentre << " "
                              << (centre ? "PASS" : "FAIL") << " fits "
                              << b.getBounds().getRight() << " <= " << getWidth() << " "
                              << (fits ? "PASS" : "FAIL") << std::endl;
                col16Ok = col16Ok && fits && centre;
            }
            if (verbose)
                std::cout << "  COLUMN 16: " << (col16Ok ? "PASS" : "FAIL") << std::endl;
            ok = ok && col16Ok;
        }
        return ok;
    }

private:
    std::array<juce::Label, 3> rowLabels;
    std::array<std::array<StepButton, 16>, 3> steps;
};

// ==============================================================================
// --type preview: text legibility variants on three theme surfaces.
// ==============================================================================
class TypePreviewComponent : public juce::Component
{
public:
    TypePreviewComponent()
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
        printReport();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff0b0c0e));

        const ThemeId ids[] = { ThemeId::ClassicSilver, ThemeId::GraphiteRed, ThemeId::MetaphysicalBlack };
        for (int ti = 0; ti < 3; ++ti)
        {
            auto t = Theme::make (ids[ti]);
            t.applyLed (juce::Colour (0xffff2d55));

            const int rowY = 16 + ti * 312;
            auto row = juce::Rectangle<int> (16, rowY, 1568, 304);
            g.setGradientFill (juce::ColourGradient::vertical (t.chassisTop, row.getY(),
                                                               t.chassisBottom, row.getBottom()));
            g.fillRoundedRectangle (row.toFloat(), 8.0f);
            g.setColour (t.btnRing);
            g.drawRoundedRectangle (row.toFloat(), 8.0f, 1.0f);

            g.setColour (S116::readableTextColour (t.chassisTop));
            g.setFont (S116::skin().ui (16.0f, 0.10f));
            g.drawText (t.name, row.getX() + 12, row.getY() + 4, 300, 18,
                        juce::Justification::centredLeft, false);

            for (int vi = 0; vi < 5; ++vi)
                drawCard (g, t, row.getX() + 20 + vi * 312, row.getY() + 26, 300, 268, vi);
        }
    }

private:
    struct Variant
    {
        const char* name;
        bool shadow;
        float capSize;
        float fieldSize;
        float capKern;
        float fieldKern;
        bool autoColour;
    };

    static const Variant& variant (int i)
    {
        static const Variant variants[] = {
            { "A  CURRENT",        true,  13.0f, 12.0f, 0.085f, 0.10f, false },
            { "B  NO SHADOW",      false, 13.0f, 12.0f, 0.085f, 0.10f, false },
            { "C  B + 14 PX",      false, 14.0f, 14.0f, 0.085f, 0.10f, false },
            { "D  C + NO KERN",    false, 14.0f, 14.0f, 0.0f,   0.0f,  false },
            { "E  D + AUTO INK",   false, 14.0f, 14.0f, 0.0f,   0.0f,  true  }
        };
        return variants[(size_t) juce::jlimit (0, 4, i)];
    }

    static juce::Colour inkFor (juce::Colour base, juce::Colour surface, bool autoColour)
    {
        return autoColour ? S116::readableTextColour (surface) : base;
    }

    static float minContrast (juce::Colour ink, juce::Colour a, juce::Colour b)
    {
        return juce::jmin (S116::contrastRatioOf (ink, a), S116::contrastRatioOf (ink, b));
    }

    static void drawText (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> r,
                          juce::Colour base, juce::Colour surface, float size, float kern,
                          bool shadow, bool autoColour, juce::Justification just)
    {
        const auto ink = inkFor (base, surface, autoColour);
        g.setFont (S116::skin().ui (size, kern));
        if (shadow) {
            g.setColour (juce::Colours::black);
            g.drawText (text, r.translated (0, -1), just, false);
        }
        g.setColour (ink);
        g.drawText (text, r, just, false);
    }

    static void drawSwatch (juce::Graphics& g, juce::Rectangle<int> r,
                            juce::Colour top, juce::Colour bottom, juce::Colour border)
    {
        g.setGradientFill (juce::ColourGradient::vertical (top, r.getY(), bottom, r.getBottom()));
        g.fillRoundedRectangle (r.toFloat(), 3.0f);
        g.setColour (border);
        g.drawRoundedRectangle (r.toFloat(), 3.0f, 1.0f);
    }

    void drawCard (juce::Graphics& g, const Theme& t, int x, int y, int w, int h, int vi)
    {
        const auto& v = variant (vi);
        auto panel = juce::Rectangle<int> (x, y, w, h);
        g.setGradientFill (juce::ColourGradient::vertical (t.panelTop, panel.getY(),
                                                           t.panelBottom, panel.getBottom()));
        g.fillRoundedRectangle (panel.toFloat(), 6.0f);
        g.setColour (t.btnRing);
        g.drawRoundedRectangle (panel.toFloat(), 6.0f, 1.0f);

        const auto titleInk = S116::readableTextColour (t.panelTop);
        g.setColour (titleInk);
        g.setFont (S116::skin().mono (10.0f));
        g.drawText (v.name, x + 10, y + 6, w - 20, 14, juce::Justification::centredLeft, false);

        const char* captions[] = { "MORPH", "PWM", "ENV MOD", "V1", "V2", "V3", "V4", "V5", "V6" };
        for (int i = 0; i < 9; ++i)
        {
            auto r = juce::Rectangle<int> (x + 12, y + 26 + i * 17, 64, 17);
            drawText (g, captions[i], r, t.caption, t.panelTop,
                      v.capSize, v.capKern, v.shadow, v.autoColour,
                      juce::Justification::centredLeft);
        }

        // 64 px cell check around ENV MOD
        g.setColour (t.rule);
        g.drawRect (x + 10, y + 24 + 2 * 17, 64, 19, 1);

        auto fieldR = juce::Rectangle<int> (x + 12, y + 184, 280, 17);
        drawText (g, "DELAY TIME / SYNC", fieldR, t.heading, t.panelTop,
                  v.fieldSize, v.fieldKern, v.shadow, v.autoColour,
                  juce::Justification::centredLeft);

        // Keyboard samples: OCTAVE on the octave plate, OCT - on a button,
        // C on a white key, C# on a black key. A/B keep the current sizes.
        const float kbSizes[] = { 9.0f, 11.0f, 9.5f, 8.5f };
        const int kbY = y + 208;
        const int kbW = 66, kbH = 32, kbGap = 4;
        struct Sample { const char* text; juce::Colour top, bottom, ink; float size; };
        const Sample samples[] = {
            { "OCTAVE", t.plateTop, t.plateBottom, t.heading,  v.capSize > 13.0f ? 14.0f : kbSizes[0] },
            { "OCT -",  t.btnTop,   t.btnBottom,   t.btnText,  v.capSize > 13.0f ? 14.0f : kbSizes[1] },
            { "C",      juce::Colour (0xfff8f9fb), juce::Colour (0xffd4d9e2), t.ruleDark, v.capSize > 13.0f ? 14.0f : kbSizes[2] },
            { "C#",     juce::Colour (0xff2c323c), juce::Colour (0xff181b21), t.caption, v.capSize > 13.0f ? 14.0f : kbSizes[3] }
        };
        for (int i = 0; i < 4; ++i)
        {
            auto r = juce::Rectangle<int> (x + 12 + i * (kbW + kbGap), kbY, kbW, kbH);
            drawSwatch (g, r, samples[i].top, samples[i].bottom, t.btnRing);
            drawText (g, samples[i].text, r.reduced (2), samples[i].ink, samples[i].top,
                      samples[i].size, v.capKern, false, v.autoColour,
                      juce::Justification::centred);
        }

        const auto capInk = inkFor (t.caption, t.panelTop, v.autoColour);
        const auto fldInk = inkFor (t.heading, t.panelTop, v.autoColour);
        const auto octInk = inkFor (t.heading, t.plateTop, v.autoColour);
        const auto btnInk = inkFor (t.btnText, t.btnTop, v.autoColour);
        const auto whiteInk = inkFor (t.ruleDark, juce::Colour (0xfff8f9fb), v.autoColour);
        const auto blackInk = inkFor (t.caption, juce::Colour (0xff2c323c), v.autoColour);

        const auto capC = minContrast (capInk, t.panelTop, t.panelBottom);
        const auto fldC = minContrast (fldInk, t.panelTop, t.panelBottom);
        const auto octC = minContrast (octInk, t.plateTop, t.plateBottom);
        const auto btnC = minContrast (btnInk, t.btnTop, t.btnBottom);
        const auto whiteC = minContrast (whiteInk, juce::Colour (0xfff8f9fb), juce::Colour (0xffd4d9e2));
        const auto blackC = minContrast (blackInk, juce::Colour (0xff2c323c), juce::Colour (0xff181b21));

        g.setColour (titleInk);
        g.setFont (S116::skin().mono (9.0f));
        g.drawText ("cap " + juce::String (capC, 1) + "  fld " + juce::String (fldC, 1)
                    + "  oct " + juce::String (octC, 1),
                    x + 10, y + 244, w - 20, 12, juce::Justification::centredLeft, false);
        g.drawText ("btn " + juce::String (btnC, 1) + "  C " + juce::String (whiteC, 1)
                    + "  C# " + juce::String (blackC, 1),
                    x + 10, y + 256, w - 20, 12, juce::Justification::centredLeft, false);
    }

    static float keywordWidth()
    {
        return S116::textWidth (S116::skin().ui (14.0f, 0.0f), "ENV MOD");
    }

    void printReport() const
    {
        std::cout << "TYPE ENV MOD @14/no kern: " << juce::String (keywordWidth(), 1)
                  << " px <= 64 " << (keywordWidth() <= 64.0f ? "PASS" : "FAIL") << std::endl;

        const ThemeId ids[] = { ThemeId::ClassicSilver, ThemeId::GraphiteRed, ThemeId::MetaphysicalBlack };
        for (auto id : ids)
        {
            auto t = Theme::make (id);
            t.applyLed (juce::Colour (0xffff2d55));
            for (int vi = 0; vi < 5; ++vi)
            {
                const auto& v = variant (vi);
                const auto capInk = inkFor (t.caption, t.panelTop, v.autoColour);
                const auto fldInk = inkFor (t.heading, t.panelTop, v.autoColour);
                const auto octInk = inkFor (t.heading, t.plateTop, v.autoColour);
                const auto btnInk = inkFor (t.btnText, t.btnTop, v.autoColour);
                const auto whiteInk = inkFor (t.ruleDark, juce::Colour (0xfff8f9fb), v.autoColour);
                const auto blackInk = inkFor (t.caption, juce::Colour (0xff2c323c), v.autoColour);
                std::cout << "TYPE " << t.name << " " << v.name
                          << " cap=" << juce::String (minContrast (capInk, t.panelTop, t.panelBottom), 2)
                          << " fld=" << juce::String (minContrast (fldInk, t.panelTop, t.panelBottom), 2)
                          << " oct=" << juce::String (minContrast (octInk, t.plateTop, t.plateBottom), 2)
                          << " btn=" << juce::String (minContrast (btnInk, t.btnTop, t.btnBottom), 2)
                          << " C=" << juce::String (minContrast (whiteInk, juce::Colour (0xfff8f9fb), juce::Colour (0xffd4d9e2)), 2)
                          << " C#=" << juce::String (minContrast (blackInk, juce::Colour (0xff2c323c), juce::Colour (0xff181b21)), 2)
                          << std::endl;
            }
        }
    }
};

// ==============================================================================
// --leds preview: the five Simple606 override colours on step toggles and M/S
// ledge buttons, plus the printed on/off and boundary/panel contrast table.
// ==============================================================================
class LedOverridePreview : public juce::Component
{
public:
    LedOverridePreview()
    {
        struct Row { const char* name; juce::Colour colour; const char* btn; };
        static const Row rows[] = {
            { "MUTE RED",      juce::Colour (0xffef4444), "M" },
            { "SOLO YELLOW",   juce::Colour (0xffeab308), "S" },
            { "TRANSPORT GO",  juce::Colour (0xff22c55e), "START" },
            { "ACCENT ORANGE", juce::Colour (0xfff97316), "ACC" },
            { "PRIDE PINK",    juce::Colour (0xffff2a85), "PRIDE" }
        };
        const int n = (int) (sizeof (rows) / sizeof (rows[0]));
        for (int r = 0; r < n; ++r)
        {
            rowLabels[(size_t) r].setText (rows[r].name, juce::dontSendNotification);
            S116::layout::styleField (rowLabels[(size_t) r]);
            rowLabels[(size_t) r].getProperties().set ("s116Size", 14.0f);
            rowLabels[(size_t) r].setJustificationType (juce::Justification::centredLeft);
            rowLabels[(size_t) r].setName ("ROW " + juce::String (r));
            addAndMakeVisible (rowLabels[(size_t) r]);

            auto& step = steps[(size_t) r];
            step.setButtonText ("");
            step.setClickingTogglesState (true);
            step.getProperties().set ("s116Step", true);
            step.getProperties().set ("s116LedOverride", (juce::int64) rows[r].colour.getARGB());
            step.setToggleState (true, juce::dontSendNotification);
            step.setName ("STEP " + juce::String (r));
            addAndMakeVisible (step);

            auto& btn = buttons[(size_t) r];
            btn.setButtonText (rows[r].btn);
            btn.setClickingTogglesState (true);
            btn.getProperties().set ("s116Compact", true);
            btn.getProperties().set ("s116LedOverride", (juce::int64) rows[r].colour.getARGB());
            btn.setToggleState (true, juce::dontSendNotification);
            btn.setName ("BTN " + juce::String (r));
            addAndMakeVisible (btn);

            offSteps[(size_t) r].setButtonText ("");
            offSteps[(size_t) r].setClickingTogglesState (true);
            offSteps[(size_t) r].getProperties().set ("s116Step", true);
            offSteps[(size_t) r].getProperties().set ("s116LedOverride", (juce::int64) rows[r].colour.getARGB());
            offSteps[(size_t) r].setToggleState (false, juce::dontSendNotification);
            offSteps[(size_t) r].setName ("OFFSTEP " + juce::String (r));
            addAndMakeVisible (offSteps[(size_t) r]);
        }
        setSize (560, 40 + n * 56);
    }

    void resized() override
    {
        const int n = (int) steps.size();
        const int x0 = 20, y0 = 20, rowH = 56;
        for (int r = 0; r < n; ++r)
        {
            const int y = y0 + r * rowH;
            rowLabels[(size_t) r].setBounds (x0, y + 6, 150, 20);
            S116::layout::placeStepButton (steps[(size_t) r], x0 + 160, y + 8, 40);
            S116::layout::placeStepButton (offSteps[(size_t) r], x0 + 220, y + 8, 40);
            S116::layout::placeButton (buttons[(size_t) r], x0 + 290, y + 11, 120);
        }
    }

private:
    std::array<juce::Label, 5> rowLabels;
    std::array<S116::StepButton, 5> steps, offSteps;
    std::array<juce::TextButton, 5> buttons;
};

// ==============================================================================
// --pad preview: eight PadButtons with caption + key hint; the first is lit to
// show the 120 ms trigger edge.
// ==============================================================================
class PadPreview : public juce::Component
{
public:
    PadPreview()
    {
        static const char* names[] = { "BASS DRUM", "SNARE", "CLAP", "CLOSED HAT",
                                       "OPEN HAT", "CYMBAL", "LOW TOM", "HIGH TOM" };
        static const char* keys[] = { "[A / 1]", "[S / 2]", "[D / 3]", "[F / 4]",
                                      "[G / 5]", "[Y / 6]", "[H / 7]", "[J / 8]" };
        for (int i = 0; i < 8; ++i)
        {
            pads[(size_t) i].setCaption (names[i]);
            pads[(size_t) i].setKeyHint (keys[i]);
            pads[(size_t) i].setName (juce::String (names[i]) + " PAD");
            addAndMakeVisible (pads[(size_t) i]);
        }
        pads[0].setToggleState (true, juce::dontSendNotification);   // lit (latched)
        pads[1].setState (juce::Button::buttonDown);                 // pressed + lit
        pads[2].setPreviewOver (true);                               // hover
        setSize (8 * 116 + 40, 210);
    }

    void resized() override
    {
        const int padW = 108, padH = 150, gap = 8, x0 = 20, y0 = 30;
        for (int i = 0; i < 8; ++i)
            pads[(size_t) i].setBounds (x0 + i * (padW + gap), y0, padW, padH);
    }

private:
    std::array<S116::PadButton, 8> pads;
};

static void saveSnapshot (juce::Component& c, const juce::String& path)
{
    const auto img = c.createComponentSnapshot (c.getLocalBounds());
    juce::PNGImageFormat png;
    juce::FileOutputStream fos (path);
    if (fos.openedOk())
        png.writeImageToStream (img, fos);
    std::cout << "SNAPSHOT " << path << " " << img.getWidth() << "x" << img.getHeight() << std::endl;
}

int main (int argc, char** argv)
{
    bool preview = false, bank = false, typePreview = false, stepsPreview = false;
    bool ledsPreview = false, padPreview = false;
    for (int i = 1; i < argc; ++i)
    {
        const juce::String arg (argv[i]);
        if (arg == "--preview") preview = true;
        if (arg == "--bank")    bank = true;
        if (arg == "--type")    typePreview = true;
        if (arg == "--steps")   stepsPreview = true;
        if (arg == "--leds")    ledsPreview = true;
        if (arg == "--pad")     padPreview = true;
    }

    juce::ScopedJuceInitialiser_GUI init;

    auto barlow = juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowCondensedBold_ttf,
                                                           BinaryData::BarlowCondensedBold_ttfSize);
    auto mono = juce::Typeface::createSystemTypefaceFor (BinaryData::ShareTechMonoRegular_ttf,
                                                         BinaryData::ShareTechMonoRegular_ttfSize);
    S116::skin().setTypefaces (barlow, mono);

    SilverLookAndFeel laf;
    S116::skin().setTheme (ThemeId::MetaphysicalBlack);
    S116::skin().setLedColour (juce::Colour (0xffff2a85));
    laf.applyTheme();

    const bool compactWidthOk = auditCompactTextWidths (true);

    if (ledsPreview)
    {
        S116::skin().setTheme (ThemeId::ClassicSilver);      // Simple606 default chassis
        S116::skin().setLedColour (juce::Colour (0xffff3047));
        laf.applyTheme();
        const bool overrideOk = auditLedOverrideContrast (true);
        const bool surroundOk = auditLedSurroundingsContrast (true);
        LedOverridePreview comp;
        comp.setLookAndFeel (&laf);
        comp.sendLookAndFeelChange();
        saveSnapshot (comp, "s116_leds_preview.png");
        std::cout << ((overrideOk && surroundOk) ? "LED-OVERRIDE AUDIT PASS" : "LED-OVERRIDE AUDIT FAIL") << std::endl;
        S116::skin().clearResources();
        return (overrideOk && surroundOk) ? 0 : 1;
    }

    if (padPreview)
    {
        struct Ch { S116::ThemeId id; const char* name; };
        const Ch chs[] = {
            { S116::ThemeId::GraphiteRed, "graphite" },
            { S116::ThemeId::JP8000Blue, "jp8000blue" },
            { S116::ThemeId::ClassicSilver, "classicsilver" },
            { S116::ThemeId::SH101Red, "sh101red" }
        };
        struct Led { juce::Colour colour; const char* name; };
        const Led leds[] = {
            { juce::Colour (0xffff3047), "red" },
            { juce::Colour (0xff39ff14), "green" },
            { juce::Colour (0xff00f5d4), "cyan" }
        };
        for (const auto& ch : chs)
            for (const auto& le : leds)
            {
                S116::skin().setTheme (ch.id);
                S116::skin().setLedColour (le.colour);
                laf.applyTheme();
                PadPreview comp;
                comp.setLookAndFeel (&laf);
                comp.sendLookAndFeelChange();
                saveSnapshot (comp, "s116_pad_" + juce::String (ch.name) + "_" + le.name + "_968x210.png");
            }
        const bool padOk = auditPadContrast (true);
        std::cout << (padOk ? "PAD PREVIEW PASS" : "PAD PREVIEW FAIL") << std::endl;
        S116::skin().clearResources();
        return padOk ? 0 : 1;
    }

    if (typePreview)
    {
        TypePreviewComponent typeComp;
        PreviewWindow window ("s116-ui v1.5.1 type preview");
        window.setContentNonOwned (&typeComp, true);
        window.setContentComponentSize (1600, 960);
        window.setVisible (true);
        window.toFront (true);
        std::cout << "Type preview. Close the window to exit." << std::endl;
        juce::MessageManager::getInstance()->runDispatchLoop();
        window.setVisible (false);
        S116::skin().clearResources();
        return 0;
    }

    if (stepsPreview)
    {
        const bool contrastOk = auditStepIndicatorContrast (true);
        const bool offBoundaryOk = auditStepOffBoundaryContrast (true);
        StepRowPreview stepComp;
        stepComp.setLookAndFeel (&laf);
        const bool layoutOk = stepComp.audit (true);
        std::cout << (layoutOk ? "STEP LAYOUT PASS" : "STEP LAYOUT FAIL") << std::endl;
        std::cout << (contrastOk ? "STEP CONTRAST PASS" : "STEP CONTRAST FAIL") << std::endl;
        std::cout << (offBoundaryOk ? "STEP OFF-BOUNDARY PASS" : "STEP OFF-BOUNDARY FAIL") << std::endl;

        PreviewWindow window ("s116-ui v1.6.1 step preview (3 x 16, 72 px columns)");
        window.setContentNonOwned (&stepComp, true);
        window.setContentComponentSize (1244, 260);
        window.setVisible (true);
        window.toFront (true);
        std::cout << "Step preview. Close the window to exit." << std::endl;
        juce::MessageManager::getInstance()->runDispatchLoop();
        window.setVisible (false);
        S116::skin().clearResources();
        return (layoutOk && contrastOk && offBoundaryOk) ? 0 : 1;
    }

    DummyProcessor processor;
    juce::AudioProcessorValueTreeState apvts (processor, nullptr, "PARAMS", createParams());

    if (bank)
    {
        struct Size { int h; const char* name; };
        const Size sizes[] = {
            { upperRowHeight (730), "1280x730 Bank A" },
            { lowerRowHeight (730), "1280x730 Bank B" },
            { upperRowHeight (820), "1280x820 Bank A" },
            { lowerRowHeight (820), "1280x820 Bank B" }
        };

        bool ok = compactWidthOk;
        for (const auto& size : sizes)
        {
            BankPanelPreview bankPreview;
            bankPreview.setSize (426, size.h);
            std::cout << "BANK " << size.name << " 426x" << size.h << std::endl;
            ok = bankPreview.auditLayout (true) && ok;
        }
        ok = auditFaderTickContrast (true) && ok;
        ok = auditLedIndicatorContrast (true) && ok;
        std::cout << (ok ? "BANK AUDIT PASS" : "BANK AUDIT FAIL") << std::endl;
        if (!ok)
            return 1;

        BankPanelPreview bankPreview;
        bankPreview.setLookAndFeel (&laf);
        bankPreview.setSize (426, upperRowHeight (820));

        PreviewWindow window ("S-116 Bank preview 426x340");
        window.setContentNonOwned (&bankPreview, true);
        window.setContentComponentSize (426, upperRowHeight (820));
        const int borderH = window.getHeight() - upperRowHeight (820);
        window.setResizable (true, true);
        window.setResizeLimits (window.getWidth(), upperRowHeight (730) + borderH,
                                window.getWidth(), lowerRowHeight (820) + borderH);
        window.setVisible (true);
        window.toFront (true);
        std::cout << "Bank preview. Resize height to 296..362; close the window to exit." << std::endl;
        juce::MessageManager::getInstance()->runDispatchLoop();
        window.setVisible (false);
        S116::skin().clearResources();
        return 0;
    }

    MainComponent comp (apvts);
    comp.setLookAndFeel (&laf);
    comp.sendLookAndFeelChange();

    PreviewWindow window ("s116-ui v1.5.1 preview");
    window.setContentNonOwned (&comp, true);
    window.setContentComponentSize (1280, 820);
    window.setVisible (true);
    window.toFront (true);

    std::cout << "S-116 theme: " << S116::skin().theme().name
              << " / LED " << S116::skin().theme().ledOn.toDisplayString (false)
              << " / panel " << S116::skin().theme().panelTop.toDisplayString (false)
              << std::endl;

    const bool layoutOk = comp.auditLayout (true) && compactWidthOk;
    std::cout << (layoutOk ? "PREVIEW LAYOUT PASS" : "PREVIEW LAYOUT FAIL") << std::endl;

    if (preview)
    {
        std::cout << "Preview mode. Close the window to exit." << std::endl;
        juce::MessageManager::getInstance()->runDispatchLoop();
        window.setVisible (false);
        S116::skin().clearResources();
        return 0;
    }

    // Non-interactive smoke test: paint once, then exit.
    juce::Timer::callAfterDelay (500, [] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
    juce::MessageManager::getInstance()->runDispatchLoop();
    window.setVisible (false);
    S116::skin().clearResources();
    return layoutOk ? 0 : 1;
}
