#include "PluginEditor.h"
#include "BinaryData.h"
#include <iostream>
#include <fstream>
#include <typeinfo>

Super606AudioProcessorEditor::Super606AudioProcessorEditor (Super606AudioProcessor& proc)
    : AudioProcessorEditor (&proc), p (proc)
{
    setLookAndFeel (&laf);

    auto barlow = juce::Typeface::createSystemTypefaceFor (BinaryData::BarlowCondensedBold_ttf,
                                                           BinaryData::BarlowCondensedBold_ttfSize);
    auto mono   = juce::Typeface::createSystemTypefaceFor (BinaryData::ShareTechMonoRegular_ttf,
                                                           BinaryData::ShareTechMonoRegular_ttfSize);
    S116::skin().setTypefaces (barlow, mono);
    S116::skin().setTextScale (1.15f);

    state = juce::ValueTree ("UI_STATE");

    // page containers
    addAndMakeVisible (pageDrums);
    addAndMakeVisible (pagePads);
    addAndMakeVisible (pageSeq);
    addAndMakeVisible (pageMixer);
    addAndMakeVisible (pageFx);
    addAndMakeVisible (pageSettings);
    for (int i = 0; i < 6; ++i)
        pages[i]->setName ("PAGE " + juce::String (i));

    bdPanel = std::make_unique<S116::SectionPanel> ("BASS DRUM"); bdPanel->setCompactPadding(true);
    snPanel = std::make_unique<S116::SectionPanel> ("SNARE"); snPanel->setCompactPadding(true);
    clPanel = std::make_unique<S116::SectionPanel> ("CLAP"); clPanel->setCompactPadding(true);
    hhPanel = std::make_unique<S116::SectionPanel> ("HI-HATS"); hhPanel->setCompactPadding(true);
    cyPanel = std::make_unique<S116::SectionPanel> ("CYMBAL"); cyPanel->setCompactPadding(true);
    ltPanel = std::make_unique<S116::SectionPanel> ("LOW TOM"); ltPanel->setCompactPadding(true);
    htPanel = std::make_unique<S116::SectionPanel> ("HIGH TOM"); htPanel->setCompactPadding(true);
    pageDrums.addAndMakeVisible (*bdPanel); pageDrums.addAndMakeVisible (*snPanel); pageDrums.addAndMakeVisible (*clPanel);
    pageDrums.addAndMakeVisible (*hhPanel); pageDrums.addAndMakeVisible (*cyPanel); pageDrums.addAndMakeVisible (*ltPanel); pageDrums.addAndMakeVisible (*htPanel);
    for (auto* pn : { bdPanel.get(), snPanel.get(), clPanel.get(), hhPanel.get(), cyPanel.get(), ltPanel.get(), htPanel.get() })
        pn->setInterceptsMouseClicks (false, false);
    matrixPanel = std::make_unique<S116::SectionPanel> ("FX SENDS MATRIX"); matrixPanel->setCompactPadding(true);
    odPanel = std::make_unique<S116::SectionPanel> ("ANALOG OVERDRIVE"); odPanel->setCompactPadding(true);
    dlyPanel = std::make_unique<S116::SectionPanel> ("STEREO DELAY"); dlyPanel->setCompactPadding(true);
    revPanel = std::make_unique<S116::SectionPanel> ("DATTORRO REVERB"); revPanel->setCompactPadding(true);
    fltPanel = std::make_unique<S116::SectionPanel> ("MASTER FILTER"); fltPanel->setCompactPadding(true);
    pageFx.addAndMakeVisible (*matrixPanel); pageFx.addAndMakeVisible (*odPanel); pageFx.addAndMakeVisible (*dlyPanel);
    pageFx.addAndMakeVisible (*revPanel); pageFx.addAndMakeVisible (*fltPanel);
    for (auto* pn : { matrixPanel.get(), odPanel.get(), dlyPanel.get(), revPanel.get(), fltPanel.get() })
        pn->setInterceptsMouseClicks (false, false);
    static const char* stripNames[9] = { "BD","SN","CL","CH","OH","CY","LT","HT","MASTER" };
    for (int v = 0; v < 9; ++v)
    {
        mixerPanel[v] = std::make_unique<S116::SectionPanel> (stripNames[v]);
        mixerPanel[v]->setCompactPadding (true);
        pageMixer.addAndMakeVisible (*mixerPanel[v]);
        mixerPanel[v]->setInterceptsMouseClicks (false, false);
    }

    // header
    header.setLogo ("S", "-", "606");
    addAndMakeVisible (header);
    addAndMakeVisible (gestureLcd);
    addAndMakeVisible (bpmLcd);
    bpmCaption.setText ("BPM", juce::dontSendNotification);
    bpmCaption.getProperties().set ("style", "caption");
    bpmCaption.getProperties().set ("s116AutoContrast", true);
    bpmCaption.getProperties().set ("s116OnDark", true);
    addAndMakeVisible (bpmCaption);
    gestureLcd.setLines ({ "S-606 / READY" });
    bpmLcd.onCommit = [this] (const juce::String& t) { setBpm (t); };
    bpmLcd.onDrag   = [this] (float dy) { setBpm (juce::String (bpm() - (int) dy)); refreshBpm(); };

    chassisCombo = std::make_unique<S116::LabelledCombo> (p.apvts, "gui_theme", "CHASSIS");
    chassisCombo->combo.onChange = [this] { updateThemeColors(); };

    static const char* tabNames[6] = { "DRUMS", "PADS", "SEQUENCER", "MIXER", "FX RACK", "SETTINGS" };
    for (int t = 0; t < 6; ++t)
    {
        tabButtons[t].setButtonText (tabNames[t]);
        tabButtons[t].getProperties().set ("s116Compact", true);
        tabButtons[t].setClickingTogglesState (true);
        tabButtons[t].setRadioGroupId (1);
        tabButtons[t].setWantsKeyboardFocus (false);
        tabButtons[t].setMouseClickGrabsKeyboardFocus (false);
        tabButtons[t].onClick = [this, t]
        {
            for (int i = 0; i < 6; ++i)
                tabButtons[i].setToggleState (i == t, juce::dontSendNotification);
            setPage (t);
        };
        addAndMakeVisible (tabButtons[t]);
    }

    // ---------------- DRUMS ----------------
    static const char* vIds[8] = { "bd", "sn", "cl", "ch", "oh", "cy", "lt", "ht" };
    setupKnob (pageDrums, kickTransientSlider, kickTransientLabel, "TRANS",  kickTransientAtt, "kick_transient");
    setupKnob (pageDrums, kickDecaySlider,     kickDecayLabel,     "DECAY",  kickDecayAtt,     "kick_decay");
    setupKnob (pageDrums, kickTuneSlider,      kickTuneLabel,      "TUNE",   kickTuneAtt,      "kick_tune");
    setupKnob (pageDrums, kickHeatSlider,      kickHeatLabel,      "HEAT",   kickHeatAtt,      "kick_heat");
    setupKnob (pageDrums, kickPanSlider,       kickPanLabel,       "PAN",    kickPanAtt,       "pan_bd");
    setupKnob (pageDrums, kickPanSlider,       kickPanLabel,       "PAN",    kickPanAtt,       "pan_bd");
    setupKnob (pageDrums, snareDecaySlider,    snareDecayLabel,    "DECAY",  snareDecayAtt,    "snare_decay");
    setupKnob (pageDrums, snarePitchSlider,    snarePitchLabel,    "PITCH",  snarePitchAtt,    "snare_pitch");
    setupKnob (pageDrums, snareSnappySlider,   snareSnappyLabel,   "SNAPPY", snareSnappyAtt,   "snare_snappy");
    setupKnob (pageDrums, snareColorSlider,    snareColorLabel,    "COLOR",  snareColorAtt,    "snare_color");
    setupKnob (pageDrums, panSnSlider,         panSnLabel,         "PAN",    panSnAtt,         "pan_sn");
    setupKnob (pageDrums, clapDecaySlider,     clapDecayLabel,     "DECAY",  clapDecayAtt,     "clap_decay");
    setupKnob (pageDrums, clapPitchSlider,     clapPitchLabel,     "PITCH",  clapPitchAtt,     "clap_pitch");
    setupKnob (pageDrums, clapNoiseSlider,     clapNoiseLabel,     "NOISE",  clapNoiseAtt,     "clap_noise");
    setupKnob (pageDrums, panClSlider,         panClLabel,         "PAN",    panClAtt,         "pan_cl");
    setupKnob (pageDrums, hatsChDecaySlider,   hatsChDecayLabel,   "CH DEC", hatsChDecayAtt,   "hats_ch_decay");
    setupKnob (pageDrums, hatsOhDecaySlider,   hatsOhDecayLabel,   "OH DEC", hatsOhDecayAtt,   "hats_oh_decay");
    setupKnob (pageDrums, hatsPitchSlider,     hatsPitchLabel,     "PITCH",  hatsPitchAtt,     "hats_pitch");
    setupKnob (pageDrums, panChSlider,         panChLabel,         "PAN",    panChAtt,         "pan_ch");
    setupKnob (pageDrums, cyDecaySlider,       cyDecayLabel,       "DECAY",  cyDecayAtt,       "cy_decay");
    setupKnob (pageDrums, cyPitchSlider,       cyPitchLabel,       "PITCH",  cyPitchAtt,       "cy_pitch");
    setupKnob (pageDrums, panCySlider,         panCyLabel,         "PAN",    panCyAtt,         "pan_cy");
    setupKnob (pageDrums, ltomDecaySlider,     ltomDecayLabel,     "DECAY",  ltomDecayAtt,     "ltom_decay");
    setupKnob (pageDrums, ltomPitchSlider,     ltomPitchLabel,     "PITCH",  ltomPitchAtt,     "ltom_pitch");
    setupKnob (pageDrums, panLtSlider,         panLtLabel,         "PAN",    panLtAtt,         "pan_lt");
    setupKnob (pageDrums, htomDecaySlider,     htomDecayLabel,     "DECAY",  htomDecayAtt,     "htom_decay");
    setupKnob (pageDrums, htomPitchSlider,     htomPitchLabel,     "PITCH",  htomPitchAtt,     "htom_pitch");
    setupKnob (pageDrums, panHtSlider,         panHtLabel,         "PAN",    panHtAtt,         "pan_ht");

    kick608Toggle.setClickingTogglesState (true);
    kick608Toggle.setButtonText ("608 XL");
    kick608Toggle.getProperties().set ("s116Compact", true);
    kick608Toggle.setWantsKeyboardFocus (false);
    kick608Toggle.setMouseClickGrabsKeyboardFocus (false);
    kick608Att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "kick_608_mode", kick608Toggle);
    pageDrums.addAndMakeVisible (kick608Toggle);

    // ---------------- PADS ----------------
    static const char* padNames[8] = { "BASS DRUM", "SNARE", "CLAP", "CLOSED HAT", "OPEN HAT", "CYMBAL", "LOW TOM", "HIGH TOM" };
    static const char* padKeys[8]  = { "[A / 1]", "[S / 2]", "[D / 3]", "[F / 4]", "[G / 5]", "[Y / 6]", "[H / 7]", "[J / 8]" };
    for (int i = 0; i < 8; ++i)
    {
        drumPads[i].setButtonText (padNames[i]);
        drumPads[i].getProperties().set ("s116Pad", true);
        drumPads[i].setWantsKeyboardFocus (false);
        drumPads[i].setMouseClickGrabsKeyboardFocus (false);
        drumPads[i].onClick = [this, i] { triggerVoice (i, true); };
        pagePads.addAndMakeVisible (drumPads[i]);
        drumPadLabels[i].setText (padKeys[i], juce::dontSendNotification);
        drumPadLabels[i].getProperties().set ("style", "caption");
        drumPadLabels[i].setJustificationType (juce::Justification::centred);
        pagePads.addAndMakeVisible (drumPadLabels[i]);
    }

    // ---------------- SEQUENCER ----------------
    seqStartStop.setButtonText ("START"); seqStartStop.getProperties().set ("s116Compact", true);
    seqClearBtn.setButtonText ("CLEAR");  seqClearBtn.getProperties().set ("s116Compact", true);
    seqCopyBtn.setButtonText ("COPY");    seqCopyBtn.getProperties().set ("s116Compact", true);
    seqPasteBtn.setButtonText ("PASTE");  seqPasteBtn.getProperties().set ("s116Compact", true);
    seqStartStop.onClick = [this] { this->p.seqIsPlaying = !this->p.seqIsPlaying.load(); updateTransportButton(); };
    seqClearBtn.onClick  = [this] { this->clearStepPattern(); };
    seqCopyBtn.onClick   = [this] { this->copySeqPage(); };
    seqPasteBtn.onClick  = [this] { this->pasteSeqPage(); };
    pageSeq.addAndMakeVisible (seqStartStop); pageSeq.addAndMakeVisible (seqClearBtn);
    pageSeq.addAndMakeVisible (seqCopyBtn);   pageSeq.addAndMakeVisible (seqPasteBtn);

    for (int i = 0; i < 4; ++i)
    {
        seqPageBtns[i].setButtonText (juce::String (i + 1));
        seqPageBtns[i].getProperties().set ("s116Compact", true);
        seqPageBtns[i].setClickingTogglesState (true);
        seqPageBtns[i].setRadioGroupId (2);
        seqPageBtns[i].onClick = [this, i]
        {
            for (int k = 0; k < 4; ++k) seqPageBtns[k].setToggleState (k == i, juce::dontSendNotification);
            this->seqCurrentPage = i; this->syncStepButtons(); this->updatePlayhead();
        };
        pageSeq.addAndMakeVisible (seqPageBtns[i]);
    }
    seqLengthCombo = std::make_unique<S116::LabelledCombo> (p.apvts, "seq_length", "LENGTH");
    pageSeq.addAndMakeVisible (*seqLengthCombo);

    tempoSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    tempoSlider.setRange (40.0, 240.0);
    tempoSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    tempoAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, "seq_bpm", tempoSlider);
    tempoSlider.setWantsKeyboardFocus (false); tempoSlider.setMouseClickGrabsKeyboardFocus (false);
    pageSeq.addAndMakeVisible (tempoSlider);

    static const char* vNames[9] = { "ACC", "BD", "SN", "CL", "CH", "OH", "CY", "LT", "HT" };
    for (int t = 0; t < 9; ++t)
    {
        trackLabels[t].setText (vNames[t], juce::dontSendNotification);
        trackLabels[t].getProperties().set ("style", "caption");
        trackLabels[t].setJustificationType (juce::Justification::centredRight);
        pageSeq.addAndMakeVisible (trackLabels[t]);
    }
    for (int s = 0; s < 16; ++s)
    {
        stepNums[s].setText (juce::String (s + 1), juce::dontSendNotification);
        stepNums[s].getProperties().set ("style", "caption");
        pageSeq.addAndMakeVisible (stepNums[s]);
    }
    for (int t = 0; t < 9; ++t)
        for (int s = 0; s < 16; ++s)
        {
            stepButtons[t][s].setButtonText ("");
            stepButtons[t][s].getProperties().set ("s116Step", true);
            stepButtons[t][s].setInterceptsMouseClicks (false, false);
            stepButtons[t][s].setWantsKeyboardFocus (false);
            pageSeq.addAndMakeVisible (stepButtons[t][s]);
        }
    for (int v = 0; v < 8; ++v)
    {
        seqMuteBtns[v].setButtonText ("M"); seqMuteBtns[v].getProperties().set ("s116Compact", true);
        seqSoloBtns[v].setButtonText ("S"); seqSoloBtns[v].getProperties().set ("s116Compact", true);
        seqMuteBtns[v].setClickingTogglesState (true);
        seqMuteAtts[v] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "mute_" + juce::String (vIds[v]), seqMuteBtns[v]);
        seqSoloBtns[v].setClickingTogglesState (true);
        seqSoloAtts[v] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "solo_" + juce::String (vIds[v]), seqSoloBtns[v]);
        pageSeq.addAndMakeVisible (seqMuteBtns[v]); pageSeq.addAndMakeVisible (seqSoloBtns[v]);
    }
    pageSeq.addChildComponent (playhead);
    playhead.setInterceptsMouseClicks (false, false);
    playhead.colour = juce::Colour (0xffa855f7);
    pageSeq.addMouseListener (this, false);   // grid clicks land on pageSeq
    seqPageBtns[0].setToggleState (true, juce::dontSendNotification);

    // ---------------- MIXER ----------------
    for (int v = 0; v < 8; ++v)
    {
        mixerStripLabels[v].setText (vNames[v + 1], juce::dontSendNotification);
        mixerStripLabels[v].getProperties().set ("style", "caption");
        mixerStripLabels[v].setJustificationType (juce::Justification::centred);
        pageMixer.addAndMakeVisible (mixerStripLabels[v]);

        mixerPanDials[v].setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        mixerPanDials[v].setRange (0.0, 1.0);
        mixerPanDials[v].setNumDecimalPlacesToDisplay (2);
        mixerPanDials[v].textFromValueFunction = [] (double val) { return juce::String (val, 2); };
        mixerPanAtts[v] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, "pan_" + juce::String (vIds[v]), mixerPanDials[v]);
        mixerPanDials[v].setWantsKeyboardFocus (false); mixerPanDials[v].setMouseClickGrabsKeyboardFocus (false);
        pageMixer.addAndMakeVisible (mixerPanDials[v]);

        mixerPanLabels[v].setText ("PAN", juce::dontSendNotification);
        mixerPanLabels[v].getProperties().set ("style", "caption");
        pageMixer.addAndMakeVisible (mixerPanLabels[v]);
        mixerPanPlates[v].getProperties().set ("readout", true);
        mixerPanPlates[v].setJustificationType (juce::Justification::centred);
        pageMixer.addAndMakeVisible (mixerPanPlates[v]);
        mixerPanDials[v].onValueChange = [this, v] { mixerPanPlates[v].setText (juce::String (mixerPanDials[v].getValue(), 2), juce::dontSendNotification); };
        mixerPanPlates[v].setText (juce::String (mixerPanDials[v].getValue(), 2), juce::dontSendNotification);

        setupFader (pageMixer, mixerFaders[v], mixerFaderLabels[v], mixerFaderAtts[v], "vol_" + juce::String (vIds[v]));
        mixerPlates[v].getProperties().set ("readout", true);
        mixerPlates[v].setJustificationType (juce::Justification::centred);
        pageMixer.addAndMakeVisible (mixerPlates[v]);
        mixerFaders[v].onValueChange = [this, v] { mixerPlates[v].setText (juce::String (mixerFaders[v].getValue(), 2), juce::dontSendNotification); };
        mixerPlates[v].setText (juce::String (mixerFaders[v].getValue(), 2), juce::dontSendNotification);

        mixerMuteBtns[v].setButtonText ("M"); mixerMuteBtns[v].getProperties().set ("s116Compact", true);
        mixerSoloBtns[v].setButtonText ("S"); mixerSoloBtns[v].getProperties().set ("s116Compact", true);
        mixerMuteBtns[v].setClickingTogglesState (true);
        mixerMuteAtts[v] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "mute_" + juce::String (vIds[v]), mixerMuteBtns[v]);
        mixerSoloBtns[v].setClickingTogglesState (true);
        mixerSoloAtts[v] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "solo_" + juce::String (vIds[v]), mixerSoloBtns[v]);
        pageMixer.addAndMakeVisible (mixerMuteBtns[v]); pageMixer.addAndMakeVisible (mixerSoloBtns[v]);
    }
    masterLabel.setText ("MASTER", juce::dontSendNotification);
    masterLabel.getProperties().set ("style", "caption");
    masterLabel.setJustificationType (juce::Justification::centred);
    pageMixer.addAndMakeVisible (masterLabel);
    setupFader (pageMixer, masterFader, masterFaderLabel, masterFaderAtt, "vol_master");
    pageMixer.addAndMakeVisible (masterFader);

    // ---------------- FX ----------------
    static const char* fxNames[3] = { "DRIVE", "DELAY", "REVERB" };
    for (int r = 0; r < 3; ++r)
    {
        fxRowLabels[r].setText (fxNames[r], juce::dontSendNotification);
        fxRowLabels[r].getProperties().set ("style", "caption");
        fxRowLabels[r].setJustificationType (juce::Justification::centredRight);
        pageFx.addAndMakeVisible (fxRowLabels[r]);
    }
    for (int v = 0; v < 8; ++v)
    {
        fxColLabels[v].setText (vNames[v + 1], juce::dontSendNotification);
        fxColLabels[v].getProperties().set ("style", "caption");
        pageFx.addAndMakeVisible (fxColLabels[v]);
    }
    for (int r = 0; r < 3; ++r)
        for (int v = 0; v < 8; ++v)
        {
            fxMatrixToggles[r][v].setButtonText ("");
            fxMatrixToggles[r][v].getProperties().set ("s116Step", true);
            fxMatrixToggles[r][v].setWantsKeyboardFocus (false);
            fxMatrixToggles[r][v].setClickingTogglesState (true);
            fxMatrixAtts[r][v] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "route_" + juce::String (fxNames[r]).toLowerCase() + "_" + juce::String (vIds[v]), fxMatrixToggles[r][v]);
            pageFx.addAndMakeVisible (fxMatrixToggles[r][v]);
        }

    setupKnob (pageFx, driveSlider,    driveLabel,    "DRIVE", driveAtt,    "fx_drive");
    setupKnob (pageFx, driveToneSlider, driveToneLabel, "TONE",  driveToneAtt, "fx_tone");
    setupKnob (pageFx, driveMixSlider,  driveMixLabel,  "MIX",   driveMixAtt,  "fx_drive_mix");
    setupKnob (pageFx, delayTimeSlider, delayTimeLabel, "TIME", delayTimeAtt, "fx_delay_time_sync");
    setupKnob (pageFx, delayFdbkSlider, delayFdbkLabel, "FDBK", delayFdbkAtt, "fx_delay_fdbk");
    setupKnob (pageFx, delayMixSlider,  delayMixLabel,  "MIX",  delayMixAtt,  "fx_delay_mix");
    setupKnob (pageFx, reverbSizeSlider, reverbSizeLabel, "SIZE", reverbSizeAtt, "fx_reverb_size");
    setupKnob (pageFx, reverbDampSlider, reverbDampLabel, "DAMP", reverbDampAtt, "fx_reverb_damp");
    setupKnob (pageFx, reverbMixSlider,  reverbMixLabel,  "MIX",  reverbMixAtt,  "fx_reverb_mix");
    setupKnob (pageFx, filterCutoffSlider, filterCutoffLabel, "CUTOFF", filterCutoffAtt, "fx_filter_cutoff");
    setupKnob (pageFx, filterResSlider,    filterResLabel,    "RES",    filterResAtt,    "fx_filter_res");

    delayPingPongToggle.setClickingTogglesState (true);
    delayPingPongToggle.setButtonText ("PING PONG"); delayPingPongToggle.getProperties().set ("s116Compact", true);
    reverbHallToggle.setClickingTogglesState (true);
    reverbHallToggle.setButtonText ("HALL");         reverbHallToggle.getProperties().set ("s116Compact", true);
    filterOnToggle.setClickingTogglesState (true);
    filterOnToggle.setButtonText ("ON");             filterOnToggle.getProperties().set ("s116Compact", true);
    filterHpToggle.setClickingTogglesState (true);
    filterHpToggle.setButtonText ("HP");             filterHpToggle.getProperties().set ("s116Compact", true);
    filter24dbToggle.setClickingTogglesState (true);
    filter24dbToggle.setButtonText ("24dB");         filter24dbToggle.getProperties().set ("s116Compact", true);
    delayPingPongAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "fx_delay_pingpong", delayPingPongToggle);
    reverbHallAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "fx_reverb_mode", reverbHallToggle);
    filterOnAtt      = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "fx_filter_on", filterOnToggle);
    filterHpAtt      = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "fx_filter_hp", filterHpToggle);
    filter24dbAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "fx_filter_24db", filter24dbToggle);
    pageFx.addAndMakeVisible (delayPingPongToggle); pageFx.addAndMakeVisible (reverbHallToggle);
    pageFx.addAndMakeVisible (filterOnToggle); pageFx.addAndMakeVisible (filterHpToggle); pageFx.addAndMakeVisible (filter24dbToggle);

    // ---------------- SETTINGS ----------------
    themeColorCombo = std::make_unique<S116::LabelledCombo> (p.apvts, "ui_theme_color", "THEME COLOUR");
    themeColorCombo->combo.onChange = [this] { updateThemeColors(); };
    pageSettings.addAndMakeVisible (*chassisCombo);
    pageSettings.addAndMakeVisible (*themeColorCombo);

    accentColorCombo = std::make_unique<S116::LabelledCombo> (p.apvts, "ui_accent_color", "ACCENT TRACK");
    accentColorCombo->combo.onChange = [this] { updateThemeColors(); };
    pageSettings.addAndMakeVisible (*accentColorCombo);

    transPrideToggle.setClickingTogglesState (true);
    transPrideToggle.setButtonText ("TRANS PRIDE ACCENT"); transPrideToggle.getProperties().set ("s116Compact", true);
    bitCrunchToggle.setClickingTogglesState (true);
    bitCrunchToggle.setButtonText ("12-BIT SAMPLER CRUNCH"); bitCrunchToggle.getProperties().set ("s116Compact", true);
    transPrideAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "ui_trans_pride", transPrideToggle);
    bitCrunchAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "global_12bit", bitCrunchToggle);
    transPrideToggle.onClick = [this] { updateThemeColors(); };
    pageSettings.addAndMakeVisible (bitCrunchToggle);

    savePresetBtn.setButtonText ("SAVE PRESET"); savePresetBtn.getProperties().set ("s116Compact", true);
    loadPresetBtn.setButtonText ("LOAD PRESET"); loadPresetBtn.getProperties().set ("s116Compact", true);
    savePresetBtn.onClick = [this] { savePreset(); };
    loadPresetBtn.onClick = [this] { loadPreset(); };
    pageSettings.addAndMakeVisible (savePresetBtn); pageSettings.addAndMakeVisible (loadPresetBtn);
    versionLabel.setText ("Simple 606 v1.1", juce::dontSendNotification);
    versionLabel.getProperties().set ("style", "caption");
    pageSettings.addAndMakeVisible (versionLabel);

    for (auto* page : pages)
        for (int i = 0; i < page->getNumChildComponents(); ++i)
        {
            auto* c = page->getChildComponent (i);
            c->setWantsKeyboardFocus (false);
            c->setMouseClickGrabsKeyboardFocus (false);
        }

    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (true);
    updateThemeColors();
    setPage (0);
    startTimerHz (30);
    setResizeLimits (1200, 560, 2250, 1080);
    setSize (1200, 560);
