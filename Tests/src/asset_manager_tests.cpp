#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetManager.h>
#include <Asset/AssetRef.h>
#include <Asset/AssetTypes.h>
#include <Core/ThaneCommon.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace fs = std::filesystem;

namespace {
    Str( Weight );
    Str( Size   );
    Str( Label  );

    class Rock : public Asset {
    public:
        static constexpr const char* TypeName = "ManagedRock";
        const char* GetTypeName() const override { return TypeName; }

        void Serialize(YAML::Node& data) const override {
            data[Str::Weight] = Weight;
            data[Str::Size] = Size;
            data[Str::Label] = Label;
        }

        void SerializeChunks(std::vector<BinaryAssetChunk>& chunks) const override {
            if (!Bytes.empty())
                chunks.push_back({ "Bytes", Bytes });
        }

        bool DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version) override {
            if (!chunks.empty())
                Bytes = chunks[0].Data;
            return true;
        }
        bool Deserialize(const YAML::Node& data, uint32_t version) override {
            Weight = data[Str::Weight].as<int>();
            Size = data[Str::Size].as<double>();
            Label = data[Str::Label].as<std::string>();
            return true;
        }

        int Weight = 0;
        double Size = 0.1;
        std::string Label = "1.10";
        std::vector<uint8_t> Bytes;
    };

    class Leaf : public Rock {
    public:
        static constexpr const char* TypeName = "ManagedLeaf";
        const char* GetTypeName() const override { return TypeName; }
    };

    Ref<Rock> MakeRock(const std::string& codeName, int weight) {
        Ref<Rock> rock = CreateRef<Rock>();
        rock->SetCodeName(codeName);
        rock->Weight = weight;
        return rock;
    }

    struct Project {
        TempFolder Folder;

        Project() {
            AssetTypes::Register<Rock>();
            AssetTypes::Register<Leaf>();
            Reopen();
        }

        ~Project() { AssetManager::Open(Folder / "missing", "raw"); }

        void Reopen() { REQUIRE(AssetManager::Open(Folder.Path(), "raw")); }
    };
}

