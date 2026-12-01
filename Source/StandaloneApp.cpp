/*  Applicazione Standalone di Riky Piano Man con lo stile MBStudio anche per finestra, menu e dialoghi.
    - al primo avvio abilita tutti gli ingressi MIDI collegati (tastiere e controller);
    - argomenti di prova: --sfz FILE.sfz  --install  --param ID=VALORE  --preset N  --page 1  --shot FILE.png  (salva un'immagine del pannello ed esce)        */
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_plugin_client/juce_audio_plugin_client.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#if JUCE_MAC
// Barra dei menu del Mac, come chiedono le linee guida Apple (HIG, The menu bar): menu dell'app con Informazioni e
// Impostazioni, poi File, Modifica, Vista, i menu dell'app, Finestra e Aiuto. I comandi sono gli stessi del campo
// Comando e delle scorciatoie del pannello; quelli che non si possono usare restano nel menu, disattivati.
// I menu sono quelli del sistema (non hanno il telaio nero) e sono in italiano come il resto dell'app.
class RikyMenuBar final : public juce::MenuBarModel
{
public:
    explicit RikyMenuBar (juce::ApplicationCommandManager& m) : cm (m) { setApplicationCommandManagerToWatch (&cm); }
    juce::StringArray getMenuBarNames() override { return { "File", "Modifica", "Vista", "Brano", "Finestra", "Aiuto" }; }
    juce::PopupMenu getMenuForIndex (int index, const juce::String&) override;
    void menuItemSelected (int, int) override {}
private:
    juce::ApplicationCommandManager& cm;
};
#endif

namespace menucmd
{
    enum : juce::CommandID
    {
        about = 0x52001, settings, open, save, exportMp3, exportWav, install, library,
        cut, copy, paste, selectAll, pagePiano, pageEdit, presetPrev, presetNext,
        play, record, stop, demo, metronome, learn, forget, panic, minimise, zoom, guide, shortcuts, website
    };
}

