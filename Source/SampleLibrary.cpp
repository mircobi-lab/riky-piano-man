#include "SampleLibrary.h"
#include <juce_cryptography/juce_cryptography.h>

namespace riky
{
namespace
{
    juce::PropertiesFile::Options settingsOptions()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "Riky Piano Man";
        o.folderName = "Riky Piano Man";
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
        return o;
    }
}

const PianoSource& SampleLibrary::source (int piano)
{
    static const PianoSource list[numPianos] = {
        { "MAESTRO CONCERT GRAND", "Maestro Concert Grand, Yamaha CF-3 da concerto",
          "https://github.com/sfzinstruments/MatsHelgesson.MaestroConcertGrandPiano/archive/717078b450eccc4a7733755f4b5973426ebc23e9.zip",
          "GITHUB / SFZINSTRUMENTS", "Maestro Concert Grand", "", 268000000, "*.flac", 800,
          "Campioni di Mats Helgesson, 2003, file SFZ di Kinwie. Non si possono modificare, ridistribuire o vendere." },
        { "YAMAHA C5 ACCURATE-SALAMANDER", "Yamaha C5, Accurate-Salamander Grand Piano",
          "https://archive.org/download/httpswww.ir.isas.jaxa.jpcyamauchaccuratesalamander/AccurateSalamanderGrandPianoV6.2_48khz24bit.zip"
          "|https://ia801908.us.archive.org/0/items/httpswww.ir.isas.jaxa.jpcyamauchaccuratesalamander/AccurateSalamanderGrandPianoV6.2_48khz24bit.zip"
          "|https://ia601908.us.archive.org/0/items/httpswww.ir.isas.jaxa.jpcyamauchaccuratesalamander/AccurateSalamanderGrandPianoV6.2_48khz24bit.zip",
          "ARCHIVE.ORG / ACCURATE-SALAMANDER", "Yamaha C5 Accurate-Salamander", "57908cac90aa3082a5e1b6e16648cb10", 1658825437, "*.wav", 600,
          "Salamander Grand Piano di Alexander Holm (Yamaha C5), remaster Accurate-Salamander V6.2 di Chisato Yamauchi, "
          "48 kHz 24 bit, 16 dinamiche. Licenza Creative Commons Attribuzione 3.0. "
          "Se archive.org non risponde, si installa il Salamander originale da GitHub." },
        { "YAMAHA C5 SALAMANDER", "Yamaha C5, Salamander Grand Piano originale",
          "https://github.com/sfzinstruments/SalamanderGrandPiano/archive/3382bf9496bba2486f5ab0de55a264d1dfc38404.zip",
          "GITHUB / SFZINSTRUMENTS", "Yamaha C5 Salamander", "", 749000000, "*.flac", 600,
          "Salamander Grand Piano V3 di Alexander Holm (Yamaha C5), 48 kHz 24 bit, 16 dinamiche, file SFZ di sfzinstruments. "
          "Licenza Creative Commons Attribuzione 3.0." },
    };
    return list[juce::jlimit (0, numPianos - 1, piano)];
}

SampleLibrary::SampleLibrary() : juce::Thread ("Riky Piano Man installer") {}

SampleLibrary::~SampleLibrary()
{
    alive->store (false);
    stopThread (15000);
}

juce::File SampleLibrary::baseFolder()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Riky Piano Man");
}

juce::File SampleLibrary::installFolder (int piano) { return baseFolder().getChildFile (source (piano).folder); }

juce::File SampleLibrary::findPianoSfz (int piano, const juce::File& folder)
{
    if (piano == maestro) return findSfz (folder);
    if (! folder.isDirectory()) return {};
    // Accurate-Salamander: tre gruppi di file (sfz_daw, sfz_live, sfz_minimum). Per suonare dal vivo serve sfz_live
    // (latenza zero, mezzo pedale e risonanza del pedale); tra i file si preferisce quello dell'Accurate, il più breve.
    juce::File best;
    int bestScore = -1000;
    for (const auto& e : juce::RangedDirectoryIterator (folder, true, "*.sfz", juce::File::findFiles))
    {
        const auto f = e.getFile();
        const auto path = f.getRelativePathFrom (folder).toLowerCase().replaceCharacter ('\\', '/');
        int score = 0;
        if (f.getParentDirectory().getFileName().equalsIgnoreCase ("Data")) score -= 100;   // pezzi inclusi da altri file
        if (path.contains ("sfz_live")) score += 40;
        else if (path.contains ("sfz_daw")) score += 20;
        else if (path.contains ("minimum")) score -= 10;
        if (path.contains ("accurate")) score += 8;
        for (auto* other : { "noct", "twilight", "moonlight" }) if (path.contains (other)) score -= 30;
        score -= f.getFileName().length() / 8;
        if (score > bestScore) { bestScore = score; best = f; }
    }
    return best;
}

