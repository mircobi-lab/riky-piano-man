#include "SystemAccessibility.h"
#include <juce_core/juce_core.h>

#if JUCE_WINDOWS
 #include <windows.h>
#endif

#if ! JUCE_MAC
namespace riky
{
SystemAccessibility SystemAccessibility::read()
{
    SystemAccessibility s;
   #if JUCE_WINDOWS
    HIGHCONTRASTW hc {};
    hc.cbSize = sizeof (hc);
    if (SystemParametersInfoW (SPI_GETHIGHCONTRAST, sizeof (hc), &hc, 0)) s.increaseContrast = (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
    BOOL animations = TRUE;
    if (SystemParametersInfoW (SPI_GETCLIENTAREAANIMATION, 0, &animations, 0)) s.reduceMotion = ! animations;
   #endif
    // prove automatiche e Linux: variabili d'ambiente
    if (juce::SystemStats::getEnvironmentVariable ("RIKY_INCREASE_CONTRAST", {}).isNotEmpty()) s.increaseContrast = true;
    if (juce::SystemStats::getEnvironmentVariable ("RIKY_REDUCE_MOTION", {}).isNotEmpty()) s.reduceMotion = true;
    return s;
}
}
#endif