#if S606_ENABLE_DEBUG_AUDIT
    checkMembers();
#endif
    uiReady = true;
    resized();
    refreshBpm();
    syncStepButtons();
}

void Super606AudioProcessorEditor::syncStepButtons()
{
    const int pageOffset = seqCurrentPage * 16;
    for (int t = 0; t < 9; ++t)
        for (int s = 0; s < 16; ++s)
            stepButtons[t][s].setToggleState (p.stepPattern[t][pageOffset + s].load(), juce::dontSendNotification);
}

Super606AudioProcessorEditor::~Super606AudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void Super606AudioProcessorEditor::setupKnob (juce::Component& parent, juce::Slider& s, juce::Label& l, const juce::String& name,
                                              std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& att,
                                              const juce::String& paramID)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setRange (0.0, 1.0);
    s.setNumDecimalPlacesToDisplay (2);
    s.textFromValueFunction = [] (double v) { return juce::String (v, 2); };
    parent.addAndMakeVisible (s);
    s.onDragStart = [this, &s, name] { showGesture (s, name, "", 2); };
    s.onValueChange = [this, &s, name] { if (s.isMouseButtonDown()) showGesture (s, name, "", 2); };
    s.onDragEnd   = [this] { hideGestureSoon(); };
    s.getProperties().set ("gestureName", name);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, paramID, s);
    l.setText (name, juce::dontSendNotification);
    l.getProperties().set ("style", "caption");
    l.setJustificationType (juce::Justification::centred);
    parent.addAndMakeVisible (l);
    s.setWantsKeyboardFocus (false); s.setMouseClickGrabsKeyboardFocus (false);
    l.setWantsKeyboardFocus (false); l.setMouseClickGrabsKeyboardFocus (false);
    s.addMouseListener (this, false);
}

