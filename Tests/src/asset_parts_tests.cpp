#include <doctest/doctest.h>

#include <algorithm>
#include <map>

#include <yaml-cpp/yaml.h>

#include <Animation/AnimStateMachine.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetRefYAML.h>
#include <Asset/AssetTypes.h>
#include <Core/ThaneCommon.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace fs = std::filesystem;

namespace {
    Str( Length );
    Str( Next   );

    class Rope : public Asset {
    public:
        static constexpr const char* TypeName = "PartsRope";
        const char* GetTypeName() const override { return TypeName; }

        void Serialize(YAML::Node& data) const override {
            data[Str::Length] = Length;
            if (Next.Get())
                data[Str::Next] = Next;
        }

        bool Deserialize(const YAML::Node& data, uint32_t version) override {
            Length = data[Str::Length].as<int>();
            if (data[Str::Next])
                Next = data[Str::Next].as<AssetRef<Rope>>();
            return true;
        }

        int Length = 0;
        AssetRef<Rope> Next;
    };

    struct Project {
        TempFolder Folder;

        Project() {
            AssetTypes::RegisterEngineTypes();
            AssetTypes::Register<Rope>();
            Reopen();
        }

        ~Project() { AssetManager::Open(Folder / "missing", "raw"); }

        void Reopen() { REQUIRE(AssetManager::Open(Folder.Path(), "raw")); }

        std::map<std::string, std::string> ReadFiles() const {
            std::map<std::string, std::string> files;
            for (const AssetEntry& entry : AssetManager::GetAll())
                REQUIRE(LoadFile(Folder / "assets" / entry.Path, files[entry.Path]));

            return files;
        }
    };

    Ref<AnimStateMachine> MakePlayer(float walkSpeed = 12.0f) {
        Ref<AnimSet> moves = CreateRef<AnimSet>();
        moves->AddSequence("Idle");
        moves->AddSequence("Walk Fast")->SetFramesPerSecond(walkSpeed);

        Ref<AnimStateMachine> player = CreateRef<AnimStateMachine>(moves);
        player->AddState("Idle", "Idle");

        return player;
    }

    Ref<Flipbook> MakeCoin(int spriteCount) {
        Ref<Flipbook> coin = CreateRef<Flipbook>();
        for (int i = 0; i < spriteCount; i++)
            coin->AddFrame(Ref<Sprite>(CreateRef<Sprite>()));

        return coin;
    }

    std::vector<std::string> GetPaths() {
        std::vector<std::string> paths;
        for (const AssetEntry& entry : AssetManager::GetAll())
            paths.push_back(entry.Path);
        std::sort(paths.begin(), paths.end());

        return paths;
    }
}

