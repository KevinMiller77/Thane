#pragma once

#include <filesystem>
#include <string>

#include <Thane.h>

namespace Demo {
    class BrokenNote : public Thane::AppState {
    public:
        explicit BrokenNote(const std::filesystem::path& file);

        void OnAttach() override;
        void OnDetach() override;

        void Type(Thane::Event& event);

    private:
        void TypeKey(Thane::KeyCode key);

        std::filesystem::path m_File;
        std::string m_Text;
    };
}