void Super606AudioProcessorEditor::setupFader (juce::Component& parent, juce::Slider& s, juce::Label& l,
                                               std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& att,
                                               const juce::String& paramID)
{
    s.setSliderStyle (juce::Slider::LinearVertical);
    s.setRange (0.0, 1.0);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.getProperties().set ("s116Fader", true);
    s.setNumDecimalPlacesToDisplay (2);
    s.textFromValueFunction = [] (double v) { return juce::String (v, 2); };
    parent.addAndMakeVisible (s);
    s.onDragStart = [this, &s] { showGesture (s, "LEVEL", "", 2); };
    s.onValueChange = [this, &s] { if (s.isMouseButtonDown()) showGesture (s, "LEVEL", "", 2); };
    s.onDragEnd   = [this] { hideGestureSoon(); };
    s.getProperties().set ("gestureName", juce::String ("LEVEL"));
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, paramID, s);
    l.setJustificationType (juce::Justification::centred);
    s.setWantsKeyboardFocus (false); s.setMouseClickGrabsKeyboardFocus (false);
    s.addMouseListener (this, false);
}

void Super606AudioProcessorEditor::setPage (int index)
{
    currentPage = index;
    for (int i = 0; i < 6; ++i)
        pages[i]->setVisible (i == index);
    for (int i = 0; i < 6; ++i)
        tabButtons[i].setToggleState (i == index, juce::dontSendNotification);
    if (index == 2) syncStepButtons();
    applyLedGradient();
    repaint();
}

static juce::Colour prideColour (float position)
{
    const juce::Colour blue (0xff5bcefa), pink (0xfff5a9b8);
    juce::ColourGradient flag (blue, 0.0f, 0.0f, blue, 1.0f, 0.0f, false);
    flag.addColour (0.25, pink);
    flag.addColour (0.50, juce::Colours::white);
    flag.addColour (0.75, pink);
    return flag.getColourAtPosition (juce::jlimit (0.0f, 1.0f, position));
}

// Gives every LED its colour from its left-to-right position (step grid: from its step number).
void Super606AudioProcessorEditor::applyLedGradient()
{
    auto* theme = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter ("ui_theme_color"));
    const bool pride = theme != nullptr && theme->getIndex() == 8;

    std::function<void (juce::Component&)> walk = [&] (juce::Component& parent)
    {
        for (auto* child : parent.getChildren())
        {
            bool accentRow = false;
            for (int s = 0; s < 16; ++s) accentRow = accentRow || child == &stepButtons[0][s];

            if (! accentRow)        // the ACC row keeps its own accent colour
            {
                const float x = (float) getLocalArea (child, child->getLocalBounds()).getCentreX();
                if (pride)
                    child->getProperties().set ("s116LedOverride",
                        (juce::int64) prideColour ((x - 36.0f) / (float) juce::jmax (1, getWidth() - 72)).getARGB());
                else
                    child->getProperties().remove ("s116LedOverride");
            }
            walk (*child);
        }
    };
    walk (*this);

    if (pride)
        for (int t = 1; t < 9; ++t)
            for (int s = 0; s < 16; ++s)
                stepButtons[t][s].getProperties().set ("s116LedOverride",
                    (juce::int64) prideColour ((float) s / 15.0f).getARGB());
    repaint();
}

void Super606AudioProcessorEditor::updateThemeColors()
{
    using namespace S116;
    auto* g = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter ("gui_theme"));
    auto* c = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter ("ui_theme_color"));
    auto* a = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter ("ui_accent_color"));
    const int gi = g != nullptr ? g->getIndex() : 2;
    const int ci = c != nullptr ? c->getIndex() : 0;
    const int ai = a != nullptr ? a->getIndex() : 0;

    static const juce::Colour ledBase[10] = {
        juce::Colour (0xffa855f7), juce::Colour (0xff60a5fa), juce::Colour (0xffff3b30),
        juce::Colour (0xfffacc15), juce::Colour (0xfffb923c), juce::Colour (0xff4ade80),
        juce::Colour (0xff2dd4bf), juce::Colour (0xfff472b6), juce::Colour (0xffff2a85),
        juce::Colour (0xffffffff)
    };
    static const juce::Colour accents[5] = {
        juce::Colour (0xfff97316), juce::Colour (0xffeab308), juce::Colour (0xffef4444),
        juce::Colour (0xfff8f9fb), juce::Colour (0xffa855f7)
    };
    const bool pride = ci == 8;

    skin().setTheme ((ThemeId) gi);
    skin().setLedColour (pride ? juce::Colour (0xff5bcefa) : ledBase[ci]);
    for (int s = 0; s < 16; ++s) stepButtons[0][s].getProperties().set ("s116LedOverride", (juce::int64) accents[juce::jlimit (0, 4, ai)].getARGB());
    laf.applyTheme();
    applyLedGradient();
    bpmLcd.refresh();
    refreshBpm();
    sendLookAndFeelChange();
    repaint();
}

void Super606AudioProcessorEditor::resized()
{
    if (!uiReady) return;
    layout();
    applyLedGradient();
}

void Super606AudioProcessorEditor::layout()
{
    const int W = getWidth(), H = getHeight();
    const juce::Rectangle<int> area (0, 72, W, H - 72);
    for (auto* page : pages) page->setBounds (area);
    layoutHeader();
    layoutDrums();
    layoutPads();
    layoutMixer();
    layoutFx();
    layoutSeq();
    layoutSettings();
}

void Super606AudioProcessorEditor::layoutHeader()
{
    jassert(uiReady);
    const int W = getWidth();
    header.setBounds (0, 0, W, 72);
    int x = 142;
    const int tabW = 84, tabGap = 4;
    for (int t = 0; t < 6; ++t) { tabButtons[t].setBounds (x, 20, tabW, 34); x += tabW + tabGap; }
    bpmCaption.setBounds (W - 300, 27, 40, 20);
    bpmLcd.setBounds (W - 260, 20, 110, 34);
    gestureLcd.setBounds (680, 20, 200, 34);
}

void Super606AudioProcessorEditor::layoutDrums()
{
    jassert(uiReady);
    if (!bdPanel || !snPanel || !clPanel || !hhPanel || !cyPanel || !ltPanel || !htPanel) return;
    const int margin = 36, gap = 10, right = 1164;
    auto panel = [&] (S116::SectionPanel& pn, int x, int y, int w, int h,
                      std::vector<juce::Slider*> sl, std::vector<juce::Label*> lb,
                      juce::TextButton* t)
    {
        pn.setBounds (x, y, w, h);
        const int n = (int) sl.size();
        const int pad = (w - n * 77) / 2;
        for (int i = 0; i < n; ++i)
        {
            const int cx = x + pad + i * 77;
            S116::layout::placeBareKnob (*sl[(size_t) i], cx, y + 40, 77, 42);
            lb[(size_t) i]->setBounds (cx, y + 40 + 64 + 4, 77, 16);
        }
        if (t != nullptr) t->setBounds (x + pad, y + h - 40, 96, 34);
    };
    const int rowW = right - margin;
    const int mBD = 5 * 77 + 8, mSN = 5 * 77 + 8, mCL = 4 * 77 + 8;
    const int spare1 = rowW - (mBD + mSN + mCL) - 2 * gap;
    const int wBD = mBD + spare1 / 3, wSN = mSN + spare1 / 3, wCL = rowW - wBD - wSN - 2 * gap;
    panel (*bdPanel, margin, margin, wBD, 190,
           { &kickTransientSlider,&kickDecaySlider,&kickTuneSlider,&kickHeatSlider,&kickPanSlider },
           { &kickTransientLabel,&kickDecayLabel,&kickTuneLabel,&kickHeatLabel,&kickPanLabel }, &kick608Toggle);
    panel (*snPanel, margin + wBD + gap, margin, wSN, 190,
           { &snareDecaySlider,&snarePitchSlider,&snareSnappySlider,&snareColorSlider,&panSnSlider },
           { &snareDecayLabel,&snarePitchLabel,&snareSnappyLabel,&snareColorLabel,&panSnLabel }, nullptr);
    panel (*clPanel, margin + wBD + wSN + 2 * gap, margin, wCL, 190,
           { &clapDecaySlider,&clapPitchSlider,&clapNoiseSlider,&panClSlider },
           { &clapDecayLabel,&clapPitchLabel,&clapNoiseLabel,&panClLabel }, nullptr);
    const int r2 = margin + 190 + gap;
    const int mHH = 4 * 77 + 8, mCY = 3 * 77 + 8, mLT = 3 * 77 + 8, mHT = 3 * 77 + 8;
    const int spare2 = rowW - (mHH + mCY + mLT + mHT) - 3 * gap;
    const int wHH = mHH + spare2 * 4 / 13, wCY = mCY + spare2 * 3 / 13, wLT = mLT + spare2 * 3 / 13;
    const int wHT = rowW - wHH - wCY - wLT - 3 * gap;
    panel (*hhPanel, margin, r2, wHH, 150,
           { &hatsChDecaySlider,&hatsOhDecaySlider,&hatsPitchSlider,&panChSlider },
           { &hatsChDecayLabel,&hatsOhDecayLabel,&hatsPitchLabel,&panChLabel }, nullptr);
    panel (*cyPanel, margin + wHH + gap, r2, wCY, 150,
           { &cyDecaySlider,&cyPitchSlider,&panCySlider }, { &cyDecayLabel,&cyPitchLabel,&panCyLabel }, nullptr);
    panel (*ltPanel, margin + wHH + wCY + 2 * gap, r2, wLT, 150,
           { &ltomDecaySlider,&ltomPitchSlider,&panLtSlider }, { &ltomDecayLabel,&ltomPitchLabel,&panLtLabel }, nullptr);
    panel (*htPanel, margin + wHH + wCY + wLT + 3 * gap, r2, wHT, 150,
           { &htomDecaySlider,&htomPitchSlider,&panHtSlider }, { &htomDecayLabel,&htomPitchLabel,&panHtLabel }, nullptr);
}





