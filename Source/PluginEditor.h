#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include "PluginProcessor.h"
#include "S116Theme.h"
#include "SkinManager.h"
#include "SilverLookAndFeel.h"
#include "S116Widgets.h"
#include "S116Layout.h"

// S-116 look port. The kit look-and-feel is the single LAF; Super606LookAndFeel
// is kept only until C3, where it is listed and deleted on approval.
class Super606LookAndFeel : public juce::LookAndFeel_V4
{
public:
    Super606LookAndFeel()
    {
        setColour(juce::Slider::textBoxTextColourId,      juce::Colour(0xff00ff66));
        setColour(juce::Slider::textBoxOutlineColourId,   juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::Label::textColourId,              juce::Colour(0xff555555));
        setColour(juce::Label::backgroundColourId,        juce::Colours::transparentBlack);
        setColour(juce::Label::outlineColourId,           juce::Colours::transparentBlack);
        setColour(juce::ComboBox::backgroundColourId,     juce::Colour(0xffe8e8e8));
        setColour(juce::ComboBox::textColourId,           juce::Colour(0xff111111));
        setColour(juce::ComboBox::outlineColourId,        juce::Colour(0xff555555));
        setColour(juce::PopupMenu::backgroundColourId,    juce::Colour(0xfff0f0f0));
        setColour(juce::PopupMenu::textColourId,          juce::Colour(0xff111111));
        setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xffcccccc));
    }
    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos,
                          float startAngle, float endAngle, juce::Slider& s) override
    {
        (void) s;
        auto radius = juce::jmin(w, h) * 0.5f - 2.0f;
        auto cx = x + w * 0.5f, cy = y + h * 0.5f;
        g.setColour(juce::Colour(0xffdddddd));
        g.fillEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
        g.setColour(juce::Colour(0xffaaaaaa));
        g.drawEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 1.5f);
        auto angle = startAngle + pos * (endAngle - startAngle);
        auto r2 = radius * 0.65f;
        g.setColour(juce::Colour(0xff111111));
        g.drawLine(cx + std::sin(angle) * r2 * 0.4f, cy - std::cos(angle) * r2 * 0.4f,
                   cx + std::sin(angle) * r2, cy - std::cos(angle) * r2, 2.5f);
    }
};

// Header BPM readout: a kit LCD with a typeable overlay (Return commits, Esc
// reverts, drag and wheel edit). Clamped by the editor to seq_bpm's real range.
class BpmLcd : public juce::Component
{
public:
    BpmLcd()
    {
        lcd.setLines ({ "" });
        addAndMakeVisible(lcd);
        editor.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff0a0b0d));
        editor.setColour(juce::TextEditor::textColourId, S116::skin().theme().ledReadout);
        editor.setColour(juce::TextEditor::outlineColourId, S116::skin().theme().ledReadout);
        editor.setCaretVisible(false);
        editor.setPopupMenuEnabled(false);
        editor.setVisible(false);
        editor.onEscapeKey = [this] { editor.setVisible(false); lcd.setVisible(true); focusParent(); };
        editor.onReturnKey = [this] { commit(); };
        editor.onFocusLost = [this] { if (editor.isVisible()) commit(); };
        addChildComponent(editor);
        setWantsKeyboardFocus(false);
    }
    void setText(const juce::String& t) { text = t; if (!editor.isVisible()) lcd.setLines ({ t }); }
    void refresh() { editor.setFont(S116::skin().mono(13.0f)); }
    void mouseDown(const juce::MouseEvent&) override { beginEdit(); }
    void mouseDrag(const juce::MouseEvent& e) override { if (!editor.isVisible()) onDrag(e.getDistanceFromDragStartY()); }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (!editor.isVisible()) onDrag(w.deltaY * 8.0f); }
    void resized() override { lcd.setBounds(getLocalBounds()); editor.setBounds(getLocalBounds()); }
    void beginEdit()
    {
        editor.setText(text);
        editor.setVisible(true);
        lcd.setVisible(false);
        editor.grabKeyboardFocus();
    }
    void commit()
    {
        onCommit(editor.getText());
        editor.setVisible(false);
        lcd.setVisible(true);
        focusParent();
    }
    juce::String text;
    std::function<void(const juce::String&)> onCommit;
    std::function<void(float)> onDrag;
private:
    void focusParent() { if (auto* e = getParentComponent()) e->grabKeyboardFocus(); }
    S116::LcdText lcd;
    juce::TextEditor editor;
};

