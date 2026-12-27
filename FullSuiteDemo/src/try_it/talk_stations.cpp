#include <try_it/stations.h>

#include <try_it/controls.h>
#include <try_it/opened_menu.h>
#include <try_it/scene_parts.h>
#include <try_it/station_page.h>
#include <try_it/talk_box.h>
#include <try_it/try_it.h>
#include <try_it/try_scenes.h>

using namespace Thane;

namespace Demo {
    Str( TryLines     );
    Str( TryQuestions );
    Str( TryShop      );
    Str( TryGreeting  );
    Str( TryLongStory );
    Str( TryRadio     );
    Str( TryWalk      );
    Str( TryMeeting   );

    Str( TryCoins     );
    Str( TryVisits    );
    Str( TryRains     );

    Str( TryWalkOver  );
    Str( TryWalkBack  );

    Str( TalkRoom     );
    Str( Red          );
    Str( Blue         );

    static const std::vector<TryDevice> All = { TryDevice::Keys, TryDevice::DPad, TryDevice::Stick, TryDevice::Mouse };

    static constexpr int CoinsAtFirst = 10;

    static const Vec3f RedPlace = { -6.0f, 1.2f, 0.0f };
    static const Vec3f BesideBlue = { 4.6f, 1.2f, 0.0f };
    static const Vec3f BluePlace = { 6.0f, 1.2f, 0.0f };

    static Variables& GetFacts() {
        return Storage::Get(Lifetime::Run).GetValues();
    }

    static Text DescribeCoins() {
        return "Coins: " + std::to_string(GetFacts().Get(Str::TryCoins, CoinsAtFirst));
    }

    // One talk at a time, so a second press begins it anew
    static void StartTalk(StationPage& page, const Ref<Talk>& talk, const std::string& name, const TalkOptions& options = {}) {
        talk->Stop();
        *talk = page.StartDialogue(name, options);
    }

    static void BuildLines(StationPage& page, Panel& area) {
        const Ref<Talk> talk = CreateRef<Talk>();
        Column& column = AddMiddleColumn(area);
        TalkBox::Add(column);
        AddButton(column, "Start the talk", [&page, talk] { StartTalk(page, talk, Str::TryLines); });
    }

    static void BuildQuestions(StationPage& page, Panel& area) {
        const Ref<Talk> talk = CreateRef<Talk>();
        Column& column = AddMiddleColumn(area);
        TalkBox::Add(column);
        AddButton(column, "Start the talk", [&page, talk] { StartTalk(page, talk, Str::TryQuestions); });
    }

    static void BuildShop(StationPage& page, Panel& area) {
        GetFacts().Set(Str::TryCoins, CoinsAtFirst);
        const Ref<Talk> talk = CreateRef<Talk>();
        Column& column = AddMiddleColumn(area);
        AddWords(column, DescribeCoins, WordSize, WordColor);
        TalkBox::Add(column);
        AddButton(column, "Go to the smith", [&page, talk] { StartTalk(page, talk, Str::TryShop); });
    }

    static void BuildGreeting(StationPage& page, Panel& area) {
        GetFacts().Set(Str::TryVisits, 0);
        GetFacts().Set(Str::TryRains, false);

        const Ref<Talk> talk = CreateRef<Talk>();
        Column& column = AddMiddleColumn(area);
        AddWords(column, [] {
            const std::string weather = GetFacts().Get(Str::TryRains, false) ? "it rains" : "it is dry";
            return Text("Visits: " + std::to_string(GetFacts().Get(Str::TryVisits, 0)) + ", " + weather);
        }, WordSize, WordColor);
        TalkBox::Add(column);

        Row& row = AddControlRow(column);
        AddButton(row, "Visit the keeper", [&page, talk] { StartTalk(page, talk, Str::TryGreeting); });
        AddButton(row, "Rain or no rain", [] { GetFacts().Set(Str::TryRains, !GetFacts().Get(Str::TryRains, false)); });
        AddButton(row, "Forget the visits", [] { GetFacts().Set(Str::TryVisits, 0); });
    }

    static void BuildSkip(StationPage& page, Panel& area) {
        const Ref<Talk> talk = CreateRef<Talk>();
        Column& column = AddMiddleColumn(area);
        AddWords(column, DescribeCoins, WordSize, WordColor);
        TalkBox::Add(column);

        Row& row = AddControlRow(column);
        AddButton(row, "Start with no coins", [&page, talk] {
            GetFacts().Set(Str::TryCoins, 0);
            StartTalk(page, talk, Str::TryLongStory);
        });
        AddButton(row, "Skip", [talk] {
            if (!talk->Skip())
                TryIt::Saw("There is nothing to skip now");
        });
    }