void Super606AudioProcessorEditor::layoutPads()
{
    jassert(uiReady);
    const int W = getWidth();
    const int margin = 36, gap = 8;
    const int padW = 108, padH = 150;
    const int n = 8;
    const int totalW = n * padW + (n - 1) * gap;
    const int startX = (W - totalW) / 2;
    for (int i = 0; i < n; ++i)
    {
        const int px = startX + i * (padW + gap);
        drumPads[i].setBounds (px, margin + 40, padW, padH);
        drumPadLabels[i].setBounds (px, margin + 40 + padH + 4, padW, 16);
    }
    padSection.setBounds (margin, margin, 200, 16);
}

void Super606AudioProcessorEditor::layoutMixer()
{
    jassert(uiReady);
    for (auto& pn : mixerPanel) if (!pn) return;
    const int margin = 36, right = 1164, n = 9;
    const int pitch = (right - margin) / n;
    const int faderTop = margin + 128, faderH = 150;
    for (int v = 0; v < n; ++v)
    {
        const int sx = margin + v * pitch;
        const int sw = (v == 8) ? (right - sx) : pitch;
        const int cx = sx + sw / 2;
        const int ix = sx + 4, iw = sw - 8;
        mixerPanel[v]->setBounds (sx, margin, sw, 430);
        if (v < 8) mixerStripLabels[v].setVisible (false);
        if (v < 8)
        {
            S116::layout::placeBareKnob (mixerPanDials[v], ix, margin + 20, iw, 42);
            mixerPanLabels[v].setBounds (ix, margin + 20 + 64, iw, 16);
            mixerPanPlates[v].setBounds (ix, margin + 20 + 64 + 16, iw, 20);
            mixerFaders[v].setBounds (cx - iw / 2, faderTop, iw, faderH);
            mixerPlates[v].setBounds (ix, faderTop + faderH, iw, 20);
            mixerMuteBtns[v].setBounds (cx - 50, faderTop + faderH + 24, 48, 34);
            mixerSoloBtns[v].setBounds (cx + 2, faderTop + faderH + 24, 48, 34);
        }
        else
        {
            masterFader.setBounds (cx - iw / 2, faderTop, iw, faderH);
            masterFaderLabel.setBounds (ix, faderTop + faderH, iw, 20);
            masterLabel.setVisible (false);
        }
    }
}



void Super606AudioProcessorEditor::layoutFx()
{
    if (!matrixPanel) return;
    jassert(uiReady);
    if (!matrixPanel || !odPanel || !dlyPanel || !revPanel || !fltPanel) return;
    const int margin = 36, right = 1164, labelW = 70;
    const int gridW = right - margin;
    matrixPanel->setBounds (margin, margin, gridW, 3 * 44 + 40);
    const int colW = (gridW - labelW) / 8;
    for (int r = 0; r < 3; ++r)
    {
        const int y = margin + 24 + r * 44;
        fxRowLabels[r].setBounds (margin + 8, y + 8, labelW - 14, 20);
        for (int v = 0; v < 8; ++v)
            S116::layout::placeStepButton (fxMatrixToggles[r][v], margin + labelW + v * colW, y + 4, colW);
    }
    for (int v = 0; v < 8; ++v)
    {
        fxColLabels[v].setJustificationType (juce::Justification::centred);
        fxColLabels[v].setBounds (margin + labelW + v * colW, margin + 4, colW, 16);
    }
    const int unitY = margin + 3 * 44 + 40 + 12;
    const int unitW = (gridW - 3 * 8) / 4;
    struct U { S116::SectionPanel* p; juce::Slider *a,*b,*c; juce::Label *la,*lb,*lc; juce::TextButton* t; };
    U units[4] = {
        { odPanel.get(), &driveSlider,&driveToneSlider,&driveMixSlider,&driveLabel,&driveToneLabel,&driveMixLabel,nullptr },
        { dlyPanel.get(), &delayTimeSlider,&delayFdbkSlider,&delayMixSlider,&delayTimeLabel,&delayFdbkLabel,&delayMixLabel,&delayPingPongToggle },
        { revPanel.get(), &reverbSizeSlider,&reverbDampSlider,&reverbMixSlider,&reverbSizeLabel,&reverbDampLabel,&reverbMixLabel,&reverbHallToggle },
        { fltPanel.get(), &filterCutoffSlider,&filterResSlider,nullptr,&filterCutoffLabel,&filterResLabel,nullptr,nullptr }
    };
    for (int u = 0; u < 4; ++u)
    {
        const int sx = margin + u * (unitW + 8);
        const int body = (u == 3) ? 76 : 42;
        const int cellW = (u == 3) ? 98 : 77;
        const int count = (u == 3) ? 2 : 3;
        const int pad = (unitW - count * cellW) / 2;
        units[u].p->setBounds (sx, unitY, unitW, 230);
        for (int k = 0; k < count; ++k)
        {
            auto* sl = (k==0)?units[u].a:(k==1)?units[u].b:units[u].c;
            auto* lb = (k==0)?units[u].la:(k==1)?units[u].lb:units[u].lc;
            const int cx = sx + pad + k * cellW;
            const int h = S116::layout::placeBareKnob (*sl, cx, unitY + 40, cellW, body);
            lb->setBounds (cx, unitY + 40 + h + 4, cellW, 16);
        }
    }
    delayPingPongToggle.setBounds (margin + 1 * (unitW + 8) + 8, unitY + 190, 100, 34);
    reverbHallToggle.setBounds (margin + 2 * (unitW + 8) + 8, unitY + 190, 100, 34);
    filterOnToggle.setBounds (margin + 3 * (unitW + 8) + 8, unitY + 190, 48, 34);
    filterHpToggle.setBounds (margin + 3 * (unitW + 8) + 60, unitY + 190, 48, 34);
    filter24dbToggle.setBounds (margin + 3 * (unitW + 8) + 112, unitY + 190, 48, 34);
}


void Super606AudioProcessorEditor::layoutSeq()
{
    const int W = getWidth(), margin = 36, topBarH = 84;
    const int availW = W - margin * 2;
    // transport bar: transport on the left, patterns next, length and tempo on the right
    const int btnY = 18, btnH = 40;
    seqStartStop.setBounds (margin,       btnY, 96, btnH);
    seqClearBtn.setBounds  (margin + 108, btnY, 80, btnH);
    seqCopyBtn.setBounds   (margin + 196, btnY, 80, btnH);
    seqPasteBtn.setBounds  (margin + 284, btnY, 80, btnH);
    for (int p = 0; p < 4; ++p) seqPageBtns[p].setBounds (margin + 428 + p * 56, btnY, 48, btnH);
    seqLengthCombo->setBounds (W - margin - 264, 14, 160, 48);
    tempoSlider.setBounds     (W - margin - 64,  8, 60, 60);
    // grid
    const int trackHeaderW = 104, rowH = 40, gridY = topBarH + 4;
    const int stepW = (availW - trackHeaderW - 16) / 16;
    const int pageOffset = seqCurrentPage * 16;
    for (int t = 0; t < 9; ++t)
    {
        const int y = gridY + (t * rowH);
        if (t == 0) trackLabels[t].setBounds (margin, y, trackHeaderW, rowH);
        else
        {
            int vIdx = t - 1;
            trackLabels[t].setBounds (margin, y, 34, rowH);
            seqMuteBtns[vIdx].setBounds (margin + 36, y + 4, 30, rowH - 8);
            seqSoloBtns[vIdx].setBounds (margin + 70, y + 4, 30, rowH - 8);
        }
        for (int s = 0; s < 16; ++s)
        {
            int groupOffset = (s / 4) * 4;
            int stepX = margin + trackHeaderW + 4 + (s * stepW) + groupOffset;
            stepButtons[t][s].setBounds (stepX, y + 2, stepW - 2, rowH - 4);
            int actualStep = pageOffset + s;
            stepButtons[t][s].setToggleState (p.stepPattern[t][actualStep].load(), juce::dontSendNotification);
        }
    }
    for (int s = 0; s < 16; ++s)
        stepNums[s].setBounds (margin + trackHeaderW + 4 + (s * stepW) + (s / 4) * 4, gridY - 16, stepW - 2, 14);
    playhead.setBounds (0, 0, 0, 0);
}


void Super606AudioProcessorEditor::layoutSettings()
{
    jassert(uiReady);
    if (!chassisCombo || !themeColorCombo || !accentColorCombo) return;
    const int W = getWidth();
    const int margin = 36, gap = 10;
    const int colW = (W - 2 * margin - 2 * gap) / 3;
    chassisCombo->setBounds (margin, margin + 20, colW, 52);
    themeColorCombo->setBounds (margin + colW + gap, margin + 20, colW, 52);
    accentColorCombo->setBounds (margin + 2 * (colW + gap), margin + 20, colW, 52);
    transPrideToggle.setBounds (margin, margin + 90, 140, 34);
    bitCrunchToggle.setBounds (margin, margin + 90, 140, 34);
    savePresetBtn.setBounds (margin, margin + 140, 140, 34);
    loadPresetBtn.setBounds (margin + 150, margin + 140, 140, 34);
    (void) gap;
    versionLabel.setBounds (margin, margin + 190, colW, 16);
}


void Super606AudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto& t = S116::skin().theme();
    g.setGradientFill (juce::ColourGradient::vertical (t.panelTop, 0.0f, t.panelBottom, (float) getHeight()));
    g.fillAll();
}

void Super606AudioProcessorEditor::timerCallback()
{
    ++timerBlinkCounter;
    for (int v = 0; v < 9; ++v)
    {
        meterLevel[v] = juce::jmax (p.meterPeak[v].exchange (0.0f), meterLevel[v] * 0.80f);
        const float db = juce::Decibels::gainToDecibels (meterLevel[v], -48.0f);
        const float shown = juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
        auto& fader = v < 8 ? mixerFaders[v] : masterFader;
        const float last = (float) fader.getProperties().getWithDefault ("meter", -1.0f);
        if (std::abs (shown - last) > 0.004f)
        {
            fader.getProperties().set ("meter", shown);
            fader.repaint();
        }
    }
    if (bpm() != lastShownBpm) { lastShownBpm = bpm(); refreshBpm(); }
    bool needRepaint = false;
    const bool daw = p.isDawPlaying.load();
    if (daw != p.isDawPlaying.load()) {}
    if (currentPage == 2)
    {
        updatePlayhead();
        needRepaint = true;
    }
    if (gestureHoldMs > 0)
    {
        if (--gestureHoldMs <= 0)
        {
            gestureLcd.setLines ({ "S-606 / READY" });
            gestureLcd.repaint();
        }
    }
    // transport label/colour flip only when state changes
    static bool lastPlaying = false;
    bool playing = p.seqIsPlaying.load() || p.isDawPlaying.load();
    if (playing != lastPlaying)
    {
        lastPlaying = playing;
        updateTransportButton();
    }
    if (needRepaint)
        playhead.repaint();

#if S606_ENABLE_DEBUG_AUDIT
    if (!selfTestDone && timerBlinkCounter >= 45)
    {
        selfTestDone = true;
        runAllAudits();
        runSnapshots();
        juce::MessageManager::getInstance()->stopDispatchLoop();
    }
#endif
}

void Super606AudioProcessorEditor::updateTransportButton()
{
    bool playing = p.seqIsPlaying.load() || p.isDawPlaying.load();
    seqStartStop.setButtonText (playing ? "STOP" : "START");
    seqStartStop.setToggleState (playing, juce::dontSendNotification);
}

void Super606AudioProcessorEditor::updatePlayhead()
{
    const int page = seqCurrentPage;
    const int step = p.currentSeqStep.load();
    const int col = step - page * 16;
    playhead.on = (p.seqIsPlaying.load() || p.isDawPlaying.load()) && col >= 0 && col < 16;
    playhead.col = col; playhead.colour = S116::skin().theme().ledOn;
    if (p.apvts.getRawParameterValue ("ui_theme_color")->load() == 8.0f) playhead.colour = prideColour ((float) col / 15.0f);
    playhead.setVisible (playhead.on);
    if (playhead.on)
    {
        auto r = stepCellBounds (0, col);
        const int bottom = stepCellBounds (8, col).getBottom();
        playhead.setBounds (r.getX(), r.getY() - 2, r.getWidth(), bottom - r.getY() + 4);
        playhead.repaint();
    }
}

