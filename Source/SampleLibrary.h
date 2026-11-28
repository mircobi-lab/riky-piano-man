#pragma once
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>
#include <atomic>

// Dove stanno i pianoforti da scaricare e come si installano.
// I campioni NON sono dentro il plugin: si scaricano invariati, con le note degli autori, nella cartella Musica/Riky Piano Man.
//  0 Maestro Concert Grand (Yamaha CF-3, Mats Helgesson 2003): dal repository ufficiale sfzinstruments su GitHub.
//    La licenza non consente di modificarli e ridistribuirli.
//  1 Accurate-Salamander Grand Piano V6.2 (Yamaha C5, Alexander Holm, remaster di Chisato Yamauchi): da archive.org,
//    licenza CC BY 3.0. Se archive.org non lo dà, si installa da solo il 2.
//  2 Salamander Grand Piano V3 (stesse registrazioni del Yamaha C5, senza remaster): da sfzinstruments su GitHub, CC BY 3.0.
namespace riky
{
struct PianoSource
{
    const char* name;            // nome breve (display, cartella)
    const char* spoken;          // per il lettore di schermo
    const char* url;             // archivio ZIP; più indirizzi separati da | (si prova il successivo se uno non risponde)
    const char* from;            // da dove (display)
    const char* folder;          // cartella in Musica/Riky Piano Man
    const char* md5;             // impronta dell'archivio (vuota se il server non la garantisce)
    juce::int64 bytes;           // dimensione dell'archivio
    const char* sampleWildcard;  // campioni da contare per dire che l'installazione è completa
    int minSamples;
    const char* credits;         // autori e licenza, per la finestra di conferma
};

class SampleLibrary : private juce::Thread
{
public:
    // Maestro: versione fissata del repository (commit del 23 agosto 2020, l'ultima)
    static constexpr const char* repoCommit = "717078b450eccc4a7733755f4b5973426ebc23e9";
    static constexpr const char* repoUrl = "https://github.com/sfzinstruments/MatsHelgesson.MaestroConcertGrandPiano";
    static constexpr const char* sfzName = "Maestro Concert Grand.sfz";
    static constexpr juce::int64 expectedBytes = 268000000;   // circa 256 MB di FLAC
    enum Piano { maestro = 0, salamander = 1, salamanderV3 = 2, numPianos = 3 };
    static juce::File installedC5();                          // Accurate se c'è, altrimenti il Salamander V3, altrimenti vuoto
    static const PianoSource& source (int piano);

    enum class State { idle, downloading, extracting, done, failed, verifying };

    SampleLibrary();
    ~SampleLibrary() override;

    static juce::File baseFolder();                           // Musica/Riky Piano Man
    static juce::File installFolder (int piano = maestro);    // Musica/Riky Piano Man/<cartella del pianoforte>
    static juce::File findSfz (const juce::File& folder);     // Maestro: cerca il file .sfz nella cartella (fino a 2 livelli)
    static juce::File findPianoSfz (int piano, const juce::File& folder);   // il file .sfz giusto di quel pianoforte
    static bool looksComplete (const juce::File& sfz);        // Maestro: ci sono il file e i campioni?
    static bool looksComplete (int piano, const juce::File& sfz);
    static juce::File installed (int piano);                  // file .sfz se il pianoforte è installato, altrimenti vuoto

    // percorso scelto dall'utente, condiviso fra tutte le istanze e l'app
    static juce::File savedSfz();
    static void saveSfz (const juce::File&);
    static juce::File locate();                               // scelto dall'utente, altrimenti cartella predefinita
    static void addRecent (const juce::File&);                // ultimi file aperti (fino a 10)
    static juce::Array<juce::File> recent();
    static juce::Array<juce::File> findAllSfz (const juce::File& folder, int maxFiles = 300);   // libreria: tutti i .sfz della cartella

    void startInstall (int piano = maestro);                  // download + controllo + estrazione in un thread
    int installing() const noexcept { return pianoValue.load(); }   // pianoforte dell'ultima installazione
    void cancel();
    State state() const noexcept { return (State) stateValue.load(); }
    float progress() const noexcept { return progressValue.load(); }      // 0..1 (stima se il server non dà la lunghezza)
    juce::int64 bytesDone() const noexcept { return bytes.load(); }
    juce::String errorText() const;
    juce::String fallbackText() const;                        // non vuoto se il C5 è passato alla versione originale
    std::function<void (const juce::File& sfz)> onInstalled;  // thread dei messaggi
    std::function<void()> onProgress;                         // thread dei messaggi

private:
    std::atomic<int> stateValue { (int) State::idle }, pianoValue { maestro };
    std::atomic<float> progressValue { 0.f };
    std::atomic<juce::int64> bytes { 0 };
    mutable juce::CriticalSection lock;
    juce::String error, fallbackNote;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);

    void run() override;
    void fail (const juce::String&);
    void post (std::function<void()>);
};
}
