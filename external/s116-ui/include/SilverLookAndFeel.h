#pragma once
// ============================================================================
//  SilverLookAndFeel.h   S-116 UI kit
//
//  Draws: rotary knobs (cached body + live pointer), ledge/LED buttons,
//  dropdowns, LED value-readout labels, label styles, popup menus.
//
//  Per-component switches (set via component.getProperties()):
//    Slider  "body" (int)       -> knob body diameter (42 / 52 / 60 / 76)
//    Slider  "halo"  (int)      -> halo px around body (11 default, 34 in glyph rows)
//    Slider  "morph" (bool)     -> 5-stop waveform knob with glyph ring
//    Slider  "readoutW/H" (int) -> readout plate size; "bigReadout" (bool) for Aux knobs
//    Slider  "readoutRight" (bool) -> readout to the right of the knob (compact header use)
//    Button  "s116Arrow" (bool/int) -> compact arrow: 26 px face / 34 px component, no LED strip
//    Button  "s116Step" (bool)    -> step toggle: 34 x 34 component, one LED lens, no text
//    Button  "s116LedOverride" (int64 ARGB) -> v1.7: override only the lit lens / strip colour
//    Label   "readout" (bool)   -> draw as LED value plate (set automatically on slider text boxes)
//    Label   "style" ("caption" / "field" / "sub"), "captionSize" (float)
//
//  Dropdowns: by default the juce::LookAndFeel_V4 combo box is drawn with the
//  theme's colours (as used in the reference plugin). Define S116_LCD_COMBO=1 before including
//  this header (or via CMake) to draw the design's LCD plate with a red arrow instead.
// ============================================================================
#include "SkinManager.h"

#ifndef S116_LCD_COMBO
 #define S116_LCD_COMBO 0
#endif

class SilverLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SilverLookAndFeel() { applyTheme(); }

    /** Call after SkinManager::setTheme(), then editor.sendLookAndFeelChange(). */
    void applyTheme()
    {
        using namespace S116;
        const auto& t = skin().theme();
        setColour (juce::ComboBox::textColourId,        t.selText);
        setColour (juce::ComboBox::backgroundColourId,  t.selTop);
        setColour (juce::ComboBox::outlineColourId,     t.selOutline);
        setColour (juce::ComboBox::arrowColourId,       t.selArrow);
        setColour (juce::PopupMenu::backgroundColourId,            juce::Colour (0xff0e0f12));
        setColour (juce::PopupMenu::textColourId,                  t.selText);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, t.ledOff.brighter (0.2f));
        setColour (juce::PopupMenu::highlightedTextColourId,       juce::Colours::white);
        setColour (juce::Label::textColourId,           t.caption);
        setColour (juce::TextButton::textColourOffId,   t.btnText);
        setColour (juce::TextButton::textColourOnId,    t.btnText);
    }

    // ------------------------------------------------------------------ knobs
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        using namespace S116;
        const auto& t = skin().theme();

        const bool morph = (bool) s.getProperties().getWithDefault ("morph", false);
        const int  halo  = (int)  s.getProperties().getWithDefault ("halo", (int) kTickMargin);
        const int  T     = juce::jmin (w, h);
        const int  body  = T - 2 * halo;
        if (body < 8) return;

        const juce::Rectangle<float> sq ((float) x + ((float) w - (float) T) * 0.5f,
                                         (float) y + ((float) h - (float) T) * 0.5f, (float) T, (float) T);

        // 1) cached body, ticks, cap, glyphs
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (skin().getKnobBase (body, morph, halo), sq);

        // 2) live pointer (3px, red LED glow) - sits on the cap, which is 2px above body centre
        const float a  = startAngle + pos * (endAngle - startAngle);
        const float r  = (float) body * 0.5f;
        const float cx = sq.getCentreX(), cy = sq.getCentreY() - 2.0f;
        const float inset = std::round ((float) body * 0.095f);
        const float top = inset + 1.5f, len = (float) body * 0.28f;
        const float dx = std::sin (a), dy = -std::cos (a);

        juce::Path p;
        p.startNewSubPath (cx + dx * (r - top),        cy + dy * (r - top));
        p.lineTo          (cx + dx * (r - top - len),  cy + dy * (r - top - len));

        g.setColour (t.pointerGlow.withMultipliedAlpha (0.45f));
        g.strokePath (p, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (t.pointer);
        g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // ---------------------------------------------------------------- faders
    /** Opt-in vertical fader, enabled with slider.getProperties().set ("s116Fader", true).
        Draws a recessed slot, matte cap, ticks and an LED value lane. Not used by
        existing Simple116 faders unless they opt in. */
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (style != juce::Slider::LinearVertical
            || ! (bool) s.getProperties().getWithDefault ("s116Fader", false))
        {
            juce::LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos,
                                                    minSliderPos, maxSliderPos, style, s);
            return;
        }

        const auto& t = S116::skin().theme();
        const juce::Rectangle<float> b ((float) x, (float) y, (float) width, (float) height);
        if (b.getWidth() < 20.0f || b.getHeight() < 48.0f) return;

        const float cx = b.getCentreX();
        const float slotW = 4.0f;
        const float slotTop = b.getY() + 4.0f, slotBot = b.getBottom() - 4.0f;
        const juce::Rectangle<float> slot (cx - slotW * 0.5f, slotTop, slotW, slotBot - slotTop);

        // recessed slot with a light left edge and dark right edge
        g.setColour (juce::Colour (0xff030405));
        g.fillRoundedRectangle (slot, 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawLine (slot.getX(), slotTop, slot.getX(), slotBot, 0.8f);
        g.setColour (juce::Colours::black.withAlpha (0.70f));
        g.drawLine (slot.getRight(), slotTop, slot.getRight(), slotBot, 0.8f);

        // tick marks: 11 positions, longer at the ends and the centre
        g.setColour (t.tick.withAlpha (0.9f));
        for (int i = 0; i < 11; ++i)
        {
            const float p = (float) i / 10.0f;
            const float ty = slotBot - p * (slotBot - slotTop);
            const float len = (i == 0 || i == 5 || i == 10) ? 6.0f : 4.0f;
            g.drawLine (cx - 8.0f, ty, cx - 8.0f - len, ty, 1.0f);
            g.drawLine (cx + 8.0f, ty, cx + 8.0f + len, ty, 1.0f);
        }

        const float halfCap = 18.0f;
        const float capCentreY = juce::jlimit (slotTop + halfCap, slotBot - halfCap, sliderPos);

        // LED lane on the right: off above, lit from the cap to the slot bottom
        const float laneX = b.getRight() - 6.0f;
        g.setColour (t.ledOff);
        g.fillRect (laneX, slotTop, 2.0f, slotBot - slotTop);
        const float litTop = juce::jlimit (slotTop, slotBot, capCentreY);
        g.setColour (t.ledOn.withAlpha (0.22f));
        g.fillRect (laneX - 2.0f, litTop, 6.0f, slotBot - litTop);
        g.setColour (t.ledOn);
        g.fillRect (laneX, litTop, 2.0f, slotBot - litTop);

        // matte cap, built like the knob cap
        const float capW = 20.0f, capH = 36.0f;
        const juce::Rectangle<float> cap (cx - capW * 0.5f, capCentreY - halfCap, capW, capH);
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.fillRoundedRectangle (cap.translated (0.0f, 3.0f).expanded (1.0f, 0.0f), 2.5f);
        g.setGradientFill (juce::ColourGradient (t.capA, cap.getX(), cap.getY(),
                                                 t.capB, cap.getX(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 2.5f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.22f),
                                                 cap.getX(), cap.getY(),
                                                 juce::Colours::transparentWhite,
                                                 cap.getX(), cap.getY() + 7.0f, false));
        g.fillRoundedRectangle (cap.reduced (1.0f), 2.0f);
        g.setColour (juce::Colour (0xff0a0b0d));
        g.drawRoundedRectangle (cap, 2.5f, 1.0f);

        // pointer line in the LED/pointer colour
        g.setColour (t.pointerGlow.withMultipliedAlpha (0.45f));
        g.fillRect (cap.getX() + 2.0f, capCentreY - 1.5f, cap.getWidth() - 4.0f, 3.0f);
        g.setColour (t.pointer);
        g.fillRect (cap.getX() + 3.0f, capCentreY - 0.75f, cap.getWidth() - 6.0f, 1.5f);
        g.setColour (juce::Colours::white);
        g.fillRect (cap.getX() + 5.0f, capCentreY - 0.5f, cap.getWidth() - 10.0f, 1.0f);
    }

    // ---------------------------------------------------------------- buttons
    static bool isCompactButton (const juce::Component& c)
    {
        return (bool) c.getProperties().getWithDefault ("s116Compact", false);
    }

    /** Opt-in compact arrow. Set "s116Arrow" to true (direction parsed from the button
        text "<" / ">") or to an int / string (-1 / "left", 1 / "right"). The component
        should be 32 x 34: the compact 26 px face plus the same insets as a compact button. */
    static int arrowDirection (const juce::Component& c)
    {
        const auto& props = c.getProperties();
        if (! props.contains ("s116Arrow")) return 0;

        const auto v = props["s116Arrow"];
        if (v.isInt() || v.isInt64() || v.isDouble())
            return ((int) v < 0) ? -1 : 1;

        if (v.isBool())
        {
            if (! (bool) v) return 0;
            if (auto* b = dynamic_cast<const juce::Button*> (&c))
            {
                const auto t = b->getButtonText().trim();
                if (t.startsWithChar ('<') || t.equalsIgnoreCase ("left")) return -1;
            }
            return 1;
        }

        if (v.isString())
        {
            const auto s = v.toString().trim();
            if (s.startsWithChar ('<') || s.equalsIgnoreCase ("left")) return -1;
            if (s == "0" || s.equalsIgnoreCase ("false") || s.isEmpty()) return 0;
            return 1;
        }

        return (bool) v ? 1 : 0;
    }

    static bool isArrowButton (const juce::Component& c)
    {
        return arrowDirection (c) != 0;
    }

    /** Opt-in step toggle. Set "s116Step" to true for a 34 x 34 component that draws a
        single LED lens (no text, no strip): off = ledOff, on = ledOn, with hover and
        pressed states. The face is the full component inset by 3 px on every side. */
    static bool isStepButton (const juce::Component& c)
    {
        return (bool) c.getProperties().getWithDefault ("s116Step", false);
    }

    /** Opt-in two-tone ring (v1.6.3). Set "s116Ring" to true for an unlit face
        with a 2 px ring: outer 1 px edge (near-black on light panels, white on
        dark) + inner 1 px ledOn. Used for "playing but not editing". */
    static bool isRingButton (const juce::Component& c)
    {
        return (bool) c.getProperties().getWithDefault ("s116Ring", false);
    }

    /** Standard face is 34 px; the opt-in compact / arrow face is 26 px. */
    static juce::Rectangle<float> faceOf (const juce::Component& c)
    {
        using namespace S116;
        if (isCompactButton (c) || isArrowButton (c))
            return c.getLocalBounds().toFloat()
                    .withTrimmedLeft (3.0f).withTrimmedRight (3.0f)
                    .withTrimmedTop (3.0f).withTrimmedBottom (5.0f);
        return c.getLocalBounds().toFloat()
                .withTrimmedLeft ((float) kBtnInsL).withTrimmedRight ((float) kBtnInsR)
                .withTrimmedTop ((float) kBtnInsT).withTrimmedBottom ((float) kBtnInsB);
    }

    /** Step toggle: a 34 x 34 component with one LED lens and no text.
        The lens is a rounded square inset 3 px on every side (28 x 28 face inside a
        34 x 34 component). Off = ledOff with a dark top line; on = ledOn with two soft
        glow layers; hover adds a white 0.05 overlay; pressed moves the lens down 2 px
        and adds a dark inner shadow, matching the ledge-button press. */
    static void drawStepButton (juce::Graphics& g, const juce::Button& b,
                                const S116::Theme& t, bool over, bool down)
    {
        const bool on = b.getToggleState();
        const bool pressed = down;   // inset only while actually pressed (not latched-on)
        const juce::Colour black (0xff060607);
        const juce::Colour onCol = S116::ledOverrideColour (b, t.ledOn);

        // The panel the step sits on chooses the boundary outline (off-state edge).
        const auto panel = t.panelTop.interpolatedWith (t.panelBottom, 0.5f);
        const bool lightPanel = panel.getPerceivedBrightness() > 0.45f;
        const juce::Colour edge = lightPanel ? juce::Colour (0xff14171a) : juce::Colours::white;

        auto full = b.getLocalBounds().toFloat();
        auto face = full.withTrimmedLeft (3.0f).withTrimmedRight (3.0f)
                        .withTrimmedTop (3.0f).withTrimmedBottom (3.0f);
        if (face.getWidth() < 8 || face.getHeight() < 8) return;

        const float rad = juce::jmin (4.0f, face.getWidth() * 0.25f, face.getHeight() * 0.25f);
        if (pressed) face.translate (0.0f, 2.0f);

        // raised ledge button: drop shadow, face, top highlight, bottom shade
        g.setColour (t.btnLedge.withAlpha (0.7f));
        g.fillRoundedRectangle (full.withTrimmedLeft (3).withTrimmedRight (3).translated (0.0f, 2.0f), rad + 1.0f);
        g.setColour (t.btnTop);
        g.fillRoundedRectangle (face, rad);
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path fp; fp.addRoundedRectangle (face, rad);
            g.reduceClipRegion (fp);
            // top highlight / bottom shade (raised shading, both states)
            g.setColour (juce::Colours::white.withAlpha (0.20f));
            g.fillRect (face.getX(), face.getY(), face.getWidth(), 1.0f);
            g.setGradientFill (juce::ColourGradient::vertical (
                juce::Colours::transparentBlack, face.getY(),
                black.withAlpha (0.35f), face.getBottom()));
            g.fillRect (face);
            if (pressed)
            {
                g.setColour (black.withAlpha (0.20f)); g.fillRect (face);
                g.setGradientFill (juce::ColourGradient::vertical (black.withAlpha (0.6f), face.getY(),
                                                                   juce::Colours::transparentBlack, face.getY() + 6.0f));
                g.fillRect (face);
            }
            else if (over)
            {
                g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRect (face);
            }
        }

        // 1 px boundary outline (off-state edge vs panel)
        g.setColour (edge);
        g.drawRoundedRectangle (face.withTrimmedLeft (1).withTrimmedTop (1), rad, 1.0f);

        // the lens (the only on/off difference)
        auto lens = face.withTrimmedLeft (4).withTrimmedRight (4).withTrimmedTop (4).withTrimmedBottom (4);
        g.setColour (black);
        g.fillRoundedRectangle (lens.expanded (1.0f), rad);
        g.setColour (on ? onCol : t.ledOff);
        g.fillRoundedRectangle (lens, rad - 1.0f);
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path fp; fp.addRoundedRectangle (lens, rad - 1.0f);
            g.reduceClipRegion (fp);
            if (on)
            {
                g.setColour (onCol.withAlpha (0.12f)); g.fillRoundedRectangle (lens.expanded (3.0f, 2.0f), rad);
                g.setColour (onCol.withAlpha (0.22f)); g.fillRoundedRectangle (lens.expanded (1.5f, 1.0f), rad);
                g.setGradientFill (juce::ColourGradient (
                    juce::Colours::white.withAlpha (0.18f), lens.getCentreX(), lens.getCentreY() - lens.getHeight() * 0.15f,
                    juce::Colours::transparentBlack, lens.getCentreX(), lens.getCentreY() + lens.getHeight() * 0.45f, true));
                g.fillRect (lens);
            }
            else
            {
                g.setColour (black.withAlpha (0.6f));
                g.fillRect (lens.getX(), lens.getY(), lens.getWidth(), 1.0f);
            }
        }
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                               bool over, bool down) override
    {
        const auto& t = S116::skin().theme();
        const bool on = b.getToggleState();
        const bool pressed = on || down;
        const bool arrow = isArrowButton (b);
        const bool compact = isCompactButton (b) || arrow;
        const juce::Colour black (0xff060607);

        if (isStepButton (b))
        {
            drawStepButton (g, b, t, over, down);
            return;
        }

        if (isRingButton (b) && ! on)
        {
            // unlit face + two-tone ring (outer edge by panel brightness, inner ledOn)
            const auto panel = t.panelTop.interpolatedWith (t.panelBottom, 0.5f);
            const bool lightPanel = panel.getPerceivedBrightness() > 0.45f;
            const juce::Colour edge = lightPanel ? juce::Colour (0xff14171a) : juce::Colours::white;
            auto face = b.getLocalBounds().toFloat().reduced (3.0f, 3.0f);
            if (down) face.translate (0.0f, 1.0f);
            g.setColour (t.btnLedge.withAlpha (0.6f)); g.fillRoundedRectangle (face.translated (0.0f, 2.0f), 4.0f);
            g.setColour (t.ledOff); g.fillRoundedRectangle (face, 4.0f);   // dark unlit face
            g.setColour (edge); g.drawRoundedRectangle (face.withTrimmedLeft (1).withTrimmedTop (1), 3.0f, 1.0f);
            g.setColour (t.ledOn); g.drawRoundedRectangle (face.withTrimmedLeft (2).withTrimmedTop (2), 3.0f, 1.0f);
            if (over) { g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (face, 4.0f); }
            return;
        }

        auto fullBounds = b.getLocalBounds().toFloat();
        int insetL = compact ? 3 : juce::jmin (3, (int) fullBounds.getWidth() / 8);
        int insetR = compact ? 3 : juce::jmin (3, (int) fullBounds.getWidth() / 8);
        int insetT = compact ? 3 : juce::jmin (3, (int) fullBounds.getHeight() / 8);
        int insetB = compact ? 5 : juce::jmin (6, (int) fullBounds.getHeight() / 6);
        auto face = fullBounds.withTrimmedLeft ((float) insetL).withTrimmedRight ((float) insetR)
                             .withTrimmedTop ((float) insetT).withTrimmedBottom ((float) insetB);

        if (face.getWidth() < 8 || face.getHeight() < 8) return;

        const float rad = juce::jmin (compact ? 4.0f : 6.0f, face.getWidth() * 0.25f, face.getHeight() * 0.25f);
        const float ledge = pressed ? 1.0f : (compact ? 2.0f : 3.0f);
        if (pressed) face.translate (0.0f, 2.0f);
        const auto ledgeR = face.translated (0.0f, ledge);

        // 3px ledge (outline / black ring / fill), then the face's own 2px black ring
        g.setColour (t.btnRing); g.fillRoundedRectangle (ledgeR.expanded (3.0f), rad + 3.0f);
        g.setColour (black);     g.fillRoundedRectangle (ledgeR.expanded (2.0f), rad + 2.0f);
        g.setColour (t.btnLedge);g.fillRoundedRectangle (ledgeR, rad);
        g.setColour (black);     g.fillRoundedRectangle (face.expanded (2.0f), rad + 2.0f);

        // face
        g.setColour (t.btnTop);
        g.fillRoundedRectangle (face, rad);

        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path fp; fp.addRoundedRectangle (face, rad);
            g.reduceClipRegion (fp);

            // bottom inset shade
            g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::transparentBlack, face.getBottom() - 8.0f,
                                                               juce::Colours::black.withAlpha (0.35f), face.getBottom()));
            g.fillRect (face);

            if (pressed)
            {
                g.setColour (juce::Colours::black.withAlpha (0.20f)); g.fillRect (face);
                g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::black.withAlpha (0.6f), face.getY(),
                                                                   juce::Colours::transparentBlack, face.getY() + 6.0f));
                g.fillRect (face);
            }
            else if (over)
            {
                g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRect (face);
            }
            // top edge highlight
            g.setColour (juce::Colours::white.withAlpha (0.2f));
            g.fillRect (face.getX(), face.getY(), face.getWidth(), 1.0f);
        }

        // Arrows are momentary and never show an LED strip.
        if (arrow) return;

        // LED strip: 3px tall. Standard face: inset 10px, 5px from top.
        // Compact face: inset 8px, 4px from top.
        if (face.getWidth() < 24 || face.getHeight() < 14) return;
        const float ledInset = compact ? 8.0f : 10.0f;
        const float ledTop = compact ? 4.0f : 5.0f;
        const juce::Rectangle<float> led (face.getX() + ledInset, face.getY() + ledTop,
                                          face.getWidth() - ledInset * 2.0f, 3.0f);
        const juce::Colour onCol = S116::ledOverrideColour (b, t.ledOn);
        // v1.7.1: recessed dark bezel (the lens already has one). The 2 px directly
        // above/below the strip is this bezel, so the lit strip clears 3:1 against
        // its surroundings on every chassis (face colours alone fail for red/yellow/
        // orange/pink on the mid and light chassis).
        g.setColour (black);
        g.fillRoundedRectangle (led.expanded (2.0f), 3.5f);
        if (on)
        {
            g.setColour (onCol.withAlpha (0.12f)); g.fillRoundedRectangle (led.expanded (5.0f, 4.0f), 4.0f);
            g.setColour (onCol.withAlpha (0.22f)); g.fillRoundedRectangle (led.expanded (2.5f, 2.0f), 3.0f);
        }
        g.setColour (on ? onCol : t.ledOff);
        g.fillRoundedRectangle (led, 1.5f);
        if (! on)
        {
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.fillRect (led.getX() + 1.0f, led.getY(), led.getWidth() - 2.0f, 1.0f);
        }
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down) override
    {
        if (isStepButton (b)) return;

        const auto& t = S116::skin().theme();
        const bool compact = isCompactButton (b) || isArrowButton (b);
        auto face = faceOf (b);
        if (b.getToggleState() || down) face.translate (0.0f, 2.0f);

        const bool lightFace = t.btnTop.interpolatedWith (t.btnBottom, 0.5f).getPerceivedBrightness() > 0.55f;
        const auto txt    = lightFace ? juce::Colour (0xff14171a) : t.btnText;
        const auto shadow = lightFace ? juce::Colours::white.withAlpha (0.7f) : juce::Colours::black;
        const float dy    = lightFace ? 1.0f : -1.0f;

        if (isArrowButton (b))
        {
            const int dir = arrowDirection (b);
            const auto c = face.getCentre();
            const float w = 3.5f, h = 4.5f;
            juce::Path p;
            if (dir < 0)
            {
                p.startNewSubPath (c.x + w, c.y - h);
                p.lineTo          (c.x - w, c.y);
                p.lineTo          (c.x + w, c.y + h);
            }
            else
            {
                p.startNewSubPath (c.x - w, c.y - h);
                p.lineTo          (c.x + w, c.y);
                p.lineTo          (c.x - w, c.y + h);
            }
            const juce::PathStrokeType stroke (1.6f, juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded);
            g.setColour (shadow);
            g.strokePath (p, stroke, juce::AffineTransform::translation (0.0f, dy));
            g.setColour (txt);
            g.strokePath (p, stroke);
            return;
        }

        const auto area = face.withTrimmedTop (compact ? 8.0f : 9.0f);
        g.setFont (S116::skin().ui (compact ? 12.0f : 14.0f, 0.10f));
        g.setColour (shadow); g.drawText (b.getButtonText(), area.translated (0.0f, dy), juce::Justification::centred, false);
        g.setColour (txt);    g.drawText (b.getButtonText(), area,                       juce::Justification::centred, false);
    }


    juce::Font getTextButtonFont (juce::TextButton& b, int) override
    {
        return S116::skin().ui ((isCompactButton (b) || isArrowButton (b)) ? 12.0f : 14.0f, 0.10f);
    }

    // -------------------------------------------------------------- dropdowns
    void drawComboBox (juce::Graphics& g, int w, int h, bool down, int, int, int, int, juce::ComboBox& box) override
    {
       #if ! S116_LCD_COMBO
        juce::LookAndFeel_V4::drawComboBox (g, w, h, down, 0, 0, 0, 0, box);
       #else
        const auto& t = S116::skin().theme();
        const juce::Rectangle<float> r (0.0f, 0.0f, (float) w, (float) h);
        const float alpha = box.isEnabled() ? 1.0f : 0.5f;

        g.setColour (t.selOutline.withMultipliedAlpha (alpha)); g.fillRoundedRectangle (r, 5.0f);
        const auto in = r.reduced (1.0f);
        g.setGradientFill (juce::ColourGradient::vertical (t.selTop, in.getY(), t.selBottom, in.getBottom()));
        g.fillRoundedRectangle (in, 4.0f);
        g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::black.withAlpha (0.85f), in.getY(),
                                                           juce::Colours::transparentBlack, in.getY() + 5.0f));
        g.fillRoundedRectangle (in, 4.0f);
        if (down) { g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (in, 4.0f); }

        juce::Path arrow;                                            // 8 x 6 triangle, 11px from right edge
        arrow.addTriangle ((float) w - 19.0f, 13.0f, (float) w - 11.0f, 13.0f, (float) w - 15.0f, 19.0f);
        g.setColour (t.selArrow.withMultipliedAlpha (alpha));
        g.fillPath (arrow);
       #endif
    }

    juce::Font getComboBoxFont (juce::ComboBox& box) override
    {
        // v1.6.2: honour an opt-in "s116Size" property (default 13, unchanged look).
        const double s = (double) box.getProperties().getWithDefault ("s116Size", 0.0);
        return S116::skin().mono (s > 0.0 ? (float) s : 13.0f);
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
        l->getProperties().set ("readout", true);
        l->setJustificationType (juce::Justification::centred);
        return l;
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (10, 1, box.getWidth() - 10 - 28, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setJustificationType (juce::Justification::centredLeft);
    }

    juce::Font getPopupMenuFont() override { return S116::skin().mono (20.0f); }

    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardHeight, int& w, int& h) override
    {
        juce::LookAndFeel_V4::getIdealPopupMenuItemSize (text, isSeparator, standardHeight, w, h);
        if (! isSeparator) h = juce::jmax (h, 30);
    }

    // ----------------------------------------------------------------- labels
    juce::Slider::SliderLayout getSliderLayout (juce::Slider& s) override
    {
        if (! s.isRotary())
            return juce::LookAndFeel_V4::getSliderLayout (s);

        const auto& p = s.getProperties();
        const bool right = (bool) p.getWithDefault ("readoutRight", false);
        if (! right && s.getTextBoxPosition() != juce::Slider::TextBoxBelow)
            return juce::LookAndFeel_V4::getSliderLayout (s);

        const int body = (int) p.getWithDefault ("body", 52);
        const int halo = (int) p.getWithDefault ("halo", 11);
        const int rw   = (int) p.getWithDefault ("readoutW", 54);
        const int rh   = (int) p.getWithDefault ("readoutH", 20);
        const int T    = body + 2 * halo;
        const auto b   = s.getLocalBounds();

        juce::Slider::SliderLayout l;
        if (right)                                              // header master knob: readout to the right of the knob
        {
            l.sliderBounds  = { 0, (b.getHeight() - T) / 2, T, T };
            l.textBoxBounds = { T - 6, (b.getHeight() - rh) / 2, rw, rh };
        }
        else                                                    // readout plate below the knob body
        {
            const int gap = halo > 11 ? 18 : 13;
            l.sliderBounds  = { (b.getWidth() - T) / 2, 0, T, T };
            l.textBoxBounds = { (b.getWidth() - rw) / 2, T / 2 + body / 2 + gap, rw, rh };
        }
        return l;
    }

    void drawLabel (juce::Graphics& g, juce::Label& l) override
    {
        const auto& t = S116::skin().theme();
        const auto& props = l.getProperties();
        const auto r = l.getLocalBounds().toFloat();

        // ---- LED readout plate (slider text boxes, readout labels) ----
        bool big = (bool) props.getWithDefault ("big", false);
        if (auto* parentSlider = dynamic_cast<juce::Slider*> (l.getParentComponent()))
            big = big || (bool) parentSlider->getProperties().getWithDefault ("bigReadout", false);

        if ((bool) props.getWithDefault ("readout", false))
        {
            g.setGradientFill (juce::ColourGradient::vertical (t.plateTop, r.getY(), t.plateBottom, r.getBottom()));
            g.fillRoundedRectangle (r, 3.0f);
            g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::black.withAlpha (0.8f), r.getY(),
                                                               juce::Colours::transparentBlack, r.getY() + 5.0f));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.fillRect (r.getX() + 2.0f, r.getBottom() - 1.0f, r.getWidth() - 4.0f, 1.0f);

            g.setFont (S116::skin().mono (big ? 16.0f : 12.0f));
            const auto txt = l.getText();
            g.setColour (t.ledReadout.withAlpha (0.18f));
            for (auto o : { juce::Point<float> (-1, 0), { 1, 0 }, { 0, -1 }, { 0, 1 } })
                g.drawText (txt, r.translated (o.x, o.y), juce::Justification::centred, false);
            g.setColour (t.ledReadout);
            g.drawText (txt, r, juce::Justification::centred, false);
            return;
        }

        // ---- styled text labels ----
        const auto style = props.getWithDefault ("style", "").toString();
        if (style.isNotEmpty())
        {
            const auto txt = l.getText();
            const auto just = l.getJustificationType();

            // v1.5.1 opt-in type variants. All defaults preserve the v1.5 look.
            const bool noShadow     = (bool) props.getWithDefault ("s116NoShadow", false);
            const bool noKern       = (bool) props.getWithDefault ("s116NoKerning", false);
            const bool autoContrast = (bool) props.getWithDefault ("s116AutoContrast", false);
            const bool integerText  = (bool) props.getWithDefault ("s116IntegerText", false);
            const bool hasOnDark    = props.contains ("s116OnDark");
            const bool onDark       = (bool) props.getWithDefault ("s116OnDark", false);
            const double sizeOverride = (double) props.getWithDefault ("s116Size", 0.0);

            const auto textRect = integerText ? l.getLocalBounds().toFloat() : r;

            auto makeFont = [&] (float baseSize, float kern) {
                return S116::skin().ui (sizeOverride > 0.0 ? (float) sizeOverride : baseSize,
                                        noKern ? 0.0f : kern);
            };
            auto textColour = [&] (juce::Colour base, juce::Colour surface) {
                if (! autoContrast) return base;
                return hasOnDark ? S116::readableTextColour (surface, onDark)
                                 : S116::readableTextColour (surface);
            };
            auto drawStyled = [&] (juce::Colour base, juce::Colour surface,
                                   float baseSize, float kern) {
                g.setFont (makeFont (baseSize, kern));
                const auto col = textColour (base, surface);
                if (! noShadow) {
                    g.setColour (juce::Colours::black);
                    g.drawText (txt, textRect.translated (0.0f, -1.0f), just, false);
                }
                g.setColour (col);
                g.drawText (txt, textRect, just, false);
            };

            if (style == "caption")
            {
                const float size = (float) (double) props.getWithDefault ("captionSize", 13.0);
                drawStyled (t.caption, t.panelTop, size, 0.085f);
            }
            else if (style == "field")
            {
                drawStyled (t.heading, t.panelTop, 12.0f, 0.10f);
            }
            else if (style == "accent")
            {
                const float size = (float) (double) props.getWithDefault ("captionSize", 13.0);
                drawStyled (t.logoAccent, t.panelTop, size, 0.085f);
            }
            else if (style == "sub")
            {
                g.setColour (t.rule);     g.fillRect (r.getX(), r.getBottom() - 2.0f, r.getWidth(), 1.0f);
                g.setColour (t.ruleDark); g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
                g.setFont (makeFont (12.0f, 0.15f));
                g.setColour (textColour (t.sub, t.panelTop));
                g.drawText (txt, r.withTrimmedBottom (3.0f), juce::Justification::centredLeft, false);
            }
            return;
        }

        juce::LookAndFeel_V4::drawLabel (g, l);
    }

};