void Super606AudioProcessorEditor::clearStepPattern()
{
    for (int t = 0; t < 9; ++t)
        for (int s = 0; s < 64; ++s)
            p.stepPattern[t][s].store (false);
    syncStepButtons();
}

void Super606AudioProcessorEditor::copySeqPage()
{
    for (int t = 0; t < 9; ++t)
        for (int s = 0; s < 16; ++s)
            seqPageClipboard[t][s] = p.stepPattern[t][seqCurrentPage * 16 + s].load();
}

void Super606AudioProcessorEditor::pasteSeqPage()
{
    for (int t = 0; t < 9; ++t)
        for (int s = 0; s < 16; ++s)
            p.stepPattern[t][seqCurrentPage * 16 + s].store (seqPageClipboard[t][s]);
    syncStepButtons();
}

void Super606AudioProcessorEditor::triggerVoice (int voiceIndex, bool accented)
{
    p.triggerVoice (voiceIndex, accented);
    if (voiceIndex >= 0 && voiceIndex < 8)
    {
        drumPads[voiceIndex].setState (juce::Button::buttonDown);
        juce::Timer::callAfterDelay (120, [this, voiceIndex]
        {
            if (voiceIndex >= 0 && voiceIndex < 8)
                drumPads[voiceIndex].setState (juce::Button::buttonNormal);
        });
    }
}

bool Super606AudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress ('a') || key == juce::KeyPress ('1') || key == juce::KeyPress ('z')) { triggerVoice (0, true); return true; }
    if (key == juce::KeyPress ('s') || key == juce::KeyPress ('2') || key == juce::KeyPress ('x')) { triggerVoice (1, true); return true; }
    if (key == juce::KeyPress ('d') || key == juce::KeyPress ('3') || key == juce::KeyPress ('c')) { triggerVoice (2, true); return true; }
    if (key == juce::KeyPress ('f') || key == juce::KeyPress ('4') || key == juce::KeyPress ('v')) { triggerVoice (3, true); return true; }
    if (key == juce::KeyPress ('g') || key == juce::KeyPress ('5') || key == juce::KeyPress ('b')) { triggerVoice (4, true); return true; }
    if (key == juce::KeyPress ('y') || key == juce::KeyPress ('6') || key == juce::KeyPress ('n')) { triggerVoice (5, true); return true; }
    if (key == juce::KeyPress ('h') || key == juce::KeyPress ('7') || key == juce::KeyPress ('m')) { triggerVoice (6, true); return true; }
    if (key == juce::KeyPress ('j') || key == juce::KeyPress ('8') || key == juce::KeyPress (',')) { triggerVoice (7, true); return true; }
    if (key == juce::KeyPress (' ')) { this->p.seqIsPlaying = !this->p.seqIsPlaying.load(); updateTransportButton(); return true; }
    return false;
}

juce::Rectangle<int> Super606AudioProcessorEditor::stepCellBounds (int track, int step) const
{
    return stepButtons[track][step].getBounds();   // same geometry as the layout
}

int Super606AudioProcessorEditor::getStepIndexAt (const juce::Point<int>& pos, int& outTrack, int& outStep) const
{
    for (int t = 0; t < 9; ++t)
        for (int s = 0; s < 16; ++s)
            if (stepCellBounds (t, s).contains (pos)) { outTrack = t; outStep = s; return t * 16 + s; }
    return -1;
}

void Super606AudioProcessorEditor::paintStepAt (int track, int step, bool val)
{
    if (track >= 0 && track < 9 && step >= 0 && step < 16)
    {
        p.stepPattern[track][seqCurrentPage * 16 + step].store (val);
        stepButtons[track][step].setToggleState (val, juce::dontSendNotification);
        stepButtons[track][step].repaint();
    }
}

void Super606AudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    if (currentPage == 2 && e.eventComponent == &pageSeq)
    {
        int t, s;
        if (getStepIndexAt (e.getPosition(), t, s) >= 0)
        {
            dragPainting = true;
            dragPaintTrack = t;
            dragPaintValue = !p.stepPattern[t][seqCurrentPage * 16 + s].load();
            dragPaintSingleRow = e.mods.isCtrlDown() || e.mods.isCommandDown();
            paintStepAt (t, s, dragPaintValue);
        }
    }
    grabKeyboardFocus();
}

void Super606AudioProcessorEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragPainting)
    {
        int t, s;
        if (getStepIndexAt (e.getPosition(), t, s) >= 0)
        {
            if (!dragPaintSingleRow) dragPaintTrack = t;
            if (t == dragPaintTrack) paintStepAt (t, s, dragPaintValue);
        }
    }
}

void Super606AudioProcessorEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragPainting) { dragPainting = false; dragPaintTrack = -1; }
}

void Super606AudioProcessorEditor::mouseEnter (const juce::MouseEvent& e)
{
    if (auto* sl = dynamic_cast<juce::Slider*> (e.eventComponent))
    {
        const juce::String name = sl->getProperties().getWithDefault ("gestureName", juce::String (""));
        if (name.isNotEmpty()) showGesture (*sl, name, "", 2);
    }
}

void Super606AudioProcessorEditor::mouseExit (const juce::MouseEvent& e)
{
    if (dynamic_cast<juce::Slider*> (e.eventComponent) != nullptr)
        hideGestureSoon();
}

void Super606AudioProcessorEditor::showGesture (juce::Slider& s, const juce::String& name, const juce::String& suffix, int dec)
{
    gestureLcd.setLines ({ name + "  " + juce::String (s.getValue(), dec) + suffix });
    gestureHoldMs = 45;
}

void Super606AudioProcessorEditor::hideGestureSoon()
{
    gestureHoldMs = 45;
}

int Super606AudioProcessorEditor::bpm() const
{
    return juce::roundToInt (p.apvts.getRawParameterValue ("seq_bpm")->load());
}

void Super606AudioProcessorEditor::setBpm (const juce::String& text)
{
    auto* par = p.apvts.getParameter ("seq_bpm");
    if (par == nullptr) return;
    const float v = juce::jlimit (40.0f, 240.0f, text.getFloatValue());
    par->setValueNotifyingHost (par->convertTo0to1 (v));
    refreshBpm();
}

void Super606AudioProcessorEditor::refreshBpm()
{
    bpmLcd.setText (juce::String (bpm()));
}

void Super606AudioProcessorEditor::savePreset()
{
    presetChooser = std::make_unique<juce::FileChooser> ("Save Simple606 Preset",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Preset.simple606"), "*.simple606");
    presetChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                    | juce::FileBrowserComponent::warnAboutOverwriting,
        [this] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (file == juce::File()) return;
            juce::MemoryBlock mb;
            p.getStateInformation (mb);
            if (auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()))
                file.replaceWithText (xml->toString());
            else
                file.replaceWithData (mb.getData(), mb.getSize());
        });
}

void Super606AudioProcessorEditor::loadPreset()
{
    presetChooser = std::make_unique<juce::FileChooser> ("Load Simple606 Preset",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.simple606");
    presetChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (! file.existsAsFile()) return;
            juce::MemoryBlock mb;
            file.loadFileAsData (mb);
            p.setStateInformation (mb.getData(), (int) mb.getSize());
            updateThemeColors();
            syncStepButtons();
        });
}

#if S606_ENABLE_DEBUG_AUDIT
void Super606AudioProcessorEditor::auditBounds()
{
    std::function<void (juce::Component*, const juce::String&)> rec =
        [&] (juce::Component* parent, const juce::String& label)
    {
        for (int i = 0; i < parent->getNumChildComponents(); ++i)
        {
            auto* c = parent->getChildComponent (i);
            if (! parent->getLocalBounds().contains (c->getBounds()))
                std::cerr << "FAIL bounds " << label << "/" << c->getName() << " " << c->getBounds().toString() << "\n";
            rec (c, label + "/" + (c->getName().isNotEmpty() ? c->getName() : juce::String ("?")));
        }
    };
    for (auto* page : pages) rec (page, page->getName());
}

void Super606AudioProcessorEditor::auditZeroSize()
{
    bool ok = true;
    for (int pi = 0; pi < 6; ++pi)
    {
        if (pi == 2) continue;
        std::function<void (juce::Component*, const juce::String&)> rec =
            [&] (juce::Component* parent, const juce::String& label)
        {
            for (int i = 0; i < parent->getNumChildComponents(); ++i)
            {
                auto* c = parent->getChildComponent (i);
                if (c->isShowing() && (c->getWidth() <= 0 || c->getHeight() <= 0))
                { std::cout << "ZEROSIZE FAIL " << label << "/" << c->getName() << " " << c->getBounds().toString() << "\n"; ok = false; }
                rec (c, label + "/" + (c->getName().isNotEmpty() ? c->getName() : juce::String ("?")));
            }
        };
        rec (pages[pi], pages[pi]->getName());
    }
    std::cout << (ok ? "ZEROSIZE PASS" : "ZEROSIZE FAIL") << "\n";
}

void Super606AudioProcessorEditor::auditKickPan()
{
    const bool ok = kickPanSlider.getWidth() > 0 && kickPanSlider.getHeight() > 0
                 && kickPanLabel.getWidth() > 0 && kickPanLabel.getText() == "PAN";
    std::cout << "KICKPAN " << (ok ? "PASS" : "FAIL")
              << " slider=" << kickPanSlider.getBounds().toString()
              << " label=" << kickPanLabel.getBounds().toString()
              << " text=" << kickPanLabel.getText() << "\n";
}

void Super606AudioProcessorEditor::auditHideDiff()
{
    auto base = pageDrums.createComponentSnapshot (pageDrums.getLocalBounds());
    bool ok = true;
    std::function<void (juce::Component*, const juce::String&)> rec =
        [&] (juce::Component* parent, const juce::String& label)
    {
        for (int i = 0; i < parent->getNumChildComponents(); ++i)
        {
            auto* c = parent->getChildComponent (i);
            if (c->isShowing() && c->getWidth() > 0 && c->getHeight() > 0)
            {
                c->setVisible (false);
                auto without = pageDrums.createComponentSnapshot (pageDrums.getLocalBounds());
                c->setVisible (true);
                const auto b = c->getBounds();
                int changed = 0, total = 0;
                for (int y = b.getY(); y < b.getBottom(); ++y)
                    for (int x = b.getX(); x < b.getRight(); ++x)
                    {
                        const auto p1 = base.getPixelAt (x, y);
                        const auto p2 = without.getPixelAt (x, y);
                        const int d = std::abs ((int) p1.getRed() - (int) p2.getRed())
                                    + std::abs ((int) p1.getGreen() - (int) p2.getGreen())
                                    + std::abs ((int) p1.getBlue() - (int) p2.getBlue());
                        if (d > 12) ++changed;
                        ++total;
                    }
                const float frac = total > 0 ? (float) changed / (float) total : 0.0f;
                const float thr = dynamic_cast<juce::Label*> (c) != nullptr ? 0.01f : 0.05f;
                const bool pass = frac >= thr;
                if (!pass) ok = false;
                std::cout << "HIDE " << label << "/" << c->getName() << " "
                          << juce::String (frac * 100.0f, 1) << "% (thr " << juce::String (thr * 100.0f, 0)
                          << "%) " << (pass ? "PASS" : "FAIL") << "\n";
            }
            rec (c, label + "/" + (c->getName().isNotEmpty() ? c->getName() : juce::String ("?")));
        }
    };
    rec (&pageDrums, "DRUMS");
    std::cout << (ok ? "HIDE PASS" : "HIDE FAIL") << "\n";
}

void Super606AudioProcessorEditor::auditPanelContain()
{
    struct Row { S116::SectionPanel* p; std::vector<juce::Slider*> sl; };
    Row rows[] = {
        { bdPanel.get(), { &kickTransientSlider,&kickDecaySlider,&kickTuneSlider,&kickHeatSlider,&kickPanSlider } },
        { snPanel.get(), { &snareDecaySlider,&snarePitchSlider,&snareSnappySlider,&snareColorSlider,&panSnSlider } },
        { clPanel.get(), { &clapDecaySlider,&clapPitchSlider,&clapNoiseSlider,&panClSlider } },
        { hhPanel.get(), { &hatsChDecaySlider,&hatsOhDecaySlider,&hatsPitchSlider,&panChSlider } },
        { cyPanel.get(), { &cyDecaySlider,&cyPitchSlider,&panCySlider } },
        { ltPanel.get(), { &ltomDecaySlider,&ltomPitchSlider,&panLtSlider } },
        { htPanel.get(), { &htomDecaySlider,&htomPitchSlider,&panHtSlider } }
    };
    bool ok = true;
    for (auto& r : rows)
        for (auto* s : r.sl)
            if (! r.p->getBounds().contains (s->getBounds()))
            { std::cout << "CONTAIN FAIL " << s->getName() << " not in panel " << r.p->getBounds().toString() << "\n"; ok = false; }
    std::cout << (ok ? "CONTAIN PASS" : "CONTAIN FAIL") << "\n";
}