TEST_SUITE("AssetManager") {
    TEST_CASE("A folder full of other files isn't touched") {
        TempFolder folder;
        REQUIRE(SaveFile(folder / "assets/textures/tree.png", "tree"));

        CHECK_FALSE(AssetManager::Open(folder.Path(), "raw"));
        CHECK_FALSE(AssetManager::Save(CreateRef<Rock>(), "Flat.thebble"));
        CHECK(folder.FileCount() == 1);
        CHECK_FALSE(fs::exists(folder / "assets/Flat.thebble"));

        fs::rename(folder / "assets", folder / "raw");
        CHECK(AssetManager::Open(folder.Path(), "raw"));
        CHECK(fs::exists(folder / "assets"));

        AssetManager::Open(folder / "missing", "raw");
    }

    TEST_CASE("The asset folder can have another name") {
        Project project;
        REQUIRE(AssetManager::Open(project.Folder.Path(), "raw", "game/content/"));

        REQUIRE(AssetManager::Save(MakeRock("Flat", 3), "Flat.thebble"));
        CHECK(fs::exists(project.Folder / "game/content/Flat.thebble"));
    }

    TEST_CASE("An asset folder outside the project or around the raw files is refused") {
        Project project;

        for (const char* folder : { "", ".", "..", "../other", "/", "content/../..", ".hidden" })
            CHECK_FALSE(AssetManager::Open(project.Folder.Path(), "raw", folder));

        CHECK_FALSE(AssetManager::Open(project.Folder.Path(), "raw", "raw"));
        CHECK_FALSE(AssetManager::Open(project.Folder.Path(), "content/raw", "content"));
        CHECK_FALSE(fs::exists(project.Folder / "content"));
    }

    TEST_CASE("A few loose files, hidden files or a fresh clone don't stop a project") {
        Project project;
        REQUIRE(AssetManager::Save(MakeRock("Flat", 3), "Flat.thebble"));

        REQUIRE(SaveFile(project.Folder / "assets/tree.png", "tree"));
        project.Reopen();
        CHECK(AssetManager::Exists<Rock>("Flat"));
        CHECK(fs::exists(project.Folder / "assets/tree.png"));

        fs::remove(project.Folder / "assets/tree.png");
        fs::remove_all(project.Folder / ".thane");
        project.Reopen();
        CHECK(AssetManager::Exists<Rock>("Flat"));

        fs::remove(project.Folder / "assets/Flat.thebble");
        REQUIRE(SaveFile(project.Folder / "assets/.DS_Store", "finder"));
        project.Reopen();
    }

    TEST_CASE("A file whose keys are only in another order isn't written again") {
        Project project;
        REQUIRE(AssetManager::Save(MakeRock("Flat", 3), "Flat.thebble"));

        std::string text;
        const fs::path path = project.Folder / "assets/Flat.thebble";
        REQUIRE(LoadFile(path, text));
        const std::string weight = "  Weight: 3\n";
        REQUIRE(text.find(weight) != std::string::npos);
        text.erase(text.find(weight), weight.size());
        text += weight;
        REQUIRE(SaveFile(path, text));

        project.Reopen();
        REQUIRE(AssetManager::Save(MakeRock("Flat", 3), "Flat.thebble"));
        std::string after;
        REQUIRE(LoadFile(path, after));
        CHECK(after == text);
    }

    TEST_CASE("Assets load by code name and ID, also after a move") {
        Project project;
        Ref<Rock> rock = MakeRock("Flat", 7);
        REQUIRE(AssetManager::Save(rock, "Rocks/Flat.thebble"));
        GUID id = rock->GetID();

        rock = nullptr;
        CHECK(AssetManager::Exists<Rock>("Flat"));
        CHECK(AssetManager::Load<Rock>("Flat")->Weight == 7);

        fs::rename(project.Folder / "assets/Rocks", project.Folder / "assets/St\xc3\xb6nes");
        project.Reopen();
        CHECK(AssetManager::Load<Rock>("Flat")->Weight == 7);
        CHECK(AssetManager::Load<Rock>(id)->GetID() == id);
    }

    TEST_CASE("An asset in use is shared") {
        Project project;
        Ref<Rock> rock = MakeRock("Flat", 7);
        REQUIRE(AssetManager::Save(rock, "Flat.thebble"));
        CHECK(AssetManager::Load<Rock>("Flat") == rock);

        std::weak_ptr<Rock> unused = rock;
        rock = nullptr;
        CHECK(unused.expired());
        CHECK(AssetManager::Load<Rock>("Flat")->Weight == 7);
    }

    TEST_CASE("Assets that can't be loaded are empty, not null") {
        Project project;
        Ref<Rock> rock = MakeRock("Flat", 7);
        REQUIRE(AssetManager::Save(rock, "Flat.thebble"));

        CHECK_FALSE(AssetManager::Exists<Rock>("Flta"));
        REQUIRE(AssetManager::Load<Rock>("Flta"));
        CHECK(AssetManager::Load<Rock>("Flta")->Weight == 0);
        CHECK(AssetManager::Load<Rock>(GUID::Generate())->Weight == 0);
        CHECK(AssetManager::Load<Leaf>(rock->GetID())->Weight == 0);

        rock = nullptr;
        fs::remove(project.Folder / "assets/Flat.thebble");
        CHECK(AssetManager::Load<Rock>("Flat")->Weight == 0);
    }

    TEST_CASE("Saving never replaces another asset") {
        Project project;
        Ref<Rock> rock = MakeRock("Flat", 7);
        REQUIRE(AssetManager::Save(rock, "Flat.thebble"));

        rock->Weight = 8;
        CHECK(AssetManager::Save(rock, "./Flat.thebble"));
        CHECK_FALSE(AssetManager::Save(rock, "Second.thebble"));

        CHECK_FALSE(AssetManager::Save(MakeRock("Round", 1), "Flat.thebble"));
        CHECK_FALSE(AssetManager::Save(MakeRock("Flat", 1), "Another.thebble"));
        CHECK_FALSE(fs::exists(project.Folder / "assets/Another.thebble"));

        rock = nullptr;
        CHECK(AssetManager::Load<Rock>("Flat")->Weight == 8);
    }

    TEST_CASE("Code that makes an asset on each run keeps its file and its ID") {
        Project project;
        fs::path file = project.Folder / "assets/Rocks/Flat.thebble";

        Ref<Rock> rock = CreateRef<Rock>();
        rock->Weight = 7;
        REQUIRE(AssetManager::Save(rock, "Rocks/Flat.thebble"));
        CHECK(rock->GetCodeName() == "Flat");
        GUID id = rock->GetID();

        fs::file_time_type longAgo = fs::last_write_time(file) - std::chrono::hours(1);
        fs::last_write_time(file, longAgo);
        project.Reopen();

        Ref<Rock> again = MakeRock("Flat", 7);
        again->Size += 0.000001;
        AssetRef<Rock> link(again);
        REQUIRE(AssetManager::Save(again, "Rocks/Flat.thebble"));
        CHECK(again->GetID() == id);
        CHECK(link.GetID() == id);
        CHECK(fs::last_write_time(file) == longAgo);
        CHECK(AssetManager::Load<Rock>("Flat") == again);

        project.Reopen();
        REQUIRE(AssetManager::Save(MakeRock("Flat", 8), "Rocks/Flat.thebble"));
        CHECK(fs::last_write_time(file) != longAgo);
        CHECK(AssetManager::Load<Rock>(id)->Weight == 8);

        fs::remove(file);
        project.Reopen();
        rock = MakeRock("Flat", 7);
        REQUIRE(AssetManager::Save(rock, "Rocks/Flat.thebble"));
        CHECK(rock->GetID() == id);
    }

    TEST_CASE("The file follows each change, but not a number that was rounded differently") {
        Project project;
        fs::path file = project.Folder / "assets/Flat.thebble";
        fs::file_time_type longAgo = fs::file_time_type::clock::now() - std::chrono::hours(1);

        auto isWritten = [&](double size, const std::string& label, const std::vector<uint8_t>& bytes) {
            Ref<Rock> rock = MakeRock("Flat", 7);
            rock->Size = size;
            rock->Label = label;
            rock->Bytes = bytes;

            fs::last_write_time(file, longAgo);
            project.Reopen();
            REQUIRE(AssetManager::Save(rock, "Flat.thebble"));
            return fs::last_write_time(file) != longAgo;
        };

        REQUIRE(AssetManager::Save(MakeRock("Flat", 7), "Flat.thebble"));
        CHECK_FALSE(isWritten(0.1, "1.10", {}));

        CHECK(isWritten(1000.0001, "1.10", {}));
        CHECK_FALSE(isWritten(1000.0002, "1.10", {}));
        CHECK(isWritten(1000.1, "1.10", {}));

        CHECK(isWritten(0.000001, "1.10", {}));
        CHECK(isWritten(0.000002, "1.10", {}));

        CHECK(isWritten(0.000002, "1.1", {}));

        CHECK(isWritten(0.000002, "1.1", { 1, 2 }));
        CHECK_FALSE(isWritten(0.000002, "1.1", { 1, 2 }));
        CHECK(isWritten(0.000002, "1.1", { 1, 3 }));
    }

    TEST_CASE("Two assets never get one ID, also when a file kept its ID under a new name") {
        Project project;
        Ref<Rock> rock = MakeRock("Flat", 7);
        REQUIRE(AssetManager::Save(rock, "Flat.thebble"));
        rock->SetCodeName("Round");
        REQUIRE(AssetManager::Save(rock, "Flat.thebble"));
        project.Reopen();

        Ref<Rock> newer = MakeRock("Flat", 8);
        REQUIRE(AssetManager::Save(newer, "New.thebble"));
        CHECK(newer->GetID() != rock->GetID());
        CHECK(AssetManager::Load<Rock>("Round")->Weight == 7);
        CHECK(AssetManager::Load<Rock>("Flat")->Weight == 8);
    }

    TEST_CASE("A refused save changes nothing on the asset") {
        Project project;
        REQUIRE(AssetManager::Save(MakeRock("Flat", 7), "Rocks/Flat.thebble"));

        Ref<Rock> rock = CreateRef<Rock>();
        GUID id = rock->GetID();
        CHECK_FALSE(AssetManager::Save(rock, "Flat.thebble"));
        CHECK(rock->GetID() == id);
        CHECK(rock->GetCodeName().empty());

        REQUIRE(AssetManager::Save(rock, "Round.thebble"));
        CHECK(rock->GetCodeName() == "Round");
    }

    TEST_CASE("Two places in the code can't save different things to one file") {
        Project project;
        Ref<Rock> rock = MakeRock("Flat", 7);
        REQUIRE(AssetManager::Save(rock, "Flat.thebble"));

        Ref<Rock> other = MakeRock("Flat", 8);
        ErrorLog log;
        CHECK_FALSE(AssetManager::Save(other, "Flat.thebble"));
        CHECK(log.Errors.size() == 1);
        CHECK(other->GetID() != rock->GetID());

        CHECK(AssetManager::Save(MakeRock("Flat", 7), "Flat.thebble"));

        rock = nullptr;
        CHECK(AssetManager::Save(other, "Flat.thebble"));
        CHECK(AssetManager::Load<Rock>("Flat")->Weight == 8);
    }

    TEST_CASE("Code doesn't write over an imported asset") {
        Project project;
        Ref<Rock> rock = MakeRock("Flat", 7);
        rock->SetSourcePath("Flat.png");
        REQUIRE(AssetManager::Save(rock, "Flat.thebble"));

        rock = nullptr;
        CHECK_FALSE(AssetManager::Save(MakeRock("Flat", 8), "Flat.thebble"));
        CHECK(AssetManager::Load<Rock>("Flat")->Weight == 7);
    }

    TEST_CASE("A shipped game gives code its IDs, and refuses the same things without writing") {
        Project project;
        Ref<Rock> rock = MakeRock("Flat", 7);
        REQUIRE(AssetManager::Save(rock, "Flat.thebble"));
        GUID id = rock->GetID();

        project.Reopen();
        AssetManager::KeepShippedFiles();

        Ref<Rock> newer = MakeRock("Flat", 8);
        REQUIRE(AssetManager::Save(newer, "Flat.thebble"));
        CHECK(newer->GetID() == id);
        CHECK(AssetManager::Load<Rock>("Flat") == newer);

        ErrorLog log;
        CHECK_FALSE(AssetManager::Save(MakeRock("Flat", 9), "Flat.thebble"));
        CHECK_FALSE(AssetManager::Save(newer, "Moved.thebble"));
        CHECK_FALSE(AssetManager::Save(MakeRock("Round", 1), "Round.thebble"));
        CHECK(log.Errors.size() == 3);
        CHECK_FALSE(fs::exists(project.Folder / "assets/Round.thebble"));

        project.Reopen();
        newer = rock = nullptr;
        CHECK(AssetManager::Load<Rock>("Flat")->Weight == 7);
    }

    TEST_CASE("Assets are only saved where they will be found") {
        Project project;
        Ref<Rock> rock = MakeRock("Flat", 7);

        CHECK_FALSE(AssetManager::Save(rock, "Flat.txt"));
        CHECK_FALSE(AssetManager::Save(rock, "../Flat.thebble"));
        CHECK_FALSE(AssetManager::Save(rock, ".hidden/Flat.thebble"));
        CHECK_FALSE(AssetManager::Save(rock, (project.Folder / "assets/Flat.thebble").u8string()));
        CHECK(project.Folder.FileCount() == 2);
    }

    TEST_CASE("The local files ignore themselves in git") {
        Project project;
        std::string ignore;
        REQUIRE(LoadFile(project.Folder / ".thane/.gitignore", ignore));
        CHECK(ignore == "*\n");
        CHECK(fs::exists(project.Folder / ".thane/index"));

        CHECK_FALSE(AssetManager::Open(project.Folder / "missing", "raw"));
        CHECK_FALSE(AssetManager::Save(MakeRock("Flat", 7), "Flat.thebble"));
    }

    TEST_CASE("A copied asset is its own asset") {
        Project project;
        Ref<Rock> rock = MakeRock("Flat", 7);
        REQUIRE(AssetManager::Save(rock, "Flat.thebble"));

        REQUIRE(AssetManager::Copy("Flat.thebble", "stones/Round.thebble"));
        CHECK(AssetManager::Load<Rock>("Round")->Weight == 7);
        CHECK(AssetManager::Load<Rock>("Round")->GetID() != rock->GetID());

        CHECK_FALSE(AssetManager::Copy("Missing.thebble", "Second.thebble"));
        CHECK_FALSE(AssetManager::Copy("Flat.thebble", "../Second.thebble"));
        CHECK_FALSE(AssetManager::Copy("Flat.thebble", "Flat.thebble"));
        CHECK_FALSE(AssetManager::Copy("Flat.thebble", "stones/Round.thebble"));
        CHECK_FALSE(AssetManager::Copy("Flat.thebble", "other/Round.thebble"));
        CHECK(AssetManager::GetAll().size() == 2);
    }

    TEST_CASE("A copy made outside Thane gets its own ID, and keeps its own changes") {
        Project project;
        REQUIRE(AssetManager::Save(MakeRock("Flat", 7), "Flat.thebble"));

        std::string text;
        REQUIRE(LoadFile(project.Folder / "assets/Flat.thebble", text));
        text.replace(text.find("7\n", text.find("Data:")), 1, "9");
        REQUIRE(SaveFile(project.Folder / "assets/Round.thebble", text));
        project.Reopen();
        REQUIRE(AssetManager::GetAll().size() == 1);

        REQUIRE(AssetManager::Copy("Flat.thebble", "Round.thebble"));
        project.Reopen();
        CHECK(AssetManager::Load<Rock>("Flat")->Weight == 7);
        CHECK(AssetManager::Load<Rock>("Round")->Weight == 9);
    }
}