    static void BuildRadio(StationPage& page, Panel& area) {
        const Ref<Talk> talk = CreateRef<Talk>();
        Column& column = AddMiddleColumn(area);
        AddWords(column, [talk] { return Text("Seconds left: " + DescribeNumber(talk->GetSecondsLeft())); }, WordSize, WordColor);
        TalkBox::Add(column);

        Row& row = AddControlRow(column);
        AddButton(row, "Start the talk", [&page, talk] { StartTalk(page, talk, Str::TryRadio); });
        AddButton(row, "Pause under a menu", [] {
            OpenedMenu::Open("Pause", [](OpenedMenu& pause, Column& menu) {
                AddButton(menu, "Go on", [&pause] { pause.Close(); });
                pause.CloseOnBack();
            });
        });
    }

    static void BuildLeaving(StationPage& page, Panel& area) {
        const Ref<Talk> talk = CreateRef<Talk>();
        const Ref<TalkPlace> kept = CreateRef<TalkPlace>();
        Column& column = AddMiddleColumn(area);
        AddWords(column, [kept] { return Text(kept->IsEmpty() ? "No place is kept" : "A place is kept"); }, WordSize, WordColor);
        TalkBox::Add(column);

        Row& row = AddControlRow(column);
        AddButton(row, "Start at the beginning", [&page, talk] { StartTalk(page, talk, Str::TryQuestions); });
        AddButton(row, "Leave", [talk, kept] {
            if (!talk->IsRunning())
                return;

            *kept = talk->GetPlace();
            talk->Stop();
        });
        AddButton(row, "Come back", [&page, talk, kept] { StartTalk(page, talk, Str::TryQuestions, { .At = *kept }); });
    }

