#include <doctest/doctest.h>

#include <functional>
#include <stdexcept>
#include <vector>

#include <Core/LayerStack.h>
#include <Thane.h>

#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    using Number = OwnedFunction<int()>;

    std::vector<Number> s_Given;

    void Give(int number) { s_Given.push_back([number] { return number; }); }

    struct Bell {};

    struct Turn {
        std::function<void()> Run;
    };

    struct CanOpen {
        virtual ~CanOpen() = default;
        virtual void Open() = 0;
    };

    class Furniture : public NativeScript {
    public:
        void Look() const { Give(1); }
        void Do(const std::function<void()>& run) { run(); }
    };

    class Lid : public Furniture, public CanOpen {
    public:
        ~Lid() override { s_Deleted++; }

        void Open() override { Give(1); }
        void ListenToBell() { Listen<Bell>([] { s_Heard++; }); }

        static inline int s_Deleted = 0;
        static inline int s_Heard = 0;
    };

    class Key : public NativeScript {
    public:
        void Use(const std::function<void()>& run) { run(); }
        void OpenOwn() const { GetScript<Lid>()->Open(); }

    protected:
        void OnCreate() override { Listen([](const Turn& turn) { turn.Run(); }); }
    };

    class Board : public NativeScript {
    public:
        static constexpr int s_Number = 7;

        int GetNumber() const { return m_Number; }
        void Ask(const Number& answer) { s_Given.push_back(answer); }
        void AskOn(Entity other) { other.GetScript<Board>()->Ask([this] { return m_Number; }); }

        void Show(int number) {
            m_Shown = number;
            s_Given.push_back([this] { return m_Shown; });
        }

    private:
        int m_Number = s_Number;
        int m_Shown = 0;
    };

    class Menu : public NativeScript {
    public:
        Number OnClosed;
        Live<int> Shown = 0;
    };

    class CallsInConstructor : public NativeScript {
    public:
        CallsInConstructor() {
            CHECK_FALSE(s_Own.GetScript<CallsInConstructor>());
            s_Chest.GetScript<Lid>()->Open();
        }

        static inline Entity s_Own;
        static inline Entity s_Chest;
    };

    class AsksInDestructor : public NativeScript {
    public:
        ~AsksInDestructor() override { s_HasFound = GetScript<Lid>() != nullptr; }

        static inline bool s_HasFound = false;
    };

    class OpenedInOnDestroy : public Lid {
    protected:
        void OnDestroy() override { GetEntity().GetScript<Lid>()->Open(); }
    };

    class CallsInOnDestroy : public NativeScript {
    protected:
        void OnDestroy() override {
            for (const Number& given : s_Given)
                given();
        }
    };

    struct Room {
        Ref<Scene> Area = CreateRef<Scene>(RenderPassSpecification());

        Room() {
            Area->OnPlay();
            Lid::s_Deleted = 0;
        }

        ~Room() { s_Given.clear(); }

        template<typename... Scripts>
        Entity Add() {
            Entity entity = Area->CreateEntity();
            auto& scripts = entity.AddComponent<NativeScriptComponent>();
            (scripts.template Bind<Scripts>(), ...);
            Area->OnFixedUpdateRuntime(0.1f);

            return entity;
        }
    };
}

