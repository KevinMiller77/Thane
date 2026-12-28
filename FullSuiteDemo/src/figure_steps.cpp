#include <director.h>
#include <show_things.h>
#include <walking.h>

#include <algorithm>

using namespace Thane;

namespace Demo {
    namespace Titles {
        constexpr char Figures[] = "17. Figures";
    }

    Str( ShowFigures );

    Str( Mechanic );
    Str( Frozen   );
    Str( Normal   );
    Str( Hasty    );

    Str( Idle     );
    Str( Walk     );
    Str( Speed    );

    Str( Step     );
    Str( Swing    );
    Str( Hit      );

    static constexpr float ReadSeconds = 3.0f;
    static constexpr float MostSeconds = 4.0f;

    static constexpr float WalkFramesPerSecond = 12.0f;
    static constexpr float FramesPerStep = 4.0f;

    static const std::vector<int> Angles = { 0, 45, 90, 135, 180, 225, 270, 315 };

    static std::string GetWalker(int angle) {
        return "Walker" + std::to_string(angle);
    }

    static bool IsIn(const std::string& state) {
        return GetAnimator(Str::Mechanic).GetStateName() == state;
    }

    static void SetSpeed(const std::string& name, float speed) {
        GetAnimator(name).SetFloat(Str::Speed, speed);
    }

    static void Ask(const std::string& trigger) {
        GetAnimator(Str::Mechanic).SetTrigger(trigger);
    }

    static int Count(const std::string& name, const std::string& notify) {
        return FindByName(name).GetScript<HearNotifies>()->GetCount(notify);
    }

    static bool IsCount(const std::string& name, const std::string& notify, int wanted, int by = 0) {
        const int count = Count(name, notify);
        if (std::abs(count - wanted) <= by)
            return true;

        LOG_ERR("[Demo] %s heard %s %d times, not %d\n", name.c_str(), notify.c_str(), count, wanted);
        return false;
    }

    static int GetSteps(float seconds, float playRate) {
        return static_cast<int>(seconds * WalkFramesPerSecond * playRate / FramesPerStep) + 1;
    }

    void Director::WriteFigures() {
        OpenScene({ Titles::Figures, "Figures whose pictures follow a state machine. The game only tells them numbers and triggers.", "scenes/Show/ShowFigures.thicket" }, Str::ShowFigures);
        WriteStates();
        WriteDirections();
        WriteNotifies();
    }

    void Director::WriteStates() {
        const Words walk = { Titles::Figures, "The big one stands. The game says that their speed is 1, and they walk.", "animator.SetFloat( \"Speed\", 1.0f );" };
        Check(walk, ReadSeconds, "Without a speed they stand", [] { return IsIn(Str::Idle); });
        Do(walk, 0.0f, [] { SetSpeed(Str::Mechanic, 1.0f); });
        Watch(walk, 0.2f);
        Check(walk, ReadSeconds, "A speed makes them walk", [] { return IsIn(Str::Walk); });

        const Words attack = { Titles::Figures, "They attack out of the walk. In the middle of it the game asks for another action, which isn't allowed there.", "animator.SetTrigger( \"Use\" );" };
        Do(attack, 0.0f, [] { Ask(Str::Attack); });
        Watch(attack, 0.1f);
        Check(attack, 0.0f, "A trigger starts the attack", [] { return IsIn(Str::Attack); });
        Do(attack, 0.0f, [] { Ask(Str::Use); });
        Watch(attack, 0.1f);
        Check(attack, 0.0f, "Nothing else starts during it", [] { return IsIn(Str::Attack); });
        WaitFor(attack, MostSeconds, [] { return !IsIn(Str::Attack); });
        Watch(attack, 0.2f);
        Check(attack, ReadSeconds, "Nor later: they walk on", [] { return IsIn(Str::Walk); });

        const Words stand = { Titles::Figures, "Speed 0, and they stand again.", "animator.SetFloat( \"Speed\", 0.0f );" };
        Do(stand, 0.0f, [] { SetSpeed(Str::Mechanic, 0.0f); });
        Watch(stand, 0.2f);
        Check(stand, ReadSeconds, "Speed 0 lets them stand", [] { return IsIn(Str::Idle); });

        const Words cover = { Titles::Figures, "One animation is laid over the state, played once. Below it they still stand.", "animator.PlayOverride( set->GetSequence( \"Use\" ) );" };
        Do(cover, 0.0f, [] {
            AnimInstance& animator = GetAnimator(Str::Mechanic);
            animator.PlayOverride(animator.GetStateMachine().Get()->GetAnimSet()->GetSequence(Str::Use));
        });
        Watch(cover, 0.1f);
        Check(cover, 0.0f, "It covers the state", [] { return GetAnimator(Str::Mechanic).IsOverridePlaying() && IsIn(Str::Idle); });
        WaitFor(cover, MostSeconds, [] { return !GetAnimator(Str::Mechanic).IsOverridePlaying(); });
        Check(cover, ReadSeconds, "And ends by itself", [] { return !GetAnimator(Str::Mechanic).IsOverridePlaying() && IsIn(Str::Idle); });
    }

