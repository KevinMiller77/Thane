#include "ErrorBox.h"

#include <Core/PlatformInfo.h>
#include <Debugging/DebugVariables.h>

#if defined(THN_PLATFORM_MACOS)
#include <CoreFoundation/CoreFoundation.h>
#elif defined(THN_PLATFORM_WINDOWS)
#include <filesystem>
#endif

namespace Thane {
    // Waits until the person closes it. Needs no window, so it also works before there is one
    void ErrorBox::Show(const std::string& title, const std::string& text) {
        if (DebugVariables::OpensInBackground())
            return;

#if defined(THN_PLATFORM_MACOS)
        CFStringRef shownTitle = CFStringCreateWithCString(nullptr, title.c_str(), kCFStringEncodingUTF8);
        CFStringRef shownText = CFStringCreateWithCString(nullptr, text.c_str(), kCFStringEncodingUTF8);

        CFOptionFlags answer = 0;
        CFUserNotificationDisplayAlert(0.0, kCFUserNotificationStopAlertLevel, nullptr, nullptr, nullptr, shownTitle, shownText, nullptr, nullptr, nullptr, &answer);

        if (shownTitle)
            CFRelease(shownTitle);
        if (shownText)
            CFRelease(shownText);
#elif defined(THN_PLATFORM_WINDOWS)
        std::wstring shownTitle = std::filesystem::u8path(title).wstring();
        std::wstring shownText = std::filesystem::u8path(text).wstring();
        MessageBoxW(nullptr, shownText.c_str(), shownTitle.c_str(), MB_OK | MB_ICONERROR);
#endif
    }
}