class Super606AudioProcessorEditor : public juce::AudioProcessorEditor, public juce::Timer
{
public:
    Super606AudioProcessorEditor (Super606AudioProcessor&);
    ~Super606AudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;
    bool keyPressed (const juce::KeyPress& key) override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;
    void mouseEnter (const juce::MouseEvent& event) override;
    void mouseExit (const juce::MouseEvent& event) override;

private:
    void setupKnob(juce::Component& parent, juce::Slider& s, juce::Label& l, const juce::String& name,
                   std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& att,
                   const juce::String& paramID);
    void setupFader(juce::Component& parent, juce::Slider& s, juce::Label& l,
                    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& att,
                    const juce::String& paramID);
    void layout();
    void layoutHeader();
    void layoutDrums();
    void layoutPads();
    void layoutMixer();
    void layoutFx();
    void layoutSeq();
    void layoutSettings();
    void setPage(int index);
    void updateThemeColors();
    void updateTransportButton();
    void updatePlayhead();
    void clearStepPattern();
    void copySeqPage();
    void pasteSeqPage();
    void triggerVoice(int voiceIndex, bool accented = false);
    void savePreset();
    void loadPreset();
    void showGesture(juce::Slider& s, const juce::String& name, const juce::String& suffix, int dec);
    void hideGestureSoon();
    int  getStepIndexAt(const juce::Point<int>& pos, int& outTrack, int& outStep) const;
    void paintStepAt(int track, int step, bool val);
    juce::Rectangle<int> stepCellBounds(int track, int step) const;
    void setBpm(const juce::String& text);
    int  bpm() const;
    void refreshBpm();

    Super606AudioProcessor& p;
    bool uiReady = false;
    SilverLookAndFeel laf;
    juce::ValueTree state;

    // page containers (one per tab)
    juce::Component pageDrums, pagePads, pageSeq, pageMixer, pageFx, pageSettings;
    juce::Component* pages[6] { &pageDrums, &pagePads, &pageSeq, &pageMixer, &pageFx, &pageSettings };

    // header
    S116::HeaderBar header;
    juce::TextButton tabButtons[6];
    S116::LcdText gestureLcd;
    BpmLcd bpmLcd;
    juce::Label bpmCaption;
    std::unique_ptr<S116::LabelledCombo> chassisCombo;

    // gesture LCD hold
    int gestureHoldMs = 0;
    juce::String dumpHash;

    // DRUMS
    std::vector<juce::Label> sectionHeaders;
    std::unique_ptr<S116::SectionPanel> bdPanel, snPanel, clPanel, hhPanel, cyPanel, ltPanel, htPanel;
    std::unique_ptr<S116::SectionPanel> matrixPanel, odPanel, dlyPanel, revPanel, fltPanel;
    std::unique_ptr<S116::SectionPanel> mixerPanel[9];
    juce::Slider kickTransientSlider, kickDecaySlider, kickTuneSlider, kickHeatSlider, kickPanSlider;
    juce::Label kickTransientLabel, kickDecayLabel, kickTuneLabel, kickHeatLabel, kickPanLabel;
    juce::TextButton kick608Toggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> kickTransientAtt, kickDecayAtt, kickTuneAtt, kickHeatAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> kickPanAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> kick608Att;
    juce::Slider snareDecaySlider, snarePitchSlider, snareSnappySlider, snareColorSlider, panSnSlider;
    juce::Label snareDecayLabel, snarePitchLabel, snareSnappyLabel, snareColorLabel, panSnLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> snareDecayAtt, snarePitchAtt, snareSnappyAtt, snareColorAtt, panSnAtt;
    juce::Slider clapDecaySlider, clapPitchSlider, clapNoiseSlider, panClSlider;
    juce::Label clapDecayLabel, clapPitchLabel, clapNoiseLabel, panClLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> clapDecayAtt, clapPitchAtt, clapNoiseAtt, panClAtt;
    juce::Slider hatsChDecaySlider, hatsOhDecaySlider, hatsPitchSlider, panChSlider;
    juce::Label hatsChDecayLabel, hatsOhDecayLabel, hatsPitchLabel, panChLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> hatsChDecayAtt, hatsOhDecayAtt, hatsPitchAtt, panChAtt;
    juce::Slider cyDecaySlider, cyPitchSlider, panCySlider;
    juce::Label cyDecayLabel, cyPitchLabel, panCyLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> cyDecayAtt, cyPitchAtt, panCyAtt;
    juce::Slider ltomDecaySlider, ltomPitchSlider, panLtSlider;
    juce::Label ltomDecayLabel, ltomPitchLabel, panLtLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> ltomDecayAtt, ltomPitchAtt, panLtAtt;
    juce::Slider htomDecaySlider, htomPitchSlider, panHtSlider;
    juce::Label htomDecayLabel, htomPitchLabel, panHtLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> htomDecayAtt, htomPitchAtt, panHtAtt;

    // PADS
    juce::TextButton drumPads[8];
    juce::Label drumPadLabels[8];
    juce::Label padSection;

    // SEQUENCER
    juce::Label seqSection, transportSection, tempoLabel;
    juce::TextButton seqStartStop, seqClearBtn, seqCopyBtn, seqPasteBtn;
    juce::TextButton seqPageBtns[4];
    std::unique_ptr<S116::LabelledCombo> seqLengthCombo;
    juce::Slider tempoSlider;
    juce::Label tempoValueLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> tempoAtt;
    juce::Label trackLabels[9];
    juce::TextButton stepButtons[9][16];
    juce::Label stepNums[16];
    juce::TextButton seqMuteBtns[8], seqSoloBtns[8];
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> seqMuteAtts[8], seqSoloAtts[8];