    void BuildTalkRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        AddBox(scene, Str::Red, RedPlace, RedColor);
        AddBox(scene, Str::Blue, BluePlace, BlueColor);
    }

    struct Walk {
        TimeHandle Moving;
        Listener Messages;
    };

    static void WalkFor(const DialogueSent& sent, const Ref<Walk>& walk, const Vec3f& place) {
        static constexpr float Seconds = 2.0f;

        if (!IsIn(Str::TalkRoom)) {
            sent.Done();
            return;
        }

        Scene& scene = *Scenes::GetCurrent();
        Entity red = scene.FindEntity(Str::Red);
        walk->Moving.Stop();
        if (sent.IsSkipping) {
            red.GetComponent<TransformComponent>().Translation = place;
            sent.Done();
            return;
        }

        walk->Moving = scene.MoveTo(red, place, { .Seconds = Seconds, .Ease = Ease::InOutSine, .OnDone = [sent] {
            TryIt::Saw("Red is there");
            sent.Done();
        } });
    }

    static void PutBack(const std::string& name, const Vec3f& place) {
        if (IsIn(Str::TalkRoom))
            Scenes::GetCurrent()->FindEntity(name).GetComponent<TransformComponent>().Translation = place;
    }

    static void BuildWalkAndTalk(StationPage& page, Panel& area) {
        Scenes::Switch(Str::TalkRoom);
        const Ref<Talk> talk = CreateRef<Talk>();
        const Ref<Walk> walk = CreateRef<Walk>();
        walk->Messages = Events::Listen<DialogueSent>([walk = std::weak_ptr(walk)](const DialogueSent& sent) {
            if (sent.Is(Str::TryWalkOver))
                WalkFor(sent, walk.lock(), BesideBlue);
            else if (sent.Is(Str::TryWalkBack))
                WalkFor(sent, walk.lock(), RedPlace);
        });
        page.OnLeave = [walk] { walk->Messages = {}; };

        Column& column = AddLowColumn(area);
        TalkBox::Add(column);

        Row& row = AddControlRow(column);
        AddButton(row, "Start the talk", [&page, talk, walk] {
            walk->Moving.Stop();
            PutBack(Str::Red, RedPlace);
            StartTalk(page, talk, Str::TryWalk);
        });
        AddButton(row, "Skip", [talk] { talk->Skip(); });
    }

    static void PlayMeeting(const Ref<Sequence>& sequence, TalkSkip whenSkipped) {
        if (!IsIn(Str::TalkRoom))
            return;

        sequence->Stop();
        PutBack(Str::Red, RedPlace);

        Scene& scene = *Scenes::GetCurrent();
        const Entity red = scene.FindEntity(Str::Red);
        *sequence = scene.StartSequence();
        sequence->MoveTo(red, BesideBlue, { .Seconds = 2.0f, .Ease = Ease::InOutSine })
            .Talk(Str::TryMeeting, { .WhenSkipped = whenSkipped })
            .Do([] { TryIt::Saw("Red goes back"); })
            .MoveTo(red, RedPlace, { .Seconds = 2.0f, .Ease = Ease::InOutSine })
            .Do([] { TryIt::Saw("The sequence is over"); });
    }

    static void BuildMeeting(StationPage& page, Panel& area) {
        Scenes::Switch(Str::TalkRoom);
        const Ref<Sequence> sequence = CreateRef<Sequence>();
        const Ref<TalkSkip> whenSkipped = CreateRef<TalkSkip>(TalkSkip::ToAnswers);

        Column& column = AddLowColumn(area);
        TalkBox::Add(column);
        AddWords(column, [sequence] { return Text(sequence->IsRunning() ? "The sequence is at step " + std::to_string(sequence->GetStep()) : "No sequence runs"); }, WordSize, WordColor);

        Row& row = AddControlRow(column);
        AddButton(row, "Start", [sequence, whenSkipped] { PlayMeeting(sequence, *whenSkipped); });
        AddButton(row, "Skip it all", [sequence] { sequence->Finish(); });
        Choice& skip = AddChoice(row, "Skipping, from the next start", { "Stops at answers", "Ends the talk" });
        skip.OnChange = [whenSkipped](size_t option) { *whenSkipped = option == 0 ? TalkSkip::ToAnswers : TalkSkip::Stop; };
    }

    StationPart MakeTalkStations() {
        return { "8. Talks", {
            { "TalkLines", "A talk, line by line",
              "Start it, go up to Go on, and press that until the talk is over. Press it while a line is still typed too.",
              "The first press shows the rest of a line, the next one goes on. Hello comes twice, and is typed twice.",
              All, BuildLines },
            { "TalkQuestions", "Questions to choose from",
              "Ask all three, in any order.",
              "The answers come when the line is typed, and one of them has the highlight. What you asked is gone the next time. After the third there is only one last line.",
              All, BuildQuestions },
            { "TalkReason", "An answer that is off, with its reason",
              "Try to buy the lamp. Then find coins until you can, and buy it.",
              "The lamp is gray and says why. You can go over it, but not pick it. With 20 coins it is on, and after that you have 20 less.",
              All, BuildShop },
            { "TalkGreeting", "What was before changes what is said",
              "Visit the keeper four times, with rain and without. Then let the visits be forgotten.",
              "The first visit has other words than the later ones, and the number is right. Wet only when it rains. From the fourth visit on there is a line more.",
              All, BuildGreeting },
            { "TalkSkip", "Skip to the answers",
              "Start, and skip at any moment, also while a line is typed. Pick something, and skip again.",
              "It stops at the question with 3 coins, and doesn't show the lines before it. The second skip ends it with 4 coins.",
              All, BuildSkip },
            { "TalkRadio", "A talk that goes on by itself",
              "Start it and only watch. Then again: press Go on early, pick an answer, and pause in the middle.",
              "Each line stays as long as it says. Without an answer you hear that you said nothing. In a pause the seconds stand still.",
              All, BuildRadio },
            { "TalkLeaving", "Leave a talk and come back",
              "Ask one question, leave, and come back. Leave while a line is said, too.",
              "It goes on where you left, and says that line again. What you had asked is still gone.",
              All, BuildLeaving },
            { "TalkWalk", "Walk and talk",
              "Start it and go on. Press Go on and Skip while red walks.",
              "The next line waits until red has arrived, and Go on doesn't end that. After Skip red arrives first, and then the talk goes to its end, with red back at the left.",
              All, BuildWalkAndTalk, StationBelow::Scene },
            { "TalkInSequence", "A sequence with a talk in it, and skipping it",
              "Watch it once. Then skip it while red walks, in the middle of the talk, and after your answer. Then the same with the other choice.",
              "It stops at the answers, and after yours the rest is played. With Ends the talk, nobody asks you, and red is back at the left at once.",
              All, BuildMeeting, StationBelow::Scene }
        } };
    }
}
