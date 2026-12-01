#pragma once

namespace riky
{
// Impostazioni di accessibilità del sistema che il pannello rispetta (linee guida Apple, HIG Accessibility):
// - aumenta contrasto: scritte secondarie più chiare e bordi incisi più visibili
//   (Mac: Accessibilità > Schermo > Aumenta contrasto; Windows: Contrasto elevato)
// - riduci movimento: niente lampeggi ripetuti
//   (Mac: Accessibilità > Schermo > Riduci movimento; Windows: Mostra animazioni disattivato)
struct SystemAccessibility
{
    bool increaseContrast = false;
    bool reduceMotion = false;
    static SystemAccessibility read();   // costa poco: il pannello lo rilegge ogni paio di secondi
};
}
