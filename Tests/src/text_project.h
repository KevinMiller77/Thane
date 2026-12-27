#pragma once

#include <doctest/doctest.h>

#include <string>

#include <Thane.h>
#include <Utils/FileIO.h>

#include "temp_folder.h"

struct TextProject {
    TempFolder Folder;

    explicit TextProject(const std::string& menu, const std::string& race = "") {
        Thane::AssetTypes::RegisterEngineTypes();
        WriteTable("Menu", menu);
        WriteTable("Race", race);

        REQUIRE(Thane::Languages::Use({ { "en", "English" }, { "de", "Deutsch" }, { "pl", "Polski" } }, { "en" }));
        REQUIRE(Thane::AssetManager::Open(Folder.Path(), "raw"));
    }

    ~TextProject() {
        Thane::AssetManager::Open(Folder / "missing", "raw");
        Thane::Languages::Use({}, {});
    }

    void WriteTable(const std::string& name, const std::string& texts) {
        const std::string header = "Thebble: 1\nType: TextTable\nId: " + Thane::GUID::Generate().ToString() + "\nTypeVersion: 1\nData:\n  Texts:\n";
        REQUIRE(Thane::SaveFile(Folder / ("assets/texts/" + name + ".thebble"), header + texts));
    }
};