    void Director::WriteDirections() {
        const Words circle = { Titles::Figures, "Eight figures look out of a circle and walk. Three of the directions are pictures of others, mirrored.", "animator.SetFacing( direction );" };
        Do(circle, 0.0f, [] {
            for (const int angle : Angles) {
                GetAnimator(GetWalker(angle)).SetFacing(GetPlace(FindByName(GetWalker(angle))) - Vec2f(3.0f, 0.7f));
                SetSpeed(GetWalker(angle), 1.0f);
            }
        });
        Watch(circle, 0.3f);
        Check(circle, ReadSeconds, "Eight directions, eight pictures", [] {
            std::vector<std::pair<Ref<Sprite>, bool>> pictures;
            for (const int angle : Angles) {
                const AnimInstance& animator = GetAnimator(GetWalker(angle));
                const std::pair<Ref<Sprite>, bool> picture = { animator.GetSprite(), animator.IsFlippedX() };
                if (!picture.first || std::find(pictures.begin(), pictures.end(), picture) != pictures.end())
                    return false;

                pictures.push_back(picture);
            }

            return true;
        });
        Check(circle, ReadSeconds, "Only 0, 45 and 315 are mirrored", [] {
            return std::all_of(Angles.begin(), Angles.end(), [](int angle) {
                return GetAnimator(GetWalker(angle)).IsFlippedX() == (angle == 0 || angle == 45 || angle == 315);
            });
        });
    }

    void Director::WriteNotifies() {
        const Ref<float> began = CreateRef<float>(0.0f);
        const Ref<float> seconds = CreateRef<float>(0.0f);
        const Words steps = { Titles::Figures, "Three figures walk at rate 0, 1 and 3. Each foot on the ground tells the game, which counts.", "void OnNotify( const std::string& name ) override;" };
        Do(steps, 0.0f, [began] {
            *began = Scenes::GetCurrent()->GetSecondsPlayed();
            for (const char* name : { Str::Frozen, Str::Normal, Str::Hasty })
                SetSpeed(name, 1.0f);
        });
        Watch(steps, 2.0f);
        Do(steps, 0.0f, [began, seconds] { *seconds = Scenes::GetCurrent()->GetSecondsPlayed() - *began; });
        Check(steps, 0.0f, "Two seconds of walking: 7 steps", [seconds] { return *seconds > 1.9f && IsCount(Str::Normal, Str::Step, GetSteps(*seconds, 1.0f), 1); });
        Check(steps, 0.0f, "Rate 3: 19 steps", [seconds] { return IsCount(Str::Hasty, Str::Step, GetSteps(*seconds, 3.0f), 1); });
        Check(steps, ReadSeconds, "Rate 0: they stand still", [] { return Count(Str::Frozen, Str::Step) <= 1; });

        const Words swing = { Titles::Figures, "One attack. It tells the swing and the hit, each once.", "- { Name: Hit, Frame: 5 }" };
        const auto attack = [](float playRate) {
            FindByName(Str::Mechanic).GetScript<HearNotifies>()->Forget();
            GetAnimator(Str::Mechanic).PlayRate = playRate;
            Ask(Str::Attack);
        };
        const auto heardOnce = [] { return IsIn(Str::Idle) && IsCount(Str::Mechanic, Str::Swing, 1) && IsCount(Str::Mechanic, Str::Hit, 1); };

        Do(swing, 0.0f, [attack] { attack(1.0f); });
        Watch(swing, 0.1f);
        WaitFor(swing, MostSeconds, [] { return IsIn(Str::Idle); });
        Check(swing, ReadSeconds, "One attack tells each thing once", heardOnce);

        const Words quick = { Titles::Figures, "The same at rate 30, faster than the screen can show. Nothing may be left out.", "animator.PlayRate = 30.0f;" };
        Do(quick, 0.0f, [attack] { attack(30.0f); });
        Watch(quick, 0.3f);
        Check(quick, ReadSeconds, "Also when frames are passed over", heardOnce);
        Do(quick, 0.0f, [] { GetAnimator(Str::Mechanic).PlayRate = 1.0f; });
    }
}