class RikyStandaloneApp final : public juce::JUCEApplication
{
public:
    RikyStandaloneApp()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = juce::CharPointer_UTF8 (JucePlugin_Name);
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX || JUCE_BSD
        o.folderName = "~/.config";
       #endif
        appProperties.setStorageParameters (o);
    }

    const juce::String getApplicationName() override     { return juce::CharPointer_UTF8 (JucePlugin_Name); }
    const juce::String getApplicationVersion() override  { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override           { return true; }
    void anotherInstanceStarted (const juce::String&) override {}

    void initialise (const juce::String& commandLine) override
    {
        auto* settings = appProperties.getUserSettings();
        const bool firstRun = ! settings->containsKey ("rikyFirstRunDone");
        settings->setValue ("rikyFirstRunDone", true);

        juce::LookAndFeel::setDefaultLookAndFeel (&hardwareLook);
        mainWindow = std::make_unique<juce::StandaloneFilterWindow> (getApplicationName(), mbstudio::ui::colours::chassisBottom,
                                                                     settings, false);
        if (firstRun)
            for (auto& dev : juce::MidiInput::getAvailableDevices())
                mainWindow->pluginHolder->deviceManager.setMidiInputDeviceEnabled (dev.identifier, true);
        // barra del titolo più alta: il pulsante Opzioni diventa alto 22 punti (Apple: almeno 20x20 per ogni controllo)
        mainWindow->setTitleBarHeight (30);
        mainWindow->setVisible (true);
        // finestra Audio e MIDI raggiungibile anche dal pannello (campo Comando "audio", Ctrl virgola)
        if (auto* p = dynamic_cast<RikyProcessor*> (mainWindow->getAudioProcessor()))
            p->showAudioSettings = [this] { if (mainWindow != nullptr) mainWindow->pluginHolder->showAudioSettingsDialog(); };
        // il pulsante Options della barra del titolo, con un nome italiano per il lettore di schermo
        for (auto* c : mainWindow->getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->getButtonText() == "Options")
            {
                b->setTitle ("Opzioni audio e MIDI");
                b->setHelpText ("Scheda audio, uscita, ingressi MIDI. Anche con Ctrl virgola o con il comando audio.");
            }
        // profilo del controller scelto dal nome della porta MIDI (solo se non ci sono gia' assegnazioni)
        if (auto* proc = dynamic_cast<RikyProcessor*> (mainWindow->getAudioProcessor()))
        {
            juce::StringArray ports;
            for (auto& dev : juce::MidiInput::getAvailableDevices())
                if (mainWindow->pluginHolder->deviceManager.isMidiInputDeviceEnabled (dev.identifier)) ports.add (dev.name);
            proc->midiMap.autoSelectFromPorts (ports);
        }
        applyCommandLine (commandLine);
       #if JUCE_MAC
        // menu dell'app in italiano: i nomi che JUCE mette da solo (Servizi, Nascondi, Esci) passano da TRANS
        juce::LocalisedStrings::setCurrentMappings (new juce::LocalisedStrings (
            "language: Italian\ncountries: it\n"
            "\"Services\" = \"Servizi\"\n\"Hide\" = \"Nascondi\"\n\"Hide Others\" = \"Nascondi altre\"\n"
            "\"Show All\" = \"Mostra tutte\"\n\"Quit\" = \"Esci da\"\n", false));
        commandManager.registerAllCommandsForTarget (this);
        commandManager.setFirstCommandTarget (this);
        menuBar = std::make_unique<RikyMenuBar> (commandManager);
        juce::PopupMenu appleItems;
        appleItems.addCommandItem (&commandManager, menucmd::about);
        appleItems.addSeparator();
        appleItems.addCommandItem (&commandManager, menucmd::settings);
        juce::MenuBarModel::setMacMainMenu (menuBar.get(), &appleItems);
       #endif
    }

    void applyCommandLine (const juce::String& cmd)
    {
        auto args = juce::StringArray::fromTokens (cmd, true);
        auto* proc = dynamic_cast<RikyProcessor*> (mainWindow->getAudioProcessor());
        if (proc == nullptr) return;
        juce::String shot, a11yReport;
        bool installing = args.contains ("--install");
        int installPianoIndex = 0;   // --install c5 per il Yamaha C5
        for (int i = 0; i + 1 < args.size(); ++i)
        {
            const auto a = args[i], v = args[i + 1].unquoted();
            if (a == "--sfz") proc->loadPiano (juce::File (v));
            else if (a == "--shot") shot = v;
            else if (a == "--install") { installing = true; if (v == "c5" || v == "salamander") installPianoIndex = riky::SampleLibrary::salamander; }
            else if (a == "--param")   // --param ID=valore (valore reale del parametro)
            {
                if (auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc->state.getParameter (v.upToFirstOccurrenceOf ("=", false, false))))
                    prm->setValueNotifyingHost (prm->convertTo0to1 (v.fromFirstOccurrenceOf ("=", false, false).getFloatValue()));
            }
            else if (a == "--a11y") a11yReport = v;
            else if (a == "--profile") proc->midiMap.applyProfile (v.getIntValue());
            else if (a == "--learn") proc->midiMap.setLearnMode (true);
            else if (a == "--preset") proc->selectPreset (v.getIntValue());
            else if (a == "--page")   // pagina del pannello (0 pianoforte, 1 modifica), dopo che l'editor esiste
            {
                const int pg = v.getIntValue();
                juce::Timer::callAfterDelay (1500, [this, pg]
                {
                    if (auto* ed = dynamic_cast<RikyEditor*> (mainWindow->getAudioProcessor()->getActiveEditor())) ed->getPanel().setPage (pg, false);
                });
            }
        }
        if (installing) proc->installPiano (installPianoIndex);
        if (a11yReport.isNotEmpty())
            juce::Timer::callAfterDelay (3000, [this, a11yReport] { writeA11yReport (juce::File (a11yReport)); if (shotPath.isEmpty()) systemRequestedQuit(); });
        shotPath = shot;
        if (shot.isNotEmpty()) waitAndShoot (shot, installing, 0);
    }

    // --install: aspetta la fine del download (al massimo 15 minuti), poi scatta l'immagine del pannello
    void waitAndShoot (const juce::String& shot, bool installing, int waitedMs)
    {
        auto* proc = dynamic_cast<RikyProcessor*> (mainWindow->getAudioProcessor());
        using LS = riky::SampleLibrary::State;
        const bool busy = proc != nullptr && installing && proc->libraryBusy();
        if (busy && waitedMs < 15 * 60 * 1000)
        {
            if (waitedMs % 10000 == 0)
            {
                std::printf ("install %s %d%%\n", proc->library.state() == LS::downloading ? "download" : "extract", juce::roundToInt (proc->library.progress() * 100.f));
                std::fflush (stdout);
            }
            if (waitedMs == 8000) snapshot (juce::File (shot).getSiblingFile (juce::File (shot).getFileNameWithoutExtension() + "_progress.png"));
            juce::Timer::callAfterDelay (500, [this, shot, installing, waitedMs] { waitAndShoot (shot, installing, waitedMs + 500); });
            return;
        }
        if (proc != nullptr && installing)
            std::printf ("install result: %s %s\n", proc->library.state() == LS::done ? "DONE" : "FAILED", proc->library.errorText().toRawUTF8());
        juce::Timer::callAfterDelay (4000, [this, shot]
        {
            snapshot (juce::File (shot));
            systemRequestedQuit();
        });
    }

    // --a11y FILE: albero di accessibilità nell'ordine di Tab, come lo vede un lettore di schermo
    void writeA11yReport (const juce::File& f)
    {
        auto* ed = mainWindow->getAudioProcessor()->getActiveEditor();
        if (ed == nullptr) return;
        juce::String out;
        int missing = 0, n = 0, small = 0;
        juce::String smallList;
        std::function<void (juce::AccessibilityHandler&, int)> walk = [&] (juce::AccessibilityHandler& h, int depth)
        {
            for (auto* hh : h.getChildren())   // nell'ordine di navigazione del lettore di schermo
            {
                const auto role = hh->getRole();
                const bool silent = role == juce::AccessibilityRole::ignored || role == juce::AccessibilityRole::unspecified;
                if (! silent)
                {
                    ++n;
                    const auto title = hh->getTitle();
                    if (title.trim().isEmpty()) ++missing;
                    // misura in punti (pixel logici): Apple chiede almeno 20x20 per l'area cliccabile su macOS
                    const auto b = hh->getComponent().getBounds();
                    const bool interactive = hh->getActions().contains (juce::AccessibilityActionType::press) || hh->getValueInterface() != nullptr;
                    const bool tooSmall = interactive && (b.getWidth() < 20 || b.getHeight() < 20);
                    if (tooSmall) { ++small; smallList << "  " << title << " " << b.getWidth() << "x" << b.getHeight() << "\n"; }
                    out << juce::String::repeatedString ("  ", depth) << "[" << (int) role << "] " << (title.isEmpty() ? juce::String ("(SENZA NOME)") : title)
                        << "  {" << b.getWidth() << "x" << b.getHeight() << (tooSmall ? " PICCOLO" : "") << "}";
                    if (auto* v = hh->getValueInterface()) out << "  = " << v->getCurrentValueAsString();
                    if (hh->getHelp().isNotEmpty()) out << "   | " << hh->getHelp();
                    out << "\n";
                }
                walk (*hh, silent ? depth : depth + 1);
            }
        };
        if (auto* root = ed->getTopLevelComponent()->getAccessibilityHandler())
        {
            out << "radice: " << root->getTitle() << ", figli " << (int) root->getChildren().size() << "\n";
            walk (*root, 0);
        }
        else out << "nessun gestore di accessibilita' per l'editor\n";
        out = "elementi: " + juce::String (n) + ", senza nome: " + juce::String (missing) + ", sotto 20x20: " + juce::String (small) + "\n" + smallList + out;
        f.replaceWithText (out);
    }

    void snapshot (const juce::File& f)
    {
        if (auto* ed = mainWindow->getAudioProcessor()->getActiveEditor())
        {
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.f);
            f.deleteFile();
            if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
        }
    }

    void shutdown() override
    {
       #if JUCE_MAC
        juce::MenuBarModel::setMacMainMenu (nullptr);
        menuBar = nullptr;
       #endif
        mainWindow = nullptr;
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        appProperties.saveIfNeeded();
    }

    void systemRequestedQuit() override
    {
        if (mainWindow != nullptr) mainWindow->pluginHolder->savePluginState();
        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
            juce::Timer::callAfterDelay (100, [] { if (auto app = JUCEApplicationBase::getInstance()) app->systemRequestedQuit(); });
        else
            quit();
    }

    // ---- comandi della barra dei menu (sul Mac; altrove restano le scorciatoie del pannello)
    RikyProcessor* processor() const { return mainWindow != nullptr ? dynamic_cast<RikyProcessor*> (mainWindow->getAudioProcessor()) : nullptr; }
    RikyPanel* panel() const
    {
        if (auto* p = processor())
            if (auto* ed = dynamic_cast<RikyEditor*> (p->getActiveEditor())) return &ed->getPanel();
        return nullptr;
    }
    static juce::TextEditor* focusedText() { return dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()); }

    void getAllCommands (juce::Array<juce::CommandID>& c) override
    {
        juce::JUCEApplication::getAllCommands (c);
        using namespace menucmd;
        c.addArray ({ about, settings, open, save, exportMp3, exportWav, install, library, cut, copy, paste, selectAll,
                      pagePiano, pageEdit, presetPrev, presetNext, play, record, stop, demo, metronome, learn, forget, panic,
                      minimise, zoom, guide, shortcuts, website });
    }

    void getCommandInfo (juce::CommandID id, juce::ApplicationCommandInfo& r) override
    {
        using namespace menucmd;
        using K = juce::KeyPress;
        using M = juce::ModifierKeys;
        const auto cmd = M::commandModifier, shift = M::shiftModifier;
        auto* p = processor();
        const bool song = p != nullptr && ! p->sequencer.isEmpty();
        const bool text = focusedText() != nullptr;
        auto set = [&] (const char* name, const char* cat) { r.setInfo (juce::String (juce::CharPointer_UTF8 (name)), {}, cat, 0); };
        switch (id)
        {
            case about:      set ("Informazioni su Riky Piano Man", "App"); break;
            case settings:   set ("Impostazioni audio e MIDI…", "App"); r.addDefaultKeypress (',', cmd); break;
            case open:       set ("Apri brano MIDI…", "File"); r.addDefaultKeypress ('o', cmd); break;
            case save:       set ("Salva brano MIDI…", "File"); r.addDefaultKeypress ('s', cmd); r.setActive (song); break;
            case exportMp3:  set ("Esporta in MP3", "File"); r.addDefaultKeypress ('e', cmd); r.setActive (song); break;
            case exportWav:  set ("Esporta in WAV", "File"); r.addDefaultKeypress ('e', cmd | shift); r.setActive (song); break;
            case install:    set ("Installa un pianoforte…", "File"); break;
            case library:    set ("Libreria SFZ…", "File"); r.addDefaultKeypress ('l', cmd); break;
            case cut:        set ("Taglia", "Modifica"); r.addDefaultKeypress ('x', cmd); r.setActive (text); break;
            case copy:       set ("Copia", "Modifica"); r.addDefaultKeypress ('c', cmd); r.setActive (text); break;
            case paste:      set ("Incolla", "Modifica"); r.addDefaultKeypress ('v', cmd); r.setActive (text); break;
            case selectAll:  set ("Seleziona tutto", "Modifica"); r.addDefaultKeypress ('a', cmd); r.setActive (text); break;
            case pagePiano:  set ("Pagina pianoforte", "Vista"); r.addDefaultKeypress ('1', cmd); r.setTicked (panel() != nullptr && panel()->currentPage() == 0); break;
            case pageEdit:   set ("Pagina modifica del suono", "Vista"); r.addDefaultKeypress ('2', cmd); r.setTicked (panel() != nullptr && panel()->currentPage() == 1); break;
            case presetPrev: set ("Preset precedente", "Vista"); r.addDefaultKeypress (K::F7Key, 0); break;
            case presetNext: set ("Preset successivo", "Vista"); r.addDefaultKeypress (K::F8Key, 0); break;
            case play:       set ("Suona o metti in pausa", "Brano"); break;          // Spazio e F5 restano al pannello: lo Spazio
            case record:     set ("Registra", "Brano"); break;                        // come scorciatoia di menu toglierebbe lo spazio
            case stop:       set ("Ferma", "Brano"); break;                           // al campo Comando
            case demo:       set ("Carica la demo", "Brano"); break;
            case metronome:  set ("Metronomo", "Brano");
                             r.setTicked (p != nullptr && p->state.getRawParameterValue (riky::id::metro)->load() > .5f); break;
            case learn:      set ("Assegna al controller MIDI", "Brano"); r.addDefaultKeypress ('k', cmd); break;
            case forget:     set ("Togli l'assegnazione MIDI", "Brano"); r.addDefaultKeypress ('k', cmd | shift); break;
            case panic:      set ("Panic: ferma tutte le note", "Brano"); break;
            case minimise:   set ("Riduci a icona", "Finestra"); r.addDefaultKeypress ('m', cmd); break;
            case zoom:       set ("Zoom", "Finestra"); r.setActive (mainWindow != nullptr && mainWindow->isResizable()); break;
            case guide:      set ("Guida di Riky Piano Man", "Aiuto"); break;
            case shortcuts:  set ("Scorciatoie da tastiera", "Aiuto"); break;
            case website:    set ("Pagina del progetto su GitHub", "Aiuto"); break;
            default:         juce::JUCEApplication::getCommandInfo (id, r); break;
        }
    }

    bool perform (const InvocationInfo& info) override
    {
        using namespace menucmd;
        auto* pn = panel();
        auto* p = processor();
        auto run = [pn] (const char* words) { if (pn != nullptr) pn->runMenuCommand (words); };
        switch (info.commandID)
        {
            case about:
                juce::NativeMessageBox::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Riky Piano Man",
                    "Versione " + getApplicationVersion() + juce::String (juce::CharPointer_UTF8 (
                    "\n\nPianoforte per Riky Mercenati, MBStudio91.\n"
                    "Maestro Concert Grand: Mats Helgesson. Yamaha C5: Salamander Grand Piano di Alexander Holm.\n"
                    "Motore sfizz, codifica MP3 LAME, JUCE.")));
                return true;
            case settings:   if (p != nullptr && p->showAudioSettings) p->showAudioSettings(); return true;
            case open:       run ("apri"); return true;
            case save:       run ("salva"); return true;
            case exportMp3:  run ("esporta"); return true;
            case exportWav:  run ("esporta wav"); return true;
            case install:    run ("installa"); return true;
            case library:    run ("libreria"); return true;
            case cut:        if (auto* t = focusedText()) t->cutToClipboard(); return true;
            case copy:       if (auto* t = focusedText()) t->copyToClipboard(); return true;
            case paste:      if (auto* t = focusedText()) t->pasteFromClipboard(); return true;
            case selectAll:  if (auto* t = focusedText()) t->selectAll(); return true;
            case pagePiano:  if (pn != nullptr) pn->setPage (0, true); return true;
            case pageEdit:   if (pn != nullptr) pn->setPage (1, true); return true;
            case presetPrev: run ("preset -"); return true;
            case presetNext: run ("preset +"); return true;
            case play:       if (p != nullptr) p->togglePlay(); return true;
            case record:     if (p != nullptr) p->toggleRecord(); return true;
            case stop:       if (p != nullptr) p->stopSong(); return true;
            case demo:       run ("demo"); return true;
            case metronome:  run ("metronomo"); return true;
            case learn:      if (pn != nullptr) pn->learnFromMenu (false); return true;
            case forget:     if (pn != nullptr) pn->learnFromMenu (true); return true;
            case panic:      run ("panic"); return true;
            case minimise:   if (mainWindow != nullptr) mainWindow->setMinimised (true); return true;
            case zoom:       if (mainWindow != nullptr) mainWindow->setFullScreen (! mainWindow->isFullScreen()); return true;
            case guide:      run ("guida"); return true;
            case shortcuts:  run ("aiuto"); return true;
            case website:    juce::URL ("https://github.com/mircobi-lab/riky-piano-man").launchInDefaultBrowser(); return true;
            default:         return juce::JUCEApplication::perform (info);
        }
    }

