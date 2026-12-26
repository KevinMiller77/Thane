#include <doctest/doctest.h>

#include <Core/PackagedFiles.h>
#include <Utils/FileIO.h>

#include "temp_folder.h"

using namespace Thane;

namespace fs = std::filesystem;

namespace {
    constexpr char s_File[]       = "Camp.thane";
    constexpr char s_MacProgram[] = "Contents/MacOS";
    constexpr char s_MacFile[]    = "Contents/Resources/Camp.thane";

    const fs::path s_BuiltIn      = "/work/camp/Camp.thane";

    void AddFile(const fs::path& path) {
        fs::create_directories(path.parent_path());
        REQUIRE(SaveFile(path, std::string("Camp")));
    }
}

TEST_SUITE("PackagedFiles") {
    TEST_CASE("The folder of the running program is known") {
        const fs::path folder = PackagedFiles::GetProgramFolder();
        CHECK((fs::exists(folder / "Tests") || fs::exists(folder / "Tests.exe")));
    }

    TEST_CASE("A file beside the program is used") {
        TempFolder folder;
        AddFile(folder / s_File);

        CHECK(fs::equivalent(PackagedFiles::Find(s_File, s_BuiltIn, folder.Path()), folder / s_File));
    }

    TEST_CASE("A file in the Resources of a Mac app is used") {
        TempFolder app;
        fs::create_directories(app / s_MacProgram);
        AddFile(app / s_MacFile);

        CHECK(fs::equivalent(PackagedFiles::Find(s_File, s_BuiltIn, app / s_MacProgram), app / s_MacFile));
    }

    TEST_CASE("Beside the program comes before Resources") {
        TempFolder app;
        AddFile(app / s_MacFile);
        AddFile(app / s_MacProgram / s_File);

        CHECK(fs::equivalent(PackagedFiles::Find(s_File, s_BuiltIn, app / s_MacProgram), app / s_MacProgram / s_File));
    }

    TEST_CASE("A folder is found too, as the engine's assets are one") {
        TempFolder folder;
        fs::create_directories(folder / "ThaneAssets");

        CHECK(fs::equivalent(PackagedFiles::Find("ThaneAssets", s_BuiltIn, folder.Path()), folder / "ThaneAssets"));
    }

    TEST_CASE("Without a packaged file it is the place it was built from") {
        TempFolder folder;
        CHECK(PackagedFiles::Find(s_File, s_BuiltIn, folder.Path()) == s_BuiltIn);
        CHECK(PackagedFiles::Find(s_File, s_BuiltIn, fs::path()) == s_BuiltIn);
    }

    TEST_CASE("Folders with letters of other languages work") {
        TempFolder folder;
        const std::string file = "Zoë/Lager für Zoë.thane";
        AddFile(folder / file);

        CHECK(fs::equivalent(PackagedFiles::Find("Lager für Zoë.thane", s_BuiltIn, folder / "Zoë"), folder / file));
    }
}