bool SampleLibrary::looksComplete (int piano, const juce::File& sfz)
{
    if (piano == maestro) return looksComplete (sfz);
    if (! sfz.existsAsFile()) return false;
    const auto& src = source (piano);
    // radice dell'installazione: si sale finché la cartella sopra è Musica/Riky Piano Man o la cartella di estrazione
    auto root = sfz.getParentDirectory();
    for (int i = 0; i < 6; ++i)
    {
        const auto up = root.getParentDirectory();
        if (up == root || up == baseFolder() || up.getFileName().equalsIgnoreCase ("extract-tmp")) break;
        root = up;
    }
    int n = 0;
    for (const auto& e : juce::RangedDirectoryIterator (root, true, src.sampleWildcard, juce::File::findFiles))
    {
        juce::ignoreUnused (e);
        if (++n >= src.minSamples) return true;
    }
    return false;
}

juce::File SampleLibrary::installedC5()
{
    if (auto f = installed (salamander); f.existsAsFile()) return f;
    return installed (salamanderV3);
}

juce::File SampleLibrary::installed (int piano)
{
    const auto f = findPianoSfz (piano, installFolder (piano));
    return looksComplete (piano, f) ? f : juce::File();
}

juce::File SampleLibrary::findSfz (const juce::File& folder)
{
    if (! folder.isDirectory()) return {};
    if (auto f = folder.getChildFile (sfzName); f.existsAsFile()) return f;
    for (const auto& e : juce::RangedDirectoryIterator (folder, false, "*", juce::File::findDirectories))
        if (auto f = e.getFile().getChildFile (sfzName); f.existsAsFile()) return f;
    return {};
}

bool SampleLibrary::looksComplete (const juce::File& sfz)
{
    if (! sfz.existsAsFile()) return false;
    const auto dir = sfz.getParentDirectory();
    return dir.getChildFile ("Data").isDirectory()
        && dir.getChildFile ("Samples").getNumberOfChildFiles (juce::File::findFiles, "*.flac") >= 800;
}

juce::File SampleLibrary::savedSfz()
{
    juce::PropertiesFile p (settingsOptions());
    const auto path = p.getValue ("sfz");
    return path.isNotEmpty() && juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
}

void SampleLibrary::saveSfz (const juce::File& f)
{
    juce::PropertiesFile p (settingsOptions());
    p.setValue ("sfz", f.getFullPathName());
    p.saveIfNeeded();
}

juce::File SampleLibrary::locate()
{
    if (auto f = savedSfz(); f.existsAsFile()) return f;
    return findSfz (installFolder());
}

void SampleLibrary::addRecent (const juce::File& f)
{
    juce::PropertiesFile p (settingsOptions());
    juce::StringArray list;
    list.addTokens (p.getValue ("recent"), "\n", {});
    list.removeString (f.getFullPathName());
    list.insert (0, f.getFullPathName());
    list.removeEmptyStrings();
    while (list.size() > 10) list.remove (list.size() - 1);
    p.setValue ("recent", list.joinIntoString ("\n"));
    p.saveIfNeeded();
}

juce::Array<juce::File> SampleLibrary::recent()
{
    juce::PropertiesFile p (settingsOptions());
    juce::StringArray list;
    list.addTokens (p.getValue ("recent"), "\n", {});
    juce::Array<juce::File> out;
    for (auto& s : list)
        if (juce::File::isAbsolutePath (s) && juce::File (s).existsAsFile()) out.add (juce::File (s));
    return out;
}

juce::Array<juce::File> SampleLibrary::findAllSfz (const juce::File& folder, int maxFiles)
{
    juce::Array<juce::File> out;
    if (! folder.isDirectory()) return out;
    for (const auto& e : juce::RangedDirectoryIterator (folder, true, "*.sfz", juce::File::findFiles))
    {
        // i file in Data/ e simili sono pezzi inclusi da altri .sfz: si tengono quelli in cima alle cartelle degli strumenti
        if (e.getFile().getParentDirectory().getFileName().equalsIgnoreCase ("Data")) continue;
        out.add (e.getFile());
        if (out.size() >= maxFiles) break;
    }
    struct ByPath { static int compareElements (const juce::File& a, const juce::File& b) { return a.getFullPathName().compareNatural (b.getFullPathName()); } } cmp;
    out.sort (cmp);
    return out;
}