    // MIXER
    juce::Label mixerSection;
    juce::Slider mixerPanDials[8], mixerFaders[8];
    juce::Label mixerPanLabels[8], mixerFaderLabels[8], mixerStripLabels[8], mixerPlates[8], mixerPanPlates[8];
    juce::TextButton mixerMuteBtns[8], mixerSoloBtns[8];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixerPanAtts[8], mixerFaderAtts[8];
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> mixerMuteAtts[8], mixerSoloAtts[8];
    juce::Slider masterFader;
    juce::Label masterFaderLabel, masterLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterFaderAtt;

    // FX
    juce::Label fxSection, fxRoutingLabel, masterFilterSection;
    juce::Label fxRowLabels[3], fxColLabels[8];
    juce::TextButton fxMatrixToggles[3][8];
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> fxMatrixAtts[3][8];
    juce::Label driveLabel, driveToneLabel, driveMixLabel;
    juce::Slider driveSlider, driveToneSlider, driveMixSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> driveAtt, driveToneAtt, driveMixAtt;
    juce::Label delayLabel, delayTimeLabel, delayFdbkLabel, delayMixLabel;
    juce::Slider delayTimeSlider, delayFdbkSlider, delayMixSlider;
    juce::TextButton delayPingPongToggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> delayTimeAtt, delayFdbkAtt, delayMixAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> delayPingPongAtt;
    juce::Label reverbLabel, reverbSizeLabel, reverbDampLabel, reverbMixLabel;
    juce::Slider reverbSizeSlider, reverbDampSlider, reverbMixSlider;
    juce::TextButton reverbHallToggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> reverbSizeAtt, reverbDampAtt, reverbMixAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> reverbHallAtt;
    juce::Slider filterCutoffSlider, filterResSlider;
    juce::Label filterCutoffLabel, filterResLabel;
    juce::TextButton filterOnToggle, filterHpToggle, filter24dbToggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> filterCutoffAtt, filterResAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> filterOnAtt, filterHpAtt, filter24dbAtt;
    juce::Label driveSection, delaySection, reverbSection;

    // SETTINGS
    juce::Label settingsSection, transPrideLabel, bitCrunchLabel, presetLabel;
    std::unique_ptr<S116::LabelledCombo> themeColorCombo, accentColorCombo;
    juce::TextButton transPrideToggle, bitCrunchToggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> transPrideAtt, bitCrunchAtt;
    juce::TextButton savePresetBtn, loadPresetBtn;
    juce::Label versionLabel;

    // sequencer / interaction state
    bool dragPainting = false;
    bool dragPaintValue = false;
    int dragPaintTrack = -1;
    bool dragPaintSingleRow = false;
    bool selfTestDone = false;
    int timerBlinkCounter = 0;
    int currentPage = 0;
    int seqCurrentPage = 0;
    bool seqPageClipboard[9][16] = { { false } };
    int lastShownBpm = -1;
    void applyLedGradient();
    float meterLevel[9] = {};
    std::unique_ptr<juce::FileChooser> presetChooser;

    void syncStepButtons();

    // playhead column (separate component, repaints only its column)
    class PlayheadColumn : public juce::Component
    {
    public:
        int col = -1;
        bool on = false;
        juce::Colour colour;
        void paint(juce::Graphics& g) override
        {
            if (!on || col < 0) return;
            g.setColour(colour.withAlpha(0.30f));
            g.fillRect(getLocalBounds());
            g.setColour(colour.withAlpha(0.85f));
            g.fillRect(getLocalBounds().removeFromTop(3));
        }
    } playhead;

#if S606_ENABLE_DEBUG_AUDIT
public:
    // (debug methods below)
    void auditBounds();
    void auditOverlap();
    void auditContainment();
    void auditStaleLayout();
    void auditEarOpening();
    void auditGrid();
    void auditTextSizes();
    void auditContrast();
    void auditFocus();
    void auditAttachments();
    void auditRepaint();
    void auditStepGrid();
    void auditBehaviour();
    void auditInventory();
    void auditHeader();
    void auditUnstyled();
    void auditTextFormats();
    void auditLayoutRules();
    void auditAlign();
    void auditUnique();
    void auditSize();
    void auditValue();
    void dumpBounds(const juce::String& path);
    void auditZeroSize();
    void auditKickPan();
    void auditHideDiff();
    void auditPanelContain();
    void auditCaptionAlign();
    void auditStartupSmoke();
    void auditHeaderOverlap();
    void auditRowFlush();
    void auditProbes();
    void auditPanelInner();
    void auditMixer();
    void auditClicks();
    void restoreDefaults();
    void checkMembers();
    void runSnapshots();
    void runAllAudits();
#endif
};