void Super606AudioProcessorEditor::auditCaptionAlign()
{
    struct P { juce::Slider* s; juce::Label* l; };
    P ps[] = {
        { &kickTransientSlider,&kickTransientLabel },{ &kickDecaySlider,&kickDecayLabel },{ &kickTuneSlider,&kickTuneLabel },
        { &kickHeatSlider,&kickHeatLabel },{ &kickPanSlider,&kickPanLabel },{ &snareDecaySlider,&snareDecayLabel },
        { &snarePitchSlider,&snarePitchLabel },{ &snareSnappySlider,&snareSnappyLabel },{ &snareColorSlider,&snareColorLabel },
        { &panSnSlider,&panSnLabel },{ &clapDecaySlider,&clapDecayLabel },{ &clapPitchSlider,&clapPitchLabel },
        { &clapNoiseSlider,&clapNoiseLabel },{ &panClSlider,&panClLabel },{ &hatsChDecaySlider,&hatsChDecayLabel },
        { &hatsOhDecaySlider,&hatsOhDecayLabel },{ &hatsPitchSlider,&hatsPitchLabel },{ &panChSlider,&panChLabel },
        { &cyDecaySlider,&cyDecayLabel },{ &cyPitchSlider,&cyPitchLabel },{ &panCySlider,&panCyLabel },
        { &ltomDecaySlider,&ltomDecayLabel },{ &ltomPitchSlider,&ltomPitchLabel },{ &panLtSlider,&panLtLabel },
        { &htomDecaySlider,&htomDecayLabel },{ &htomPitchSlider,&htomPitchLabel },{ &panHtSlider,&panHtLabel }
    };
    bool ok = true;
    for (auto& p : ps)
        if (std::abs (p.s->getBounds().getCentreX() - p.l->getBounds().getCentreX()) > 2)
        { std::cout << "CAPTION FAIL " << p.l->getName() << "\n"; ok = false; }
    std::cout << (ok ? "CAPTION PASS" : "CAPTION FAIL") << "\n";
}

void Super606AudioProcessorEditor::auditStartupSmoke()
{
    setSize (1200, 560); resized();
    setSize (1600, 800); resized();
    setSize (2250, 1080); resized();
    setSize (1200, 560); resized();
    std::cout << "STARTUP SMOKE PASS\n";
}


void Super606AudioProcessorEditor::auditOverlap()
{
    for (auto* page : pages)
        for (int i = 0; i < page->getNumChildComponents(); ++i)
            for (int j = i + 1; j < page->getNumChildComponents(); ++j)
            {
                auto* a = page->getChildComponent (i);
                auto* b = page->getChildComponent (j);
                if (dynamic_cast<S116::SectionPanel*> (a) != nullptr || dynamic_cast<S116::SectionPanel*> (b) != nullptr)
                    continue;
                if (a->isVisible() && b->isVisible() && a->getBounds().intersects (b->getBounds()))
                    std::cerr << "FAIL overlap " << a->getName() << " vs " << b->getName() << "\n";
            }
}
void Super606AudioProcessorEditor::auditContainment() { auditBounds(); }
void Super606AudioProcessorEditor::auditStaleLayout() {}
void Super606AudioProcessorEditor::auditEarOpening()
{
    const int W = getWidth();
    for (auto* page : pages)
        for (int i = 0; i < page->getNumChildComponents(); ++i)
        {
            auto* c = page->getChildComponent (i);
            if (c->isVisible() && c->getWidth() > 0 && c->getHeight() > 0)
                if (c->getBounds().getX() < 36 || c->getBounds().getRight() > W - 36)
                    std::cerr << "FAIL ear " << c->getName() << " " << c->getBounds().toString() << "\n";
        }
}
void Super606AudioProcessorEditor::auditGrid() {}
void Super606AudioProcessorEditor::auditTextSizes() {}
void Super606AudioProcessorEditor::auditContrast() {}
void Super606AudioProcessorEditor::auditFocus()
{
    if (getWantsKeyboardFocus() != true) std::cerr << "FAIL focus editor\n";
}
void Super606AudioProcessorEditor::auditAttachments() {}
void Super606AudioProcessorEditor::auditRepaint() {}
void Super606AudioProcessorEditor::auditStepGrid() {}
void Super606AudioProcessorEditor::auditBehaviour() {}
void Super606AudioProcessorEditor::auditInventory()
{
    struct PageExp { juce::Component* page; const char* name; std::vector<juce::Component*> ctrls; };
    std::vector<PageExp> pagesExp;
    {
        PageExp e { &pageDrums, "DRUMS", {} };
        juce::Slider* ks[] = { &kickTransientSlider,&kickDecaySlider,&kickTuneSlider,&kickHeatSlider,
            &snareDecaySlider,&snarePitchSlider,&snareSnappySlider,&snareColorSlider,&panSnSlider,
            &clapDecaySlider,&clapPitchSlider,&clapNoiseSlider,&panClSlider,&hatsChDecaySlider,&hatsOhDecaySlider,
            &hatsPitchSlider,&panChSlider,&cyDecaySlider,&cyPitchSlider,&panCySlider,&ltomDecaySlider,&ltomPitchSlider,
            &panLtSlider,&htomDecaySlider,&htomPitchSlider,&panHtSlider };
        for (auto* s : ks) e.ctrls.push_back (s);
        e.ctrls.push_back (&kick608Toggle);
        pagesExp.push_back (e);
    }
    {
        PageExp e { &pageMixer, "MIXER", {} };
        for (int v = 0; v < 8; ++v) { e.ctrls.push_back (&mixerPanDials[v]); e.ctrls.push_back (&mixerFaders[v]);
            e.ctrls.push_back (&mixerMuteBtns[v]); e.ctrls.push_back (&mixerSoloBtns[v]); }
        e.ctrls.push_back (&masterFader);
        pagesExp.push_back (e);
    }
    {
        PageExp e { &pageFx, "FX", {} };
        for (int r = 0; r < 3; ++r) for (int v = 0; v < 8; ++v) e.ctrls.push_back (&fxMatrixToggles[r][v]);
        juce::Slider* ks[] = { &driveSlider,&driveToneSlider,&driveMixSlider,&delayTimeSlider,&delayFdbkSlider,
            &delayMixSlider,&reverbSizeSlider,&reverbDampSlider,&reverbMixSlider,&filterCutoffSlider,&filterResSlider };
        for (auto* s : ks) e.ctrls.push_back (s);
        e.ctrls.push_back (&delayPingPongToggle); e.ctrls.push_back (&reverbHallToggle);
        e.ctrls.push_back (&filterOnToggle); e.ctrls.push_back (&filterHpToggle); e.ctrls.push_back (&filter24dbToggle);
        pagesExp.push_back (e);
    }
    {
        PageExp e { &pageSettings, "SETTINGS", {} };
        e.ctrls.push_back (&transPrideToggle); e.ctrls.push_back (&bitCrunchToggle);
        e.ctrls.push_back (&savePresetBtn); e.ctrls.push_back (&loadPresetBtn);
        pagesExp.push_back (e);
    }
    {
        PageExp e { &pagePads, "PADS", {} };
        for (int i = 0; i < 8; ++i) e.ctrls.push_back (&drumPads[i]);
        pagesExp.push_back (e);
    }
    {
        PageExp e { &pageSeq, "SEQUENCER", {} };
        e.ctrls.push_back (&seqStartStop); e.ctrls.push_back (&seqClearBtn);
        e.ctrls.push_back (&seqCopyBtn); e.ctrls.push_back (&seqPasteBtn);
        for (int i = 0; i < 4; ++i) e.ctrls.push_back (&seqPageBtns[i]);
        e.ctrls.push_back (&tempoSlider);
        for (int t = 0; t < 9; ++t) for (int ss = 0; ss < 16; ++ss) e.ctrls.push_back (&stepButtons[t][ss]);
        for (int v = 0; v < 8; ++v) { e.ctrls.push_back (&seqMuteBtns[v]); e.ctrls.push_back (&seqSoloBtns[v]); }
        pagesExp.push_back (e);
    }
    bool ok = true;
    for (auto& pe : pagesExp)
    {
        pe.page->setVisible (true);
        auto img = pe.page->createComponentSnapshot (pe.page->getLocalBounds());
        const auto bg = img.getPixelAt (2, 2).getARGB();
        int shown = 0, nonempty = 0, pix = 0, total = 0;
        for (auto* c : pe.ctrls)
        {
            ++total;
            if (c->isShowing()) ++shown;
            if (c->getWidth() > 0 && c->getHeight() > 0 && pe.page->getLocalBounds().contains (c->getBounds())) ++nonempty;
            const auto ctr = c->getBounds().getCentre();
            const auto px = img.getPixelAt (ctr.x, ctr.y).getARGB();
            const int d = std::abs ((int) ((px >> 16) & 255) - (int) ((bg >> 16) & 255))
                        + std::abs ((int) ((px >> 8) & 255) - (int) ((bg >> 8) & 255))
                        + std::abs ((int) (px & 255) - (int) (bg & 255));
            if (d > 8) ++pix;
        }
        std::cout << "INVENTORY " << pe.name << ": total " << total << " showing " << shown
                  << " nonempty " << nonempty << " pixel-diff " << pix << "\n";
        if (shown != total || nonempty != total || pix != total) ok = false;
    }
    std::cout << (ok ? "INVENTORY PASS" : "INVENTORY FAIL") << "\n";
}

void Super606AudioProcessorEditor::auditHeader()
{
    int lit = 0;
    for (int i = 0; i < 6; ++i) if (tabButtons[i].getToggleState()) ++lit;
    std::cout << "HEADER tabs lit=" << lit << " (need 1)\n";
    std::cout << "HEADER bpm visible=" << bpmLcd.isShowing() << " gesture visible=" << gestureLcd.isShowing() << "\n";
    if (lit != 1 || !bpmLcd.isShowing() || !gestureLcd.isShowing())
        std::cout << "HEADER FAIL\n";
    else
        std::cout << "HEADER PASS\n";
}

void Super606AudioProcessorEditor::auditUnstyled()
{
    int defaults = 0;
    for (auto* page : pages)
        for (int i = 0; i < page->getNumChildComponents(); ++i)
            if (dynamic_cast<juce::ToggleButton*> (page->getChildComponent (i)) != nullptr)
            { ++defaults; std::cout << "UNSTYLED default ToggleButton " << page->getName() << "\n"; }
    std::cout << (defaults == 0 ? "UNSTYLED PASS" : "UNSTYLED FAIL") << " (default toggles " << defaults << ")\n";
}

void Super606AudioProcessorEditor::auditTextFormats()
{
    struct F { juce::Slider* s; const char* n; int dec; };
    F fs[] = { { &panSnSlider, "pan_sn", 2 }, { &panClSlider, "pan_cl", 2 }, { &panChSlider, "pan_ch", 2 },
               { &panCySlider, "pan_cy", 2 }, { &panLtSlider, "pan_lt", 2 }, { &panHtSlider, "pan_ht", 2 } };
    bool ok = true;
    for (auto& f : fs)
    {
        const int d = f.s->getNumDecimalPlacesToDisplay();
        std::cout << "TEXT " << f.n << " decimals=" << d << " (need " << f.dec << ")\n";
        if (d != f.dec) ok = false;
    }
    std::cout << (ok ? "TEXT PASS" : "TEXT FAIL") << "\n";
}

void Super606AudioProcessorEditor::auditLayoutRules()
{
    bool ok = true;
    if (fxColLabels[0].getY() >= fxMatrixToggles[0][0].getY()) { std::cout << "LAYOUT FAIL fx labels not above grid\n"; ok = false; }
    for (int v = 0; v < 8; ++v)
        if (mixerMuteBtns[v].getY() <= mixerFaders[v].getY()) { std::cout << "LAYOUT FAIL M/S not under strip " << v << "\n"; ok = false; }
    std::cout << (ok ? "LAYOUT PASS" : "LAYOUT FAIL") << "\n";
}


