#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>

#include <Thane.h>
#include <pause_menu.h>
#include <places.h>
#include <hitting.h>
#include <save_files.h>
#include <show_mode.h>
#include <show_parts.h>
#include <sounds.h>

namespace Demo {
    Str( StartWalking );
    Str( PauseShow    );
    Str( SkipStep     );
    Str( ShowShapes   );
    Str( HideLabels   );

    struct Words {
        std::string Title;
        std::string Text;
        std::string Code;
    };

    struct Step {
        Words Shown;

        std::function<void()> Begin;
        std::function<bool(float)> IsDone;
        float Seconds = 0.0f;
    };

    struct Proof {
        std::string Text;
        bool IsTrue = false;
    };

    struct HeardTalk;
    struct HeardInput;
    struct HeardSounds;
    struct HeardRooms;
    struct MadeThings;
    struct BusyRoom;

    class Director : public Thane::Layer,
                     public Thane::EventListener<Thane::SceneEntered, Thane::SaveFinished, PartChosen>,
                     public Thane::TriggeredListener<Str::StartWalking>,
                     public Thane::TriggeredListener<Str::PauseShow>,
                     public Thane::TriggeredListener<Str::SkipStep>,
                     public Thane::TriggeredListener<Str::ShowShapes>,
                     public Thane::TriggeredListener<Str::HideLabels>,
                     public Thane::TriggeredListener<Str::OpenMenu> {
    public:
        Director() : Layer("Demo") {}

        void OnAttach() override;
        void OnUpdate(float ts) override;
        void OnDetach() override;
        void OnEvent(const Thane::SceneEntered& entered) override;
        void OnEvent(const Thane::SaveFinished& finished) override;
        void OnEvent(const PartChosen& chosen) override;

        void OnEvent(const Thane::Triggered<Str::StartWalking>& action) override;
        void OnEvent(const Thane::Triggered<Str::PauseShow>& action) override;
        void OnEvent(const Thane::Triggered<Str::SkipStep>& action) override;
        void OnEvent(const Thane::Triggered<Str::ShowShapes>& action) override;
        void OnEvent(const Thane::Triggered<Str::HideLabels>& action) override;
        void OnEvent(const Thane::Triggered<Str::OpenMenu>& action) override;

    private:
        struct Label {
            Thane::Entity Back;
            Thane::Entity Text;
        };

        void WriteSteps();
        void WriteSaves();
        void WriteEnd();

        void WriteMoving();
        void WriteWallsAndAreas();
        void WriteRaysAndTags();
        void WriteTilesAndFrames();

        void WriteFigures();
        void WriteStates();
        void WriteDirections();
        void WriteNotifies();

        void WritePictures();
        void WriteCamera();
        void WriteOrder();
        void WriteShaders();

        void WriteTime();
        void WriteSlowMotion();
        void WriteTimers();
        void WritePause();

        void WriteMotion();
        void WriteEases();
        void WriteWays();
        void WriteSequences();

        void WriteMenus();
        void WriteControls();
        void WriteGridAndScroll();
        void WriteLongList();

        void WriteTalks();
        void WriteQuestions(const Ref<HeardTalk>& talk);
        void WriteLeaving(const Ref<HeardTalk>& talk);
        void WriteTalkInSequence(const Ref<HeardTalk>& talk);

        void WriteWords();
        void WriteLanguages();
        void WriteTables();
        void WriteFacts();

        void WriteInput();
        void WriteRules(const Ref<HeardInput>& heard);
        void WriteAxes(const Ref<HeardInput>& heard);
        void WriteSets(const Ref<HeardInput>& heard);
        void WriteWindow(const Ref<HeardInput>& heard);

        void WriteSounds();
        void WriteOneSound(const Ref<HeardSounds>& sounds);
        void WriteFading(const Ref<HeardSounds>& sounds);
        void WriteSoundsOfThings(const Ref<HeardSounds>& sounds);

        void WriteRooms();
        void WriteTransitions(const Ref<HeardRooms>& rooms);
        void WriteArrivals(const Ref<HeardRooms>& rooms);
        void WriteBrokenRoom(const Ref<HeardRooms>& rooms);
        void WriteFailedSwitches(const Ref<HeardRooms>& rooms);
        void WriteStatesOverRooms();
        void FollowSwitch(const Words& words, const std::string& room, const Ref<HeardRooms>& rooms);

        void WriteMade();
        void WriteMadePictures(const Ref<MadeThings>& made);
        void WriteMadeWords(const Ref<MadeThings>& made);
        void WriteMadeRoom(const Ref<MadeThings>& made);

        void WriteTogether();
        void WriteBusyRoom(const Ref<BusyRoom>& room);
        void WriteBusyEnd(const Ref<BusyRoom>& room);

        void WriteFirstVisit();
        void WriteReturn();
        void WriteTwoKeys();
        void WriteFriendAndBarrel();

        void WriteSaveSteps();
        void WriteOddThings();
        void WriteBoxInBox();
        void WriteOddChanges();
        void WriteBadMoments();
        void WriteBrokenFiles();
        void WriteManyThings();
        void WriteRestarts();

        void WaitForFade(const Words& words);
        void Say(const Words& words, float seconds);
        void Do(const Words& words, float seconds, const std::function<void()>& begin);
        void Walk(const Words& words, const Thane::Vec2f& target, float seconds = 0.0f);
        void HitBarrel(const Words& words, int left);
        void Travel(const Words& words, const std::string& scene);
        void Prove(const Words& words, const std::string& proof, const std::function<bool()>& isTrue);
        void Check(const Words& words, float seconds, const std::string& proof, const std::function<bool()>& isTrue);

        void WaitFor(const Words& words, float mostSeconds, const std::function<bool()>& isDone);
        void Watch(const Words& words, float seconds);
        void OpenScene(const Words& words, const std::string& scene);

        void Tap(const Words& words, Thane::KeyCode key, int times);
        void HoldKey(const Words& words, Thane::KeyCode key, float seconds);
        void ShowMenu(const Words& words, const std::function<void(Thane::Screen&)>& build);

        void Save(const Words& words, const std::string& slot);
        void Load(const Words& words, const std::string& slot);
        void SaveAndLoad(const std::string& title, const std::string& what);
        void Restart(const Words& words, const std::function<void()>& before);

        static void UseFade();
        void AskToSave(const std::string& slot);
        void AskToLoad(const std::string& slot);
        bool HasLoaded() const { return m_Loads == 0 && !Thane::Scenes::IsSwitching(); }
        Progress GetProgressAfterThis() const;

        void MoveOn(float ts);
        bool MoveTowards(Thane::Entity walker, const Thane::Vec2f& target, float distance, float ts);

        void StopShow();

        void AddPanel(Thane::Scene& scene);
        void ShowPanel();
        void ShowProofs(const Thane::Vec2f& windowSize);
        void ShowLabels(Thane::Scene& scene);
        void ShowArrow(Thane::Scene& scene);

        friend const std::vector<ShowPart>& GetShowParts();

        Ref<Thane::ActionSet> m_ShowActions;
        RoomSounds m_RoomSounds;

        std::vector<Step> m_Steps;
        size_t m_Current = 0;
        float m_StepTime = 0.0f;
        bool m_HasBegun = false;

        bool m_IsPaused = false;
        bool m_IsSkipping = false;
        ShowMode m_Mode;
        bool m_WantsToWalk = false;

        Thane::Vec2f m_WalkTarget;
        std::string m_PointsAt;

        std::map<std::string, std::string> m_FirstIDs;
        std::string m_CarriedKeyID;
        std::vector<Proof> m_Proofs;
        Progress m_Earlier;

        std::vector<std::string> m_Before;
        std::string m_GoodSave;
        std::map<std::string, bool> m_Saves;
        int m_Loads = 0;
        uint32_t m_Round = 0;
        float m_FadeWait = 0.0f;
        bool m_IsFriendStill = false;

        std::map<entt::entity, Label> m_Labels;
        bool m_AreLabelsHidden = false;
        Thane::Entity m_Arrow;

        Thane::Entity m_Panel;
        Thane::Entity m_Title;
        Thane::Entity m_Text;
        Thane::Entity m_Code;
        Thane::Entity m_Help;

        Thane::Entity m_ProofsBack;
        Thane::Entity m_ProofsText;
    };

    Thane::ProjectSettings GetProject();
}