juce::String SampleLibrary::errorText() const { const juce::ScopedLock sl (lock); return error; }

void SampleLibrary::post (std::function<void()> fn)
{
    juce::MessageManager::callAsync ([flag = alive, fn = std::move (fn)] { if (flag->load()) fn(); });
}

void SampleLibrary::fail (const juce::String& e)
{
    {
        const juce::ScopedLock sl (lock);
        error = e;
    }
    stateValue.store ((int) State::failed);
    post ([this] { if (onProgress) onProgress(); });
}

juce::String SampleLibrary::fallbackText() const { const juce::ScopedLock sl (lock); return fallbackNote; }

void SampleLibrary::startInstall (int piano)
{
    if (isThreadRunning()) return;
    {
        const juce::ScopedLock sl (lock);
        fallbackNote = {};
    }
    pianoValue.store (juce::jlimit (0, numPianos - 1, piano));
    {
        const juce::ScopedLock sl (lock);
        error = {};
    }
    bytes.store (0);
    progressValue.store (0.f);
    stateValue.store ((int) State::downloading);
    startThread();
}

void SampleLibrary::cancel() { signalThreadShouldExit(); }

void SampleLibrary::run()
{
    const int piano = pianoValue.load();
    const auto& src = source (piano);
    const auto base = baseFolder();
    if (! base.createDirectory()) { fail ("CANNOT CREATE " + base.getFullPathName()); return; }

    // spazio: archivio + file estratti, con un margine
    const auto needed = (juce::int64) ((double) src.bytes * 2.3);
    if (const auto freeBytes = base.getBytesFreeOnVolume(); freeBytes > 0 && freeBytes < needed)
    {
        fail ("NOT ENOUGH DISK SPACE: " + juce::String ((double) needed / 1.0e9, 1) + " GB NEEDED, "
              + juce::String ((double) freeBytes / 1.0e9, 1) + " GB FREE");
        return;
    }

    // 1. download, che riprende da dove si era fermato (file .part) se il server lo permette
    const auto part = base.getChildFile (juce::String (src.folder) + ".zip.part");
    const auto zipFile = base.getChildFile (juce::String (src.folder) + ".zip");
    zipFile.deleteFile();
    // solo per le prove automatiche: un archivio locale al posto del server
    const auto testZip = juce::SystemStats::getEnvironmentVariable ("RIKY_TEST_ARCHIVE", {});
    juce::StringArray urls;
    urls.addTokens (src.url, "|", {});
    if (testZip.isNotEmpty()) { urls = { juce::URL (juce::File (testZip)).toString (false) }; part.deleteFile(); }
    juce::int64 have = part.existsAsFile() ? part.getSize() : 0;
    int status = 0;
    std::unique_ptr<juce::InputStream> in;
    juce::String lastProblem = "NO CONNECTION TO " + juce::String (src.from).upToFirstOccurrenceOf (" ", false, false);
    for (auto& u : urls)
    {
        if (threadShouldExit()) { fail ("CANCELLED"); return; }
        status = 0;
        juce::StringPairArray headers;
        const auto url = testZip.isNotEmpty() ? juce::URL (juce::File (testZip)) : juce::URL (u);
        const auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                 .withConnectionTimeoutMs (30000)
                                 .withNumRedirectsToFollow (8)
                                 .withStatusCode (&status)
                                 .withResponseHeaders (&headers)
                                 .withExtraHeaders (have > 0 ? "Range: bytes=" + juce::String (have) + "-" : juce::String());
        in = url.createInputStream (options);
        if (in != nullptr && (status == 0 || status == 200 || status == 206 || status == 416)) break;
        if (in != nullptr) lastProblem = "SERVER ANSWERED " + juce::String (status);
        in.reset();
    }
    if (in == nullptr && piano == salamander && testZip.isEmpty() && ! threadShouldExit())
    {
        // archive.org non dà l'Accurate-Salamander: stesse registrazioni del Yamaha C5, versione originale da GitHub
        {
            const juce::ScopedLock sl (lock);
            fallbackNote = "ACCURATE-SALAMANDER " + lastProblem + " - INSTALLING ORIGINAL SALAMANDER FROM GITHUB";
        }
        pianoValue.store (salamanderV3);
        part.deleteFile();
        run();
        return;
    }
    if (in == nullptr) { fail (lastProblem); return; }
    if (have > 0 && status == 200) { part.deleteFile(); have = 0; }          // il server ricomincia da capo
    else if (have > 0 && status == 416) { have = part.getSize(); }           // già tutto scaricato
    const auto streamLen = in->getTotalLength();
    const auto total = streamLen > 0 ? streamLen + (status == 206 ? have : 0) : src.bytes;
    bytes.store (have);
    if (status != 416)
    {
        juce::FileOutputStream out (part);                 // apre in fondo al file: aggiunge dopo quello che c'è
        if (! out.openedOk()) { fail ("CANNOT WRITE " + part.getFullPathName()); return; }
        if (have == 0) { out.setPosition (0); out.truncate(); }
        juce::HeapBlock<char> buf (1 << 16);
        float lastPosted = -1.f;
        for (;;)
        {
            if (threadShouldExit()) { out.flush(); fail ("CANCELLED"); return; }   // il .part resta: la prossima volta riprende
            const int n = in->read (buf.get(), 1 << 16);
            if (n < 0) { out.flush(); fail ("DOWNLOAD INTERRUPTED, PRESS INSTALL TO RESUME"); return; }
            if (n == 0) { if (in->isExhausted()) break; wait (5); continue; }
            if (! out.write (buf.get(), (size_t) n)) { fail ("DISK FULL?"); return; }
            bytes += n;
            const float p = (float) juce::jlimit (0.0, .99, (double) bytes.load() / (double) juce::jmax ((juce::int64) 1, total));
            progressValue.store (p);
            if (p - lastPosted > .005f) { lastPosted = p; post ([this] { if (onProgress) onProgress(); }); }
        }
        out.flush();
        if (out.getStatus().failed()) { fail ("CANNOT WRITE THE ARCHIVE"); return; }
    }
    in.reset();
    if (testZip.isEmpty() && total > 0 && part.getSize() != total) { fail ("DOWNLOAD INCOMPLETE, PRESS INSTALL TO RESUME"); return; }

    // 2. controllo dell'impronta MD5, quando l'archivio è fisso
    // (con un archivio di prova si può saltare: RIKY_TEST_SKIP_MD5, solo insieme a RIKY_TEST_ARCHIVE)
    if (src.md5[0] != 0 && ! (testZip.isNotEmpty() && juce::SystemStats::getEnvironmentVariable ("RIKY_TEST_SKIP_MD5", {}).isNotEmpty()))
    {
        stateValue.store ((int) State::verifying);
        post ([this] { if (onProgress) onProgress(); });
        const auto got = juce::MD5 (part).toHexString();
        if (! got.equalsIgnoreCase (src.md5)) { part.deleteFile(); fail ("ARCHIVE DAMAGED (MD5), PRESS INSTALL TO DOWNLOAD AGAIN"); return; }
    }
    part.moveFileTo (zipFile);

    // 3. estrazione: file invariati, comprese le note legali degli autori
    stateValue.store ((int) State::extracting);
    post ([this] { if (onProgress) onProgress(); });
    const auto tmp = base.getChildFile ("extract-tmp");
    tmp.deleteRecursively();
    {
        juce::ZipFile zip (zipFile);
        if (zip.getNumEntries() == 0) { zipFile.deleteFile(); fail ("ARCHIVE NOT VALID"); return; }
        if (const auto r = zip.uncompressTo (tmp, true); r.failed()) { zipFile.deleteFile(); tmp.deleteRecursively(); fail ("EXTRACT FAILED: " + r.getErrorMessage()); return; }
    }
    zipFile.deleteFile();
    const auto sfz = findPianoSfz (piano, tmp);
    if (! looksComplete (piano, sfz)) { tmp.deleteRecursively(); fail ("SAMPLES INCOMPLETE"); return; }
    // si sposta la cartella più alta che contiene tutto (spesso l'archivio ha una sola cartella dentro)
    auto top = tmp;
    {
        const auto kids = tmp.findChildFiles (juce::File::findFilesAndDirectories, false);
        if (kids.size() == 1 && kids[0].isDirectory()) top = kids[0];
    }
    if (piano == maestro) top = sfz.getParentDirectory();
    const auto dest = installFolder (piano);
    dest.deleteRecursively();
    if (! top.moveFileTo (dest)) { fail ("CANNOT MOVE TO " + dest.getFullPathName()); return; }
    tmp.deleteRecursively();

    const auto finalSfz = findPianoSfz (piano, dest);
    if (! looksComplete (piano, finalSfz)) { fail ("SAMPLES INCOMPLETE"); return; }
    saveSfz (finalSfz);
    progressValue.store (1.f);
    stateValue.store ((int) State::done);
    post ([this, finalSfz] { if (onInstalled) onInstalled (finalSfz); if (onProgress) onProgress(); });
}
}