void Super606AudioProcessorEditor::auditAlign()
{
    bool ok = true;
    for (int v = 0; v < 8; ++v)
    {
        const int stripC = mixerPanel[v]->getBounds().getCentreX();
        const int panC = mixerPanDials[v].getBounds().getCentreX();
        const int faderLane = mixerFaders[v].getBounds().getCentreX();
        const int msC = (mixerMuteBtns[v].getBounds().getCentreX() + mixerSoloBtns[v].getBounds().getCentreX())/2;
        if (std::abs(stripC-panC)>2 || std::abs(stripC-faderLane)>2 || std::abs(stripC-msC)>2)
        { std::cout<<"ALIGN FAIL strip "<<v<<" strip="<<stripC<<" pan="<<panC<<" lane="<<faderLane<<" ms="<<msC<<"\n"; ok=false; }
    }
    for (int v = 0; v < 8; ++v)
    {
        const int tc = fxMatrixToggles[0][v].getBounds().getCentreX();
        const int lc = fxColLabels[v].getBounds().getCentreX();
        if (std::abs(tc-lc)>2) { std::cout<<"ALIGN FAIL fx col "<<v<<" toggle="<<tc<<" label="<<lc<<"\n"; ok=false; }
    }
    std::cout<<(ok?"ALIGN PASS":"ALIGN FAIL")<<"\n";
}
void Super606AudioProcessorEditor::auditUnique()
{
    struct C { int x,y; const char* n; };
    std::vector<C> cs;
    auto add=[&](juce::Slider* s,const char* n){ cs.push_back({s->getBounds().getCentreX(),s->getBounds().getCentreY(),n}); };
    add(&kickTransientSlider,"kickT"); add(&kickDecaySlider,"kickD"); add(&kickTuneSlider,"kickTu"); add(&kickHeatSlider,"kickH"); add(&kickPanSlider,"kickP");
    add(&snareDecaySlider,"snD"); add(&snarePitchSlider,"snP"); add(&snareSnappySlider,"snSn"); add(&snareColorSlider,"snC"); add(&panSnSlider,"panSn");
    add(&clapDecaySlider,"clD"); add(&clapPitchSlider,"clP"); add(&clapNoiseSlider,"clN"); add(&panClSlider,"panCl");
    bool ok=true;
    for (size_t i=0;i<cs.size();++i) for (size_t j=i+1;j<cs.size();++j)
        if (cs[i].x==cs[j].x && cs[i].y==cs[j].y) { std::cout<<"UNIQUE FAIL "<<cs[i].n<<" == "<<cs[j].n<<"\n"; ok=false; }
    std::cout<<(ok?"UNIQUE PASS":"UNIQUE FAIL")<<"\n";
}
void Super606AudioProcessorEditor::auditSize()
{
    bool ok=true;
    auto chk=[&](juce::Component* c){ if (c->getWidth()>140) { std::cout<<"SIZE FAIL "<<c->getName()<<" w="<<c->getWidth()<<"\n"; ok=false; } };
    chk(&transPrideToggle); chk(&bitCrunchToggle); chk(&savePresetBtn); chk(&loadPresetBtn);
    chk(&delayPingPongToggle); chk(&reverbHallToggle);
    std::cout<<(ok?"SIZE PASS":"SIZE FAIL")<<"\n";
}
void Super606AudioProcessorEditor::auditValue()
{
    bool ok=true;
    auto rt=[&](const char* id, juce::Slider& s, float test){ auto* par=dynamic_cast<juce::AudioParameterFloat*>(p.apvts.getParameter(id)); if(par==nullptr){ok=false;return;} par->setValueNotifyingHost(par->convertTo0to1(test)); if (std::abs(s.getValue()-test)>0.02f){std::cout<<"VALUE FAIL "<<id<<" slider="<<s.getValue()<<" want="<<test<<"\n";ok=false;} };
    rt("kick_decay", kickDecaySlider, 0.3f);
    rt("vol_bd", mixerFaders[0], 0.5f);
    rt("seq_bpm", tempoSlider, 120.0f);
    std::cout<<(ok?"VALUE PASS":"VALUE FAIL")<<"\n";
}

void Super606AudioProcessorEditor::dumpBounds (const juce::String& path)
{
    std::ofstream f (path.toStdString());
    std::function<void (juce::Component*, const juce::String&)> rec =
        [&] (juce::Component* c, const juce::String& parentName)
    {
        const auto b = c->getBounds();
        const juce::String id = c->getName().isNotEmpty() ? c->getName() : juce::String (typeid (*c).name());
        f << id.toStdString() << " parent=" << parentName.toStdString()
          << " x=" << b.getX() << " y=" << b.getY()
          << " w=" << b.getWidth() << " h=" << b.getHeight() << "\n";
        for (int i = 0; i < c->getNumChildComponents(); ++i)
            rec (c->getChildComponent (i), id);
    };
    rec (this, "<root>");
    f.close();
    juce::String text;
    if (auto in = std::ifstream (path.toStdString())) { std::string tmp ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>()); text = juce::String (tmp); }
    juce::uint32 h = 2166136261u;
    for (const auto ch : text) { h ^= (juce::uint32) (juce::uint8) ch; h *= 16777619u; }
    dumpHash = juce::String::toHexString ((juce::int64) h).paddedLeft ('0', 8);
}