TEST_SUITE("Asset parts") {
    TEST_CASE("One save writes a state machine with its set and its sequences") {
        Project project;
        REQUIRE(AssetManager::Save(MakePlayer(), "animations/Player.thebble"));
        CHECK(GetPaths() == std::vector<std::string> { "animations/Player.thebble", "animations/PlayerAnimSet.thebble",
                                                       "animations/PlayerAnimSetIdle.thebble", "animations/PlayerAnimSetWalkFast.thebble" });

        project.Reopen();
        ErrorLog log;
        Ref<AnimSet> moves = AssetManager::Load<AnimSet>("PlayerAnimSet");
        CHECK(moves->GetSequence("Walk Fast") == AssetManager::Load<AnimSequence>("PlayerAnimSetWalkFast"));
        CHECK(log.Errors.empty());
    }

    TEST_CASE("The same code on the next run changes only what is different") {
        Project project;
        REQUIRE(AssetManager::Save(MakePlayer(), "Player.thebble"));
        const auto first = project.ReadFiles();

        for (int i = 0; i < 2; i++)
            REQUIRE(AssetManager::Save(MakePlayer(), "Player.thebble"));
        CHECK(project.ReadFiles() == first);

        project.Reopen();
        REQUIRE(AssetManager::Save(MakePlayer(20.0f), "Player.thebble"));
        const auto second = project.ReadFiles();
        REQUIRE(second.size() == first.size());
        for (const auto& [path, text] : second)
            CHECK((text == first.at(path)) == (path != "PlayerAnimSetWalkFast.thebble"));
    }

    TEST_CASE("Parts in one list get numbers, and a later one doesn't take the file of an earlier one") {
        Project project;
        Ref<Flipbook> coin = MakeCoin(2);
        REQUIRE(AssetManager::Save(coin, "Coin.thebble"));
        CHECK(GetPaths() == std::vector<std::string> { "Coin.thebble", "CoinSprite.thebble", "CoinSprite1.thebble" });

        coin->AddFrame(Ref<Sprite>(CreateRef<Sprite>()));
        REQUIRE(AssetManager::Save(coin, "Coin.thebble"));
        CHECK(AssetManager::Load<Sprite>("CoinSprite") == coin->GetFrame(0).Sprite.Get());
        CHECK(AssetManager::Load<Sprite>("CoinSprite2") == coin->GetFrame(2).Sprite.Get());
    }

    TEST_CASE("A part with its own file or its own name keeps it") {
        Project project;
        Ref<Sprite> shared = CreateRef<Sprite>(), named = CreateRef<Sprite>();
        REQUIRE(AssetManager::Save(shared, "sprites/Shared.thebble"));
        named->SetCodeName("Shiny");

        Ref<Flipbook> coin = CreateRef<Flipbook>();
        coin->AddFrame(shared);
        coin->AddFrame(named);
        REQUIRE(AssetManager::Save(coin, "coins/Coin.thebble"));
        CHECK(GetPaths() == std::vector<std::string> { "coins/Coin.thebble", "coins/Shiny.thebble", "sprites/Shared.thebble" });
    }

    TEST_CASE("An asset that needs one that couldn't be loaded isn't saved") {
        Project project;
        REQUIRE(AssetManager::Save(MakeCoin(1), "Coin.thebble"));
        const auto before = project.ReadFiles();
        project.Reopen();

        Ref<Flipbook> coin = CreateRef<Flipbook>();
        coin->AddFrame(AssetManager::Load<Sprite>("CoinSprit"));
        ErrorLog log;
        CHECK_FALSE(AssetManager::Save(coin, "Coin.thebble"));
        CHECK(log.Errors.size() == 1);
        CHECK(project.ReadFiles() == before);
        CHECK_FALSE(AssetManager::Exists<Flipbook>(coin->GetID()));
    }

    TEST_CASE("Assets that link back to themselves aren't saved, and a file that does so loads without the link") {
        Project project;
        Ref<Rope> first = CreateRef<Rope>(), second = CreateRef<Rope>();
        first->Next = second;

        ErrorLog log;
        for (const Ref<Rope>& last : { first, second }) {
            last->Next = first;
            CHECK_FALSE(AssetManager::Save(first, "Rope.thebble"));
            CHECK(AssetManager::GetAll().empty());
            first->Next = second;
        }
        CHECK(log.Errors.size() == 2);

        second->Next = {};
        REQUIRE(AssetManager::Save(first, "Rope.thebble"));

        std::string text;
        fs::path file = project.Folder / "assets/RopeNext.thebble";
        REQUIRE(LoadFile(file, text));
        REQUIRE(SaveFile(file, text + "  Next: " + first->GetID().ToString() + "\n"));
        first = second = nullptr;
        project.Reopen();

        log.Errors.clear();
        Ref<Rope> loaded = AssetManager::Load<Rope>("Rope");
        CHECK(loaded->Next.Get()->Length == 0);
        CHECK(log.Errors.size() == 1);
    }

    TEST_CASE("Names of parts are fit for files, and never the owner's or each other's") {
        Project project;
        Ref<AnimSet> moves = CreateRef<AnimSet>();
        for (const char* name : { "Walk/Fast?", "WalkFast", "Walk Fast", "?" })
            moves->AddSequence(name);
        moves->GetSequence("WalkFast")->SetCodeName("PlayerWalkFast");
        REQUIRE(AssetManager::Save(moves, "Player.thebble"));
        CHECK(GetPaths() == std::vector<std::string> { "Player.thebble", "Player1.thebble", "PlayerWalkFast.thebble", "PlayerWalkFast1.thebble", "PlayerWalkFast2.thebble" });

        Ref<Flipbook> coin = CreateRef<Flipbook>();
        Ref<Sprite> sprite = CreateRef<Sprite>();
        sprite->SetCodeName("Coin");
        coin->AddFrame(sprite);
        CHECK_FALSE(AssetManager::Save(coin, "Coin.thebble"));
        CHECK_FALSE(fs::exists(project.Folder / "assets/Coin.thebble"));
    }

    TEST_CASE("Two owners can't make up the same name for their parts") {
        Project project;
        auto saveSet = [](const std::string& name, const std::string& sequence) {
            Ref<AnimSet> moves = CreateRef<AnimSet>();
            moves->AddSequence(sequence);
            return AssetManager::Save(moves, name + ".thebble");
        };

        ErrorLog log;
        CHECK(saveSet("Hero", "RunFast"));
        CHECK(saveSet("Hero", "RunFast"));
        CHECK_FALSE(saveSet("HeroRun", "Fast"));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("HeroRunFast, and so does Hero.thebble") != std::string::npos);
    }

    TEST_CASE("A shipped game gives the parts their IDs too, and goes on after one without a file") {
        Project project;
        REQUIRE(AssetManager::Save(MakePlayer(), "Player.thebble"));
        const auto before = project.ReadFiles();

        project.Reopen();
        AssetManager::KeepShippedFiles();
        Ref<AnimSet> moves = CreateRef<AnimSet>();
        Ref<AnimSequence> added = moves->AddSequence("Added");
        Ref<AnimSequence> walk = moves->AddSequence("Walk Fast");

        ErrorLog log;
        REQUIRE(AssetManager::Save(CreateRef<AnimStateMachine>(moves), "Player.thebble"));
        CHECK(log.Errors.size() == 1);
        CHECK(AssetManager::Exists<AnimSet>(moves->GetID()));
        CHECK(AssetManager::Exists<AnimSequence>(walk->GetID()));
        CHECK_FALSE(AssetManager::Exists<AnimSequence>(added->GetID()));
        CHECK(AssetManager::Load<AnimSet>("PlayerAnimSet") == moves);
        CHECK(project.ReadFiles() == before);
    }
}
