#pragma once
#include "MBStudioMidi.h"
#include "Params.h"
#include "PianoEngine.h"
#include "SampleLibrary.h"
#include "Sequencer.h"
#include "Exporter.h"
#include "PostChain.h"
#include "Cues.h"
#include "Voicing.h"
#include "Presets.h"
#include "LayerSounds.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <map>
#include <cstring>

class RikyProcessor : public juce::AudioProcessor, private juce::Timer, private juce::AudioProcessorValueTreeState::Listener
{
public:
    RikyProcessor();
    ~RikyProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    // programmi dell'host = preset del suono su misura (fabbrica e utente)
    int getNumPrograms() override { return juce::jmax (1, riky::presets::count()); }
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override { selectPreset (index); }
    const juce::String getProgramName (int index) override { return riky::presets::name (index); }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- thread dei messaggi
    void loadPiano (const juce::File& sfz);          // un file .sfz: il Maestro o qualsiasi altro strumento SFZ
    void resetSfzControls();                         // SFZ CONTROLS ai valori scritti nel file
    void loadDemo();                                 // "Riky's Theme" nel sequencer
    // comandi del sequencer (pannello, scorciatoie, controller MIDI con LEARN o MMC)
    void togglePlay();
    void stopSong();
    void toggleRecord();
    double countInSeconds() const;
    riky::Cues cues;
    std::function<void()> showAudioSettings;         // solo nell'app autonoma: finestra Audio e MIDI
    bool exportSong (const juce::File& dest, riky::Exporter::Format);   // render offline del brano del sequencer
    void installPiano (int piano = riky::SampleLibrary::maestro) { library.startInstall (piano); }
    bool libraryBusy() const noexcept
    {
        const auto ls = library.state();
        using S = riky::SampleLibrary::State;
        return ls == S::downloading || ls == S::verifying || ls == S::extracting;
    }
    bool selectPreset (int index);                   // applica un preset e lo ricorda
    juce::File saveUserPreset (const juce::String& name);
    std::atomic<int> currentPreset { 0 }, programRequest { -1 };   // program change dal MIDI: preset scelto nel timer
    bool presetEdited() const noexcept { return edited.load(); }   // un parametro del suono è cambiato dopo il preset

    float outputLevel() const noexcept { return level.load(); }
    void requestPanic() noexcept { engine.requestPanic(); }

    juce::AudioProcessorValueTreeState state;
    juce::MidiKeyboardState keyboardState;
    mbstudio::midi::MidiMapper midiMap;
    riky::PianoEngine engine;
    riky::PianoEngine layer;                         // secondo strato: suono interno o pianoforte con feltro
    riky::SampleLibrary library;
    riky::Sequencer sequencer;
    riky::Exporter exporter;
    std::function<void()> onStatusChanged;           // per il pannello (thread dei messaggi)


private:
    std::atomic<float>* tone = nullptr, *tune = nullptr, *transpose = nullptr, *a4ref = nullptr, *velCurve = nullptr,
                       *quality = nullptr, *poly = nullptr, *temper = nullptr, *temperKey = nullptr,
                       *pedal = nullptr, *soft = nullptr, *softAmt = nullptr,
                       *roomOn = nullptr, *roomSize = nullptr, *roomDamp = nullptr, *roomMix = nullptr, *width = nullptr, *volume = nullptr;

    riky::PostChain post;
    double sr = 44100.0;
    std::atomic<float> level { 0.f };
    std::array<std::atomic<float>*, riky::numSlots> slots {};
    juce::String slotsFile;      // file a cui si riferiscono i valori degli SFZ CONTROLS (altrimenti si usano i valori del file)

    void timerCallback() override;
    void parameterChanged (const juce::String& paramId, float newValue) override;
    std::atomic<int> transportRequests { 0 };     // 1 play/stop, 2 stop, 4 rec (da MIDI, thread audio)
    std::atomic<float>* tempo = nullptr, *metro = nullptr, *countIn = nullptr, *cuesOn = nullptr;
    void engineChanged();
    void updateLayer();                              // carica il suono del secondo strato quando serve
    riky::VoiceSettings voiceSettings (bool hostPlaying, double bpm, double ppq) const;
    riky::EngineSettings layerSettings (const riky::EngineSettings& main) const;
    riky::Voicing voicing;
    juce::AudioBuffer<float> layerBuf;
    juce::MidiBuffer mainMidi, layerMidi;
    juce::SmoothedValue<float> layerGain;
    int layerLoaded = -2;                            // suono caricato nel secondo strato (-2 nessuno)
    juce::String layerFor;                           // file del pianoforte per cui è caricato il "pianoforte con feltro"
    std::atomic<bool> edited { false }, applyingPreset { false };
    // chiave confrontata come testo (strcmp): nessuna allocazione nel thread audio
    struct CStrLess { bool operator() (const char* a, const char* b) const noexcept { return std::strcmp (a, b) < 0; } };
    std::map<const char*, std::atomic<float>*, CStrLess> soundP;   // parametri della sezione MODIFICA
    float pv (const char* pid) const { return soundP.at (pid)->load(); }

    void notify();
    riky::EngineSettings engineSettings() const;
    riky::PostSettings postSettings() const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RikyProcessor)
};