TEST_SUITE("GetScript") {
    TEST_CASE("In a call in a call in a call, a function belongs to its script and all around it") {
        for (int gone : { 0, 1, 2 }) {
            Room room;
            Entity scripts[] = { room.Add<Lid>(), room.Add<Lid>(), room.Add<Lid>() };

            scripts[0].GetScript<Lid>()->Do([&] {
                scripts[1].GetScript<Lid>()->Do([&] {
                    scripts[2].GetScript<Lid>()->Open();
                    Give(2);
                });
                Give(3);
            });
            REQUIRE(s_Given.size() == 3);
            for (int i = 0; i < 3; i++)
                CHECK(s_Given[i]() == i + 1);

            room.Area->RemoveEntity(scripts[gone]);
            CHECK(Lid::s_Deleted == 1);
            CHECK_FALSE(s_Given[0]);
            CHECK((bool)s_Given[1] == (gone == 2));
            CHECK((bool)s_Given[2] == (gone != 0));
        }
    }

    TEST_CASE("A script that calls itself, or is in the line twice, owns the function once and to the end") {
        Room room;
        Entity chest = room.Add<Lid>();
        Entity key = room.Add<Key>();

        chest.GetScript<Lid>()->Do([&] {
            chest.GetScript<Lid>()->Open();
            key.GetScript<Key>()->Use([&] { chest.GetScript<Lid>()->Open(); });
        });
        CHECK(s_Given[0]() == 1);
        CHECK(s_Given[1]() == 1);

        room.Area->RemoveEntity(key);
        CHECK(s_Given[0]() == 1);
        CHECK_FALSE(s_Given[1]);

        room.Area->RemoveEntity(chest);
        CHECK_FALSE(s_Given[0]);
    }

    TEST_CASE("A function that is an argument, and a script asked for an argument, are safe whoever goes first") {
        for (bool isAnswerPassed : { true, false }) {
            for (bool doesCallerGoFirst : { true, false }) {
                Room room;
                Entity hud = room.Add<Board>();
                Entity player = room.Add<Board>();

                if (isAnswerPassed)
                    player.GetScript<Board>()->AskOn(hud);
                else
                    hud.GetScript<Board>()->Show(player.GetScript<Board>()->GetNumber());

                REQUIRE(s_Given.size() == 1);
                CHECK(s_Given[0]() == Board::s_Number);

                room.Area->RemoveEntity(doesCallerGoFirst ? player : hud);
                CHECK(s_Given[0]() == 0);
            }
        }
    }

    TEST_CASE("A function that is assigned to a field of another script belongs to both, whoever goes first") {
        for (bool doesCallerGoFirst : { true, false }) {
            Room room;
            Entity menu = room.Add<Menu>();
            Entity key = room.Add<Key>();
            int asked = 0;

            key.GetScript<Key>()->Use([&] {
                menu.GetScript<Menu>()->OnClosed = [&] { return ++asked; };
                menu.GetScript<Menu>()->Shown = [&] { return ++asked; };
            });
            const Number onClosed = menu.GetScript<Menu>()->OnClosed;
            Live<int> shown = menu.GetScript<Menu>()->Shown;

            CHECK(onClosed() == 1);
            shown.Update();
            CHECK(shown.Get() == 2);

            room.Area->RemoveEntity(doesCallerGoFirst ? key : menu);
            CHECK_FALSE(onClosed);
            onClosed();
            shown.Update();
            CHECK(asked == 2);
        }
    }

    TEST_CASE("A trigger that opens a menu by another script and removes itself, before or after, stops the menu with one warning") {
        for (bool isRemovedFirst : { true, false }) {
            Room room;
            Entity menu = room.Add<Lid>();
            Entity trigger = room.Add<Key>();
            menu.SetName("Menu");
            trigger.SetName("Trigger");
            Live<int> shown = 5;

            Events::Send(Turn { [&] {
                if (isRemovedFirst)
                    room.Area->RemoveEntity(trigger);

                menu.GetScript<Lid>()->Open();
                menu.GetScript<Lid>()->Do([&] { shown = [] { return 6; }; });
                room.Area->RemoveEntity(trigger);
            } });

            WarningLog log;
            CHECK_FALSE(s_Given[0]);
            CHECK(log.Warnings.empty());

            for (int i = 0; i < 2; i++) {
                CHECK(s_Given[0]() == 0);
                shown.Update();
                CHECK(shown.Get() == 5);
            }
            REQUIRE(log.Warnings.size() == 1);
            CHECK(log.Warnings[0].find(isRemovedFirst ? "::Key and " : "::Key on Trigger and ") != std::string::npos);
            CHECK(log.Warnings[0].find("Lid on Menu isn't called any more") != std::string::npos);
            CHECK(log.Warnings[0].find("hears an event") != std::string::npos);
        }
    }

    TEST_CASE("A script that is only asked for a value in the same line stops the function too, and the warning says what to do") {
        for (bool isCalledByScript : { true, false }) {
            Room room;
            Entity hud = room.Add<Board>();
            Entity enemy = room.Add<Board>();
            room.Add<Key>();
            enemy.SetName("Enemy");

            const auto show = [&] { hud.GetScript<Board>()->Show(enemy.GetScript<Board>()->GetNumber()); };
            if (isCalledByScript)
                Events::Send(Turn { show });
            else
                show();

            WarningLog log;
            room.Area->RemoveEntity(enemy);
            CHECK(s_Given[0]() == 0);
            REQUIRE(log.Warnings.size() == 1);
            CHECK(log.Warnings[0].find("Board on Enemy is gone") != std::string::npos);
            CHECK(log.Warnings[0].find("ask for that on a line before") != std::string::npos);
        }
    }

    TEST_CASE("There is one warning for each script that is gone and each that was called") {
        Room room;
        Entity menus[] = { room.Add<Lid>(), room.Add<Lid>() };
        Entity triggers[] = { room.Add<Key>(), room.Add<Key>() };
        for (Entity trigger : triggers) {
            trigger.GetScript<Key>()->Use([&] {
                for (int i = 0; i < 6; i++)
                    menus[i % 2].GetScript<Lid>()->Open();
            });
            room.Area->RemoveEntity(trigger);
        }

        WarningLog log;
        for (const Number& given : s_Given)
            given();
        CHECK(log.Warnings.size() == 4);
    }

    TEST_CASE("Nothing is said when the script that was called is gone, alone or with the others") {
        for (bool areAllGone : { true, false }) {
            Room room;
            Entity chest = room.Add<Lid>();
            Entity key = room.Add<Key>();
            Events::Send(Turn { [&] { chest.GetScript<Lid>()->Open(); } });

            WarningLog log;
            if (areAllGone)
                room.Area->RemoveEntity(key);
            room.Area->RemoveEntity(chest);

            CHECK(s_Given[0]() == 0);
            CHECK(log.Warnings.empty());
        }
    }

    TEST_CASE("Nothing is said while a scene is left, though an OnDestroy calls the function") {
        for (bool isSceneLeft : { true, false }) {
            Room room;
            Entity first = room.Add<Lid>();
            Entity caller = room.Add<CallsInOnDestroy>();
            Entity last = room.Add<Lid>();
            first.GetScript<Lid>()->Do([&] { last.GetScript<Lid>()->Open(); });
            last.GetScript<Lid>()->Do([&] { first.GetScript<Lid>()->Open(); });

            WarningLog log;
            if (isSceneLeft) {
                room.Area->OnStop();
            } else {
                room.Area->RemoveEntity(first);
                room.Area->RemoveEntity(caller);
            }
            CHECK(log.Warnings.size() == (isSceneLeft ? 0 : 1));
        }
    }

    TEST_CASE("What a function gives has all of its owners, and all of them stay until it ends") {
        for (bool areInOneScene : { true, false }) {
            for (bool doesCallerGo : { true, false }) {
                Room room, otherRoom;
                Entity chest = room.Add<Lid>();
                Entity caller = (areInOneScene ? room : otherRoom).Add<Lid>();
                Entity gone = doesCallerGo ? caller : chest;

                caller.GetScript<Lid>()->Do([&] {
                    chest.GetScript<Lid>()->Do([&] {
                        s_Given.push_back([&] {
                            Give(2);
                            gone.GetScene()->RemoveEntity(gone);
                            CHECK(Lid::s_Deleted == 0);
                            return 1;
                        });
                    });
                });

                const Number given = s_Given[0];
                CHECK(given() == 1);
                CHECK(Lid::s_Deleted == 1);
                CHECK_FALSE(s_Given[1]);
            }
        }
    }

    TEST_CASE("What a called script listens to is its own alone, so it still hears when the caller is gone") {
        Room room;
        Entity chest = room.Add<Lid>();
        Entity key = room.Add<Key>();
        key.GetScript<Key>()->Use([&] { chest.GetScript<Lid>()->ListenToBell(); });

        Lid::s_Heard = 0;
        room.Area->RemoveEntity(key);
        Events::Send(Bell());
        CHECK(Lid::s_Heard == 1);

        room.Area->RemoveEntity(chest);
        Events::Send(Bell());
        CHECK(Lid::s_Heard == 1);
    }

    TEST_CASE("It is the same for each way to a script and each type it is asked for") {
        const std::function<void(Entity)> calls[] = {
            [](Entity chest) { chest.GetScript<Lid>()->Open(); },
            [](Entity chest) { chest.GetScript<Furniture>()->Look(); },
            [](Entity chest) { chest.GetScript<const Lid>()->Look(); },
            [](Entity chest) { chest.GetScript<CanOpen>()->Open(); },
            [](Entity chest) { chest.GetComponent<NativeScriptComponent>().Get<Lid>()->Open(); },
            [](Entity chest) { chest.GetScript<Key>()->OpenOwn(); },
            [](Entity chest) {
                const auto kept = chest.GetScript<Lid>();
                kept->Open();
            }
        };

        for (const auto& call : calls) {
            Room room;
            Entity chest = room.Add<Lid, Key>();
            call(chest);
            Give(2);

            REQUIRE(s_Given.size() == 2);
            CHECK(s_Given[0]() == 1);

            room.Area->RemoveEntity(chest);
            CHECK_FALSE(s_Given[0]);
            CHECK(s_Given[1]() == 2);
        }
    }

    TEST_CASE("Through a plain pointer a call isn't noted, so the caller is the owner") {
        Room room;
        Entity chest = room.Add<Lid>();
        Entity key = room.Add<Key>();

        key.GetScript<Key>()->Use([&] {
            Lid* lid = chest.GetScript<Lid>();
            lid->Open();
        });

        room.Area->RemoveEntity(key);
        CHECK_FALSE(s_Given[0]);
    }

    TEST_CASE("The called function can remove its own script, its entity or its caller, and all stay until it ends") {
        const std::function<void(Entity, Entity)> removes[] = {
            [](Entity chest, Entity) { chest.RemoveComponent<NativeScriptComponent>(); },
            [](Entity chest, Entity) { chest.GetScene()->RemoveEntity(chest); },
            [](Entity, Entity caller) { caller.GetScene()->RemoveEntity(caller); }
        };

        for (const auto& remove : removes) {
            for (bool isCalledByScript : { true, false }) {
                Room room;
                Entity chest = room.Add<Lid>();
                Entity caller = room.Add<Lid>();

                const auto removeInCall = [&] {
                    chest.GetScript<Lid>()->Do([&] {
                        remove(chest, caller);
                        CHECK(Lid::s_Deleted == 0);
                    });
                };

                if (isCalledByScript)
                    caller.GetScript<Lid>()->Do(removeInCall);
                else
                    removeInCall();

                CHECK(Lid::s_Deleted == 1);
            }
        }
    }

    TEST_CASE("After a call that throws, the caller runs again") {
        Room room;
        Entity chest = room.Add<Lid>();
        Entity key = room.Add<Key>();

        key.GetScript<Key>()->Use([&] {
            CHECK_THROWS(chest.GetScript<Lid>()->Do([] { throw std::runtime_error("Stuck"); }));
            Give(2);
        });

        room.Area->RemoveEntity(chest);
        CHECK(Lid::s_Deleted == 1);
        CHECK(s_Given[0]() == 2);

        room.Area->RemoveEntity(key);
        CHECK_FALSE(s_Given[0]);
    }

    TEST_CASE("A script that isn't there is null") {
        Room room;
        Entity key = room.Add<Key>();

        CHECK_FALSE(key.GetScript<Lid>());
        CHECK(key.GetScript<Lid>() == nullptr);
        CHECK(key.GetScript<Key>() != nullptr);
    }

    TEST_CASE("A handle that is kept is null as soon as its script is gone, also while that script still runs") {
        const std::function<void(Entity)> removes[] = {
            [](Entity chest) { chest.RemoveComponent<NativeScriptComponent>(); },
            [](Entity chest) { chest.GetScene()->RemoveEntity(chest); },
            [](Entity chest) { chest.GetScene()->OnStop(); }
        };

        for (const auto& remove : removes) {
            Room room;
            Entity chest = room.Add<Lid>();
            const ScriptHandle<Lid> lid = chest.GetScript<Lid>();
            CHECK(lid);

            lid->Do([&] {
                remove(chest);
                CHECK_FALSE(lid);
                CHECK(Lid::s_Deleted == 0);
            });
            CHECK(Lid::s_Deleted == 1);
            CHECK(lid == nullptr);
        }
    }

    TEST_CASE("A handle that is kept still calls its script when the entity got more scripts") {
        Room room;
        Entity chest = room.Add<Lid>();
        const ScriptHandle<Lid> lid = chest.GetScript<Lid>();

        for (int i = 0; i < 50; i++)
            chest.GetComponent<NativeScriptComponent>().Bind<Key>();
        room.Area->OnFixedUpdateRuntime(0.1f);

        lid->Open();
        CHECK(s_Given[0]() == 1);
    }

    TEST_CASE("A script finds no other in its destructor, because they may be deleted already") {
        Room room;
        AsksInDestructor::s_HasFound = true;
        room.Area->RemoveEntity(room.Add<Lid, AsksInDestructor>());
        CHECK_FALSE(AsksInDestructor::s_HasFound);
    }

    TEST_CASE("Called by a layer, the script still owns what it gives, and the layer what it gives after that") {
        struct Opener : Layer {
            Entity Chest;

            void OnAttach() override {
                Chest.GetScript<Lid>()->Open();
                Give(2);
            }
        };

        Room room;
        const Ref<Opener> opener = CreateRef<Opener>();
        opener->Chest = room.Add<Lid>();

        LayerStack stack;
        stack.PushLayer(opener);

        room.Area->RemoveEntity(opener->Chest);
        CHECK_FALSE(s_Given[0]);
        CHECK(s_Given[1]() == 2);
    }

    TEST_CASE("In its own constructor a script isn't there yet, and can't own what another one gives there") {
        Room room;
        CallsInConstructor::s_Chest = room.Add<Lid>();
        CallsInConstructor::s_Own = room.Add<Key>();

        ErrorLog log;
        CallsInConstructor::s_Own.GetComponent<NativeScriptComponent>().Bind<CallsInConstructor>();
        room.Area->OnFixedUpdateRuntime(0.1f);

        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("CallsInConstructor gives a function in its constructor") != std::string::npos);
        REQUIRE(s_Given.size() == 1);
        CHECK_FALSE(s_Given[0]);
    }

    TEST_CASE("Called in its OnDestroy, what a script gives is never called") {
        Room room;
        room.Area->RemoveEntity(room.Add<OpenedInOnDestroy>());

        REQUIRE(s_Given.size() == 1);
        CHECK_FALSE(s_Given[0]);
        CHECK(Lid::s_Deleted == 1);
    }
}