private:
    juce::ApplicationCommandManager commandManager;
   #if JUCE_MAC
    std::unique_ptr<RikyMenuBar> menuBar;
   #endif
    juce::ApplicationProperties appProperties;
    mbstudio::ui::HardwareLookAndFeel hardwareLook;
    std::unique_ptr<juce::StandaloneFilterWindow> mainWindow;
    juce::String shotPath;
};

#if JUCE_MAC
juce::PopupMenu RikyMenuBar::getMenuForIndex (int index, const juce::String&)
{
    using namespace menucmd;
    juce::PopupMenu m;
    auto add = [&] (std::initializer_list<juce::CommandID> ids) { for (auto id : ids) m.addCommandItem (&cm, id); };
    switch (index)
    {
        case 0: add ({ open, save }); m.addSeparator(); add ({ exportMp3, exportWav }); m.addSeparator(); add ({ install, library }); break;
        case 1: add ({ cut, copy, paste, selectAll }); break;
        case 2: add ({ pagePiano, pageEdit }); m.addSeparator(); add ({ presetPrev, presetNext }); break;
        case 3: add ({ play, record, stop, demo }); m.addSeparator(); add ({ metronome }); m.addSeparator(); add ({ learn, forget }); m.addSeparator(); add ({ panic }); break;
        case 4: add ({ minimise, zoom }); break;
        case 5: add ({ guide, shortcuts }); m.addSeparator(); add ({ website }); break;
        default: break;
    }
    return m;
}
#endif

JUCE_CREATE_APPLICATION_DEFINE (RikyStandaloneApp)
