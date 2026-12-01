#include "SystemAccessibility.h"
#import <AppKit/AppKit.h>
#include <cstdlib>

namespace riky
{
SystemAccessibility SystemAccessibility::read()
{
    SystemAccessibility s;
    @autoreleasepool
    {
        NSWorkspace* ws = [NSWorkspace sharedWorkspace];
        s.increaseContrast = [ws accessibilityDisplayShouldIncreaseContrast];
        s.reduceMotion = [ws accessibilityDisplayShouldReduceMotion];
    }
    if (std::getenv ("RIKY_INCREASE_CONTRAST") != nullptr) s.increaseContrast = true;
    if (std::getenv ("RIKY_REDUCE_MOTION") != nullptr) s.reduceMotion = true;
    return s;
}
}
