#include <show_mode.h>

#include <cstdlib>
#include <sstream>

#include <Thane.h>
#include <save_files.h>

namespace Demo {
    Str( fast );
    Str( walk );

    static constexpr char ModeSetBy[]  = "FULL_SUITE_DEMO";
    static constexpr char PartPrefix[] = "part:";

    ShowMode ShowMode::Read() {
        const char* text = std::getenv(ModeSetBy);
        std::istringstream words(text ? text : "");

        ShowMode mode;
        for (std::string word; std::getline(words, word, ',');) {
            if (word == Str::fast)
                mode.IsFast = true;
            else if (word == Str::walk)
                mode.IsWalking = true;
            else if (word.starts_with(PartPrefix))
                mode.Part = word.substr(std::string(PartPrefix).size());
        }

        return mode;
    }

    void ShowMode::KeepForNextStart() const {
        std::string text = Part.empty() ? "" : PartPrefix + Part;
        if (IsFast)
            text += (text.empty() ? "" : ",") + std::string(Str::fast);

        SetEnvironment(ModeSetBy, text);
    }
}