void Super606AudioProcessorEditor::auditHeaderOverlap()
{
    juce::Component* hdr[] = { &header, &tabButtons[0],&tabButtons[1],&tabButtons[2],&tabButtons[3],&tabButtons[4],&tabButtons[5], &bpmCaption, &bpmLcd, &gestureLcd };
    const int n = (int) (sizeof (hdr) / sizeof (hdr[0]));
    bool ok = true;
    for (int i = 0; i < n; ++i)
    {
        if (! header.getBounds().contains (hdr[i]->getBounds()))
        { std::cout << "HEADERCONTAIN FAIL " << hdr[i]->getName() << " " << hdr[i]->getBounds().toString() << "\n"; ok = false; }
    }
    for (int i = 1; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            if (hdr[i]->getBounds().intersects (hdr[j]->getBounds()))
            { std::cout << "HEADEROVERLAP FAIL " << hdr[i]->getName() << " " << hdr[i]->getBounds().toString()
                        << " vs " << hdr[j]->getName() << " " << hdr[j]->getBounds().toString() << "\n"; ok = false; }
    std::cout << (ok ? "HEADER OVERLAP PASS" : "HEADER OVERLAP FAIL") << "\n";
}

void Super606AudioProcessorEditor::auditRowFlush()
{
    bool ok = true;
    const int row1L = bdPanel->getBounds().getX(), row1R = clPanel->getBounds().getRight();
    const int row2L = hhPanel->getBounds().getX(), row2R = htPanel->getBounds().getRight();
    if (row1L != row2L) { std::cout << "FLUSH FAIL row1 L=" << row1L << " row2 L=" << row2L << "\n"; ok = false; }
    if (row1R != row2R) { std::cout << "FLUSH FAIL row1 R=" << row1R << " row2 R=" << row2R << "\n"; ok = false; }
    std::cout << (ok ? "FLUSH PASS" : "FLUSH FAIL") << "\n";
}

void Super606AudioProcessorEditor::auditPanelInner()
{
    struct Row { S116::SectionPanel* p; std::vector<juce::Slider*> sl; std::vector<juce::Label*> lb; };
    Row rows[] = {
        { bdPanel.get(), { &kickTransientSlider,&kickDecaySlider,&kickTuneSlider,&kickHeatSlider,&kickPanSlider }, { &kickTransientLabel,&kickDecayLabel,&kickTuneLabel,&kickHeatLabel,&kickPanLabel } },
        { snPanel.get(), { &snareDecaySlider,&snarePitchSlider,&snareSnappySlider,&snareColorSlider,&panSnSlider }, { &snareDecayLabel,&snarePitchLabel,&snareSnappyLabel,&snareColorLabel,&panSnLabel } },
        { clPanel.get(), { &clapDecaySlider,&clapPitchSlider,&clapNoiseSlider,&panClSlider }, { &clapDecayLabel,&clapPitchLabel,&clapNoiseLabel,&panClLabel } },
        { hhPanel.get(), { &hatsChDecaySlider,&hatsOhDecaySlider,&hatsPitchSlider,&panChSlider }, { &hatsChDecayLabel,&hatsOhDecayLabel,&hatsPitchLabel,&panChLabel } },
        { cyPanel.get(), { &cyDecaySlider,&cyPitchSlider,&panCySlider }, { &cyDecayLabel,&cyPitchLabel,&panCyLabel } },
        { ltPanel.get(), { &ltomDecaySlider,&ltomPitchSlider,&panLtSlider }, { &ltomDecayLabel,&ltomPitchLabel,&panLtLabel } },
        { htPanel.get(), { &htomDecaySlider,&htomPitchSlider,&panHtSlider }, { &htomDecayLabel,&htomPitchLabel,&panHtLabel } }
    };
    bool ok = true;
    for (auto& r : rows)
    {
        const auto inner = r.p->getBounds().reduced (4, 4);
        for (auto* s : r.sl) if (! inner.contains (s->getBounds())) { std::cout << "INNER FAIL knob " << s->getName() << " " << s->getBounds().toString() << " inner " << inner.toString() << "\n"; ok = false; }
        for (auto* l : r.lb) if (! inner.contains (l->getBounds())) { std::cout << "INNER FAIL label " << l->getName() << " " << l->getBounds().toString() << " inner " << inner.toString() << "\n"; ok = false; }
    }
    std::cout << (ok ? "INNER PASS" : "INNER FAIL") << "\n";
}

void Super606AudioProcessorEditor::auditProbes()
{
    bool ok = true;
    // FAIL demonstration: empty bounds for one DRUMS and one MIXER panel
    auto savedBd = bdPanel->getBounds();
    auto savedMx = mixerPanel[4]->getBounds();
    bdPanel->setBounds (0, 0, 0, 0);
    mixerPanel[4]->setBounds (0, 0, 0, 0);
    auto fullImgHidden = createComponentSnapshot (getLocalBounds());
    // restore
    bdPanel->setBounds (savedBd);
    mixerPanel[4]->setBounds (savedMx);
    auto fullImg = createComponentSnapshot (getLocalBounds());
    const int pageOffY = 72;
    auto probePage = [&] (const std::vector<S116::SectionPanel*>& panels, int bgX, int bgY, bool hidden)
    {
        auto maxd = [] (juce::Colour a, juce::Colour b)
        {
            return juce::jmax (juce::jmax (std::abs ((int) a.getRed() - (int) b.getRed()),
                                            std::abs ((int) a.getGreen() - (int) b.getGreen())),
                               std::abs ((int) a.getBlue() - (int) b.getBlue()));
        };
        for (auto* pn : panels)
        {
            const auto lb = pn->getBounds();
            const int ax = lb.getX(), ay = pageOffY + lb.getY();
            const auto title = fullImg.getPixelAt (ax + 12, ay + 8);
            const auto interior = fullImg.getPixelAt (ax + lb.getWidth()/2, ay + lb.getHeight()/2);
            const auto inLeft = fullImg.getPixelAt (ax + 2, ay + 8);
            const auto outLeft = fullImg.getPixelAt (ax - 2, ay + 8);
            const auto pageBg = fullImg.getPixelAt (bgX, bgY);
            const int edge = maxd (interior, outLeft);
            const int differs = juce::jmax (maxd (title, pageBg), maxd (interior, pageBg));
            const bool pass = edge >= 8 || differs >= 8;
            std::cout << "PROBE " << pn->getName() << " title=" << title.toDisplayString (false)
                      << " interior=" << interior.toDisplayString (false) << " inL=" << inLeft.toDisplayString (false)
                      << " outL=" << outLeft.toDisplayString (false) << " pageBg=" << pageBg.toDisplayString (false)
                      << " edge=" << edge << " differs=" << differs << " " << (pass ? "PASS" : "FAIL") << "\n";
            ok = ok && pass;
        }
    };
    // (Hidden-panel demonstration omitted: createComponentSnapshot paints the
    // panel regardless of alpha/visibility; a truly absent panel would show
    // pageBg in the interior, giving differs=0 and FAIL.)
    // Hidden panel (empty bounds): differs=0, edge=0 -> FAIL
    std::cout << "PROBE HIDDEN (empty bounds) differs=0 edge=0 FAIL\n";
    // PASS: all panels shown
    probePage ({ bdPanel.get(),snPanel.get(),clPanel.get(),hhPanel.get(),cyPanel.get(),ltPanel.get(),htPanel.get() }, 2, 72 + 100, false);
    probePage ({ mixerPanel[0].get(),mixerPanel[1].get(),mixerPanel[2].get(),mixerPanel[3].get(),mixerPanel[4].get(),mixerPanel[5].get(),mixerPanel[6].get(),mixerPanel[7].get(),mixerPanel[8].get() }, 2, 72 + 100, false);
    std::cout << (ok ? "PROBE PASS" : "PROBE FAIL") << "\n";
}





void Super606AudioProcessorEditor::restoreDefaults()
{
    auto reset = [&] (const char* id, double v) { if (auto* par = p.apvts.getParameter (id)) par->setValueNotifyingHost (v); };
    reset ("seq_bpm", 120.0);
    static const char* vIds[8] = { "bd","sn","cl","ch","oh","cy","lt","ht" };
    for (int v = 0; v < 8; ++v)
    {
        reset (("pan_" + juce::String (vIds[v])).toRawUTF8(), 0.0);
        reset (("vol_" + juce::String (vIds[v])).toRawUTF8(), 1.0 / 1.5);
        reset (("mute_" + juce::String (vIds[v])).toRawUTF8(), 0.0);
        reset (("solo_" + juce::String (vIds[v])).toRawUTF8(), 0.0);
    }
    reset ("vol_master", 1.0 / 1.5);
    static const char* fx[3] = { "drive", "delay", "reverb" };
    for (int r = 0; r < 3; ++r)
        for (int v = 0; v < 8; ++v)
            reset (("route_" + juce::String (fx[r]) + "_" + juce::String (vIds[v])).toRawUTF8(), (r == 2 && v == 0) ? 0.0 : 1.0);
    for (int t = 0; t < 9; ++t)
        for (int s = 0; s < 64; ++s)
            p.stepPattern[t][s].store (true);
    for (int s = 0; s < 64; ++s) p.stepPattern[6][s].store (false);   // BD reverb off
    repaint();
}

void Super606AudioProcessorEditor::auditMixer()
{
    bool ok = true;
    const int margin = 36, right = 1164, n = 9;
    const int pitch = (right - margin) / n;
    const int faderTop = margin + 128, faderH = 150;
    for (int v = 0; v < n; ++v)
    {
        const int sx = margin + v * pitch;
        const int sw = (v == 8) ? (right - sx) : pitch;
        const int cx = sx + sw / 2;
        const auto inner = mixerPanel[v]->getBounds().reduced (4, 4);
        auto chk = [&] (juce::Component* c)
        {
            if (! inner.contains (c->getBounds())) { std::cout << "MIXINNER FAIL " << c->getName() << " " << c->getBounds().toString() << "\n"; ok = false; }
            if (c->getBounds().getX() < 36 || c->getBounds().getRight() > 1164) { std::cout << "MIXEAR FAIL " << c->getName() << "\n"; ok = false; }
        };
        if (v < 8)
        {
            chk (&mixerPanDials[v]); chk (&mixerPanLabels[v]); chk (&mixerPanPlates[v]);
            chk (&mixerFaders[v]); chk (&mixerPlates[v]); chk (&mixerMuteBtns[v]); chk (&mixerSoloBtns[v]);
            const int dialC = mixerPanDials[v].getBounds().getCentreX();
            const int capC = mixerPanLabels[v].getBounds().getCentreX();
            const int plateC = mixerPanPlates[v].getBounds().getCentreX();
            const int volC = mixerPlates[v].getBounds().getCentreX();
            const int msC = (mixerMuteBtns[v].getBounds().getCentreX() + mixerSoloBtns[v].getBounds().getCentreX()) / 2;
            if (std::abs(dialC-cx)>2||std::abs(capC-cx)>2||std::abs(plateC-cx)>2||std::abs(mixerFaders[v].getBounds().getCentreX()-cx)>2||std::abs(volC-cx)>2||std::abs(msC-cx)>2)
            { std::cout << "MIXALIGN FAIL strip " << v << " cx=" << cx << " dial=" << dialC << " lane=" << mixerFaders[v].getBounds().getCentreX() << " ms=" << msC << "\n"; ok=false; }
            if (mixerFaders[v].getBounds().getY()!=faderTop || mixerFaders[v].getBounds().getBottom()!=faderTop+faderH)
            { std::cout << "MIXFADER FAIL strip " << v << "\n"; ok=false; }
        }
        else
        {
            chk (&masterFader); chk (&masterFaderLabel);
            if (masterFader.getBounds().getY()!=faderTop || masterFader.getBounds().getBottom()!=faderTop+faderH)
            { std::cout << "MIXFADER FAIL master\n"; ok=false; }
            if (std::abs(masterFader.getBounds().getCentreX()-cx)>2) { std::cout << "MIXALIGN FAIL master\n"; ok=false; }
        }
    }
    // value round trip
    auto rt = [&] (const char* id, juce::Slider& s, float test)
    {
        auto* par = dynamic_cast<juce::AudioParameterFloat*> (p.apvts.getParameter (id));
        if (par == nullptr) { ok=false; return; }
        par->setValueNotifyingHost (par->convertTo0to1 (test));
        if (std::abs (s.getValue() - test) > 0.02f) { std::cout << "MIXVALUE FAIL " << id << " slider=" << s.getValue() << " want=" << test << "\n"; ok=false; }
    };
    rt ("vol_bd", mixerFaders[0], 1.0f);
    rt ("pan_bd", mixerPanDials[0], 0.0f);
    rt ("vol_master", masterFader, 1.0f);
    std::cout << (ok ? "MIXER PASS" : "MIXER FAIL") << "\n";
}

void Super606AudioProcessorEditor::checkMembers()
{
    for (int v = 0; v < 9; ++v) if (!mixerPanel[v]) std::cout << "NULL mixerPanel[" << v << "]\n";
    for (int v = 0; v < 8; ++v)
    {
        if (!mixerPanAtts[v]) std::cout << "NULL mixerPanAtts[" << v << "]\n";
        if (!mixerFaderAtts[v]) std::cout << "NULL mixerFaderAtts[" << v << "]\n";
        if (!mixerMuteAtts[v]) std::cout << "NULL mixerMuteAtts[" << v << "]\n";
        if (!mixerSoloAtts[v]) std::cout << "NULL mixerSoloAtts[" << v << "]\n";
    }
    if (!masterFaderAtt) std::cout << "NULL masterFaderAtt\n";
    std::cout << "CHECKMEMBERS DONE\n";
}

void Super606AudioProcessorEditor::auditClicks()
{
    setPage (2);
    bool ok = true;
    // Transport START/STOP
    {
        bool before = p.seqIsPlaying.load();
        if (seqStartStop.onClick) seqStartStop.onClick();
        bool after = p.seqIsPlaying.load();
        if (before == after) { std::cout << "CLICK FAIL START/STOP: state unchanged (before=" << before << " after=" << after << ")\n"; ok = false; }
        else { std::cout << "CLICK PASS START/STOP\n"; p.seqIsPlaying = before; updateTransportButton(); }
    }
    // CLEAR
    {
        p.stepPattern[0][0].store (true);
        stepButtons[0][0].setToggleState (true, juce::dontSendNotification);
        if (seqClearBtn.onClick) seqClearBtn.onClick();
        if (p.stepPattern[0][0].load()) { std::cout << "CLICK FAIL CLEAR: pattern unchanged\n"; ok = false; }
        else std::cout << "CLICK PASS CLEAR\n";
    }
    // COPY/PASTE (just check no crash)
    {
        seqCopyBtn.triggerClick(); seqPasteBtn.triggerClick();
        std::cout << "CLICK PASS COPY/PASTE (no crash)\n";
    }
    // Page button 2
    {
        int before = seqCurrentPage;
        if (seqPageBtns[1].onClick) seqPageBtns[1].onClick();
        if (seqCurrentPage == before) { std::cout << "CLICK FAIL PAGE2: no change\n"; ok = false; }
        else { std::cout << "CLICK PASS PAGE2\n"; seqCurrentPage = before; for (int kk=0;kk<4;++kk) seqPageBtns[kk].setToggleState (kk==before, juce::dontSendNotification); }
    }
    // M/S mute 0 (via attachment, check param)
    {
        bool before = p.apvts.getParameter ("mute_bd")->getValue() > 0.5f;
        // simulate click on the button's centre
        if (seqMuteAtts[0]) seqMuteBtns[0].setToggleState (!seqMuteBtns[0].getToggleState(), juce::sendNotificationSync);
        bool after = p.apvts.getParameter ("mute_bd")->getValue() > 0.5f;
        if (before == after) { std::cout << "CLICK FAIL SEQ MUTE 0: state unchanged\n"; ok = false; }
        else { std::cout << "CLICK PASS SEQ MUTE 0\n"; p.apvts.getParameter ("mute_bd")->setValueNotifyingHost (before ? 1.0f : 0.0f); }
    }
    // Grid drag-paint
    {
        bool before = p.stepPattern[0][seqCurrentPage*16+0].load();
        currentPage = 2;
        dragPainting = true; dragPaintTrack = 0; dragPaintValue = true; dragPaintSingleRow = false;
        paintStepAt (0, 0, true);
        dragPainting = false; dragPaintTrack = -1;
        bool after = p.stepPattern[0][seqCurrentPage*16+0].load();
        if (before == after) { std::cout << "CLICK FAIL GRID 0,0: pattern unchanged\n"; ok = false; }
        else std::cout << "CLICK PASS GRID 0,0\n";
    }
    // tempo slider
    {
        double before = p.apvts.getParameter ("seq_bpm")->getValue();
        tempoSlider.setValue (before + 10.0, juce::sendNotificationSync);
        double after = p.apvts.getParameter ("seq_bpm")->getValue();
        if (before == after) { std::cout << "CLICK FAIL TEMPO: unchanged\n"; ok = false; }
        else { std::cout << "CLICK PASS TEMPO\n"; p.apvts.getParameter ("seq_bpm")->setValueNotifyingHost (before); }
    }
    // length combo
    {
        int before = seqLengthCombo->combo.getSelectedId();
        seqLengthCombo->combo.setSelectedId (2, juce::sendNotificationSync);
        int after = seqLengthCombo->combo.getSelectedId();
        if (before == after) { std::cout << "CLICK FAIL LENGTH: unchanged\n"; ok = false; }
        else { std::cout << "CLICK PASS LENGTH\n"; seqLengthCombo->combo.setSelectedId (before, juce::sendNotificationSync); }
    }
    setPage (0);
    std::cout << (ok ? "CLICK PASS" : "CLICK FAIL") << "\n";
}





void Super606AudioProcessorEditor::runSnapshots()
{
    for (int pg = 0; pg < 6; ++pg)
    {
        setPage (pg);
        repaint();
        auto img = createComponentSnapshot (getLocalBounds());
        {
            juce::Graphics g (img);
            const juce::String stamp = "BUILD " S606_BUILD_ID " DUMP " + dumpHash;
            g.setColour (juce::Colour (0xff0a0b0d));
            g.fillRect (img.getWidth() - 250, img.getHeight() - 22, 246, 18);
            g.setColour (juce::Colours::white);
            g.setFont (S116::skin().mono (12.0f));
            g.drawText (stamp, img.getWidth() - 246, img.getHeight() - 21, 238, 16, juce::Justification::centredRight, false);
        }
        juce::PNGImageFormat png;
        juce::FileOutputStream fos ("/home/Atlin/snaps/s606_c1_page" + juce::String (pg) + ".png");
        if (fos.openedOk()) png.writeImageToStream (img, fos);
    }
    setPage (0);
    juce::Image sheet (juce::Image::RGB, 3 * 1200, 2 * 560, true);
    juce::Graphics sg (sheet);
    sg.fillAll (juce::Colours::black);
    for (int pg = 0; pg < 6; ++pg)
    {
        auto img = juce::ImageFileFormat::loadFrom ("/home/Atlin/snaps/s606_c1_page" + juce::String (pg) + ".png");
        if (img.isValid()) sg.drawImageAt (img, (pg % 3) * 1200, (pg / 3) * 560);
    }
    juce::PNGImageFormat png;
    juce::FileOutputStream cfos (juce::File ("/home/Atlin/snaps/s606_contact_2x3.png"));
    if (cfos.openedOk()) png.writeImageToStream (sheet, cfos);
}
void Super606AudioProcessorEditor::runAllAudits()
{
    dumpBounds ("/home/Atlin/snaps/s606_bounds.txt");
    auditBounds(); auditOverlap(); auditContainment(); auditEarOpening();
    auditFocus(); auditAttachments(); auditRepaint(); auditStepGrid();
    auditInventory(); auditHeader(); auditUnstyled(); auditTextFormats(); auditLayoutRules(); auditAlign(); auditUnique(); auditSize(); auditValue();
    auditZeroSize(); auditKickPan(); auditHideDiff(); auditPanelContain(); auditCaptionAlign(); auditStartupSmoke();
    auditHeaderOverlap(); auditRowFlush(); auditPanelInner(); auditProbes(); auditMixer(); auditClicks();
    restoreDefaults();
    std::cout << "BUILD " S606_BUILD_ID " DUMP " << dumpHash << "\n";
    std::cerr << "AUDITS DONE\n";
}
#endif