#include <director.h>
#include <show_things.h>

using namespace Thane;

namespace Demo {
    namespace Titles {
        constexpr char Time[] = "19. Time";
    }

    Str( ShowTime );

    Str( Slowed );
    Str( Master );
    Str( Bell   );
    Str( Stairs );

    static constexpr float ReadSeconds = 3.0f;
    static constexpr float MostSeconds = 4.0f;

    static constexpr float SlowSpeed = 0.25f;
    static constexpr float LeftEnd = -6.0f;
    static constexpr float RightEnd = 6.0f;

    static float GetX(const std::string& name) {
        return GetPlace(FindByName(name)).X;
    }

    static float GetWay(const std::string& name) {
        return GetX(name) - LeftEnd;
    }

    static void SendRight(const std::string& name) {
        const Entity box = FindByName(name);
        const Vec2f place = GetPlace(box);
        Place(box, { LeftEnd, place.Y });
        Scenes::GetCurrent()->MoveTo(box, { RightEnd, place.Y, 0.0f }, { .Speed = 2.0f });
    }

    static void StepRight(const std::string& name) {
        const Vec2f place = GetPlace(FindByName(name));
        Place(FindByName(name), { place.X + 1.0f, place.Y });
    }

    static bool HasRung(const std::string& name, int wanted) {
        return IsNear(GetWay(name), static_cast<float>(wanted), 0.001f);
    }

    struct Stillness {
        float Seconds = 0.0f;
        float Moved = 0.0f;
        double Played = 0.0;
    };

    // Closes itself after a second, and writes down what went on below it meanwhile
    class ShortPause : public AppState {
    public:
        ShortPause(const Ref<Stillness>& seen) : AppState("ShortPause"), m_Seen(seen) {
            PausesBelow = true;
        }

        void OnAttach() override {
            Label& words = AddScreen("Pause").Add<Label>("Pause");
            words.Place = Place::Center;
            words.Size = 60.0f;

            m_Before = GetAll();
            m_PlayedBefore = Scenes::GetCurrent()->GetSecondsPlayed();
        }

        void OnUpdate(float ts) override {
            m_Seen->Seconds += ts;
            m_Seen->Moved = std::abs(GetAll() - m_Before);
            m_Seen->Played = Scenes::GetCurrent()->GetSecondsPlayed() - m_PlayedBefore;
            if (m_Seen->Seconds >= 1.0f)
                Close();
        }

    private:
        static float GetAll() { return GetX(Str::Slowed) + GetX(Str::Master) + GetX(Str::Bell); }

        Ref<Stillness> m_Seen;
        float m_Before = 0.0f;
        double m_PlayedBefore = 0.0;
    };

    void Director::WriteTime() {
        OpenScene({ Titles::Time, "A scene has its own time. A game can slow it down, stop it, and be told when it is over.", "scenes/Show/ShowTime.thicket" }, Str::ShowTime);
        WriteSlowMotion();
        WriteTimers();
        WritePause();
    }

    void Director::WriteSlowMotion() {
        const Ref<double> began = CreateRef<double>(0.0);
        const Words slow = { Titles::Time, "Both run at the same speed. The game slows the scene to a quarter, but not the blue one.", "scene.ChangeSpeed( 0.25f, { .Seconds = 2.5f } );" };
        Do(slow, 0.0f, [began] {
            Scene& scene = *Scenes::GetCurrent();
            SendRight(Str::Slowed);
            SendRight(Str::Master);
            scene.ChangeSpeed(SlowSpeed, { .Seconds = 2.5f });
            *began = scene.GetSecondsPlayed();
        });
        Watch(slow, 2.0f);
        Check(slow, 0.0f, "The scene runs at a quarter", [] { return IsNear(Scenes::GetCurrent()->GetSpeed(), SlowSpeed, 0.001f); });
        Check(slow, 0.0f, "Who ignores it is 4 times as quick", [] { return GetWay(Str::Master) > 3.0f && IsNear(GetWay(Str::Slowed) / GetWay(Str::Master), SlowSpeed, 0.03f); });
        Check(slow, 0.0f, "The seconds of the scene are slower too", [began] {
            const float seconds = static_cast<float>(Scenes::GetCurrent()->GetSecondsPlayed() - *began);
            return IsNear(seconds, GetWay(Str::Master) / 2.0f * SlowSpeed, 0.05f);
        });
        Watch(slow, 1.0f);
        Check(slow, ReadSeconds, "After its time all is quick again", [] { return Scenes::GetCurrent()->GetSpeed() == 1.0f && GetWay(Str::Slowed) > 1.5f; });
    }

    void Director::WriteTimers() {
        const Words after = { Titles::Time, "The yellow box jumps once, half a second from now.", "scene.After( 0.5f, jump );" };
        Do(after, 0.0f, [] { Scenes::GetCurrent()->After(0.5f, [] { StepRight(Str::Bell); }); });
        Watch(after, 0.3f);
        Check(after, 0.0f, "Not before its time", [] { return HasRung(Str::Bell, 0); });
        Watch(after, 0.8f);
        Check(after, ReadSeconds, "Then once", [] { return HasRung(Str::Bell, 1); });

        const Words every = { Titles::Time, "The green box goes one mark further, every 0.4 seconds, five times.", "scene.Every( 0.4f, step, { .Times = 5 } );" };
        Do(every, 0.0f, [] { Scenes::GetCurrent()->Every(0.4f, [] { StepRight(Str::Stairs); }, { .Times = 5 }); });
        Watch(every, 1.0f);
        Check(every, 0.0f, "After one second: two marks", [] { return HasRung(Str::Stairs, 2); });
        Watch(every, 2.0f);
        Check(every, ReadSeconds, "Five marks and no more", [] { return HasRung(Str::Stairs, 5); });

        const Words slow = { Titles::Time, "Yellow again after half a second, but the scene runs at half speed. So it takes a whole one.", "scene.ChangeSpeed( 0.5f );" };
        const Ref<TimeHandle> half = CreateRef<TimeHandle>();
        Do(slow, 0.0f, [half] {
            *half = Scenes::GetCurrent()->ChangeSpeed(0.5f);
            Scenes::GetCurrent()->After(0.5f, [] { StepRight(Str::Bell); });
        });
        Watch(slow, 0.8f);
        Check(slow, 0.0f, "Timers follow the speed of the scene", [] { return HasRung(Str::Bell, 1); });
        Watch(slow, 0.5f);
        Check(slow, ReadSeconds, "And ring later", [half] {
            half->Stop();
            return HasRung(Str::Bell, 2);
        });
    }

    void Director::WritePause() {
        const Ref<Stillness> seen = CreateRef<Stillness>();
        const Words pause = { Titles::Time, "Both run and yellow jumps. Then a menu pauses the game for a second: also the one who ignores the speed.", "PausesBelow = true;" };
        Do(pause, 0.0f, [] {
            SendRight(Str::Slowed);
            SendRight(Str::Master);
            Scenes::GetCurrent()->Every(0.3f, [] { StepRight(Str::Bell); }, { .Times = 8 });
        });
        Watch(pause, 1.0f);
        Do(pause, 0.0f, [seen] { AppStates::Push(CreateRef<ShortPause>(seen)); });
        WaitFor(pause, MostSeconds, [seen] { return seen->Seconds >= 1.0f; });
        Check(pause, 0.0f, "Nothing goes on in a pause", [seen] { return seen->Seconds >= 1.0f && seen->Moved == 0.0f && seen->Played == 0.0; });
        Watch(pause, 2.0f);
        Check(pause, ReadSeconds, "After it all goes on", [] { return IsNear(GetWay(Str::Slowed), 6.0f, 0.3f) && IsNear(GetWay(Str::Master), 6.0f, 0.3f) && HasRung(Str::Bell, 10); });
    }
}
