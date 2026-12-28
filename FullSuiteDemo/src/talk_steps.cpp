#include <director.h>
#include <show_things.h>

using namespace Thane;

namespace Demo {
    namespace Titles {
        constexpr char Talks[] = "22. Talks";
    }

    Str( ShowTalks    );

    Str( ShowSmith    );
    Str( ShowStory    );
    Str( ShowGreeting );

    Str( ShowCoins    );
    Str( ShowRings    );
    Str( RingBell     );

    Str( Smith        );
    Str( Visitor      );
    Str( Speech       );
    Str( Answers      );
    Str( Lamp         );

    static constexpr float ReadSeconds = 3.0f;
    static constexpr float LineSeconds = 1.5f;
    static constexpr float HearSeconds = 0.1f;
    static constexpr float MostSeconds = 4.0f;

    static void SetWords(const std::string& name, const Text& words) {
        if (const Entity entity = FindByName(name))
            entity.GetComponent<TextComponent>().Text = words;
    }

    // Shows the talk over the two who speak, and keeps what was heard
    struct HeardTalk {
        Talk Running;
        TalkLine Line;
        std::vector<TalkAnswer> Answers;
        TalkPlace Left;
        Sequence Around;

        std::vector<std::string> Said;
        std::vector<std::string> Changed;
        int Started = 0;
        int Rung = 0;
        int Ended = 0;
        int Stopped = 0;

        std::vector<Listener> Listeners;

        void Hear();
        void Start(const std::string& name, const TalkPlace& at = {});
        int Pick(int number) { return Running.Pick(number) ? number : -1; }
    };

    void HeardTalk::Hear() {
        Listeners.push_back(Events::Listen<DialogueStarted>([this](const DialogueStarted& started) {
            Running = started.Talk;
            Started++;
        }));
        Listeners.push_back(Events::Listen<DialogueSaid>([this](const DialogueSaid& said) {
            Line = said.Line;
            Answers = said.Answers;
            Said.push_back(said.Line.Words.Get());
            SetWords(Str::Speech, said.Line.Speaker + ": " + said.Line.Words.Get());

            std::string all;
            for (const TalkAnswer& answer : Answers)
                all += "- " + (answer.CanBePicked ? answer.Words.Get() : answer.Words.Get() + " (" + answer.Reason.Get() + ")") + "\n";
            SetWords(Str::Answers, all);
        }));
        Listeners.push_back(Events::Listen<DialogueSent>([this](const DialogueSent& sent) { Rung += sent.Is(Str::RingBell) ? 1 : 0; }));
        Listeners.push_back(Events::Listen<DialogueEnded>([this](const DialogueEnded& ended) {
            (ended.WasStopped ? Stopped : Ended)++;
            Answers.clear();
            SetWords(Str::Speech, "");
            SetWords(Str::Answers, "");
        }));
        Listeners.push_back(Events::Listen<VariableChanged>([this](const VariableChanged& changed) { Changed.push_back(changed.Name); }));
    }

    void HeardTalk::Start(const std::string& name, const TalkPlace& at) {
        Said.clear();
        Running = Scenes::GetCurrent()->StartDialogue(name, { .Speakers = { { Str::Smith, FindByName(Str::Smith) }, { Str::Visitor, FindByName(Str::Visitor) } }, .At = at });
    }

    static int GetNumber(const std::string& name) {
        return Storage::Get(Lifetime::Playthrough).GetValues().Get(name, name == Str::ShowCoins ? 10 : 0);
    }

    void Director::WriteTalks() {
        const Ref<HeardTalk> talk = CreateRef<HeardTalk>();
        const Words begin = { Titles::Talks, "Two who talk. The words stand in files, and the game only asks for the next line.", "scenes/Show/ShowTalks.thicket" };
        OpenScene(begin, Str::ShowTalks);
        Do(begin, 0.0f, [talk] { talk->Hear(); });

        WriteQuestions(talk);
        WriteLeaving(talk);
        WriteTalkInSequence(talk);
        Do(begin, 0.0f, [talk] { talk->Listeners.clear(); });
    }

    void Director::WriteQuestions(const Ref<HeardTalk>& talk) {
        const auto step = [this](const Words& words, const std::function<void()>& change) {
            Do(words, LineSeconds, change);
            Watch(words, HearSeconds);
        };

        const Words lines = { Titles::Talks, "The first line, and the next one, which has a number of the game in it.", "scene.StartDialogue( \"ShowSmith\" );   talk.NextLine();" };
        step(lines, [talk] { talk->Start(Str::ShowSmith); });
        Check(lines, ReadSeconds, "The start and who speaks are told", [talk] { return talk->Started == 1 && talk->Line.Words.Get() == "Never seen you before." && talk->Line.SpeakerEntity == FindByName(Str::Smith); });
        step(lines, [talk] { talk->Running.NextLine(); });
        Check(lines, ReadSeconds, "A line has the number of the game", [talk] { return talk->Line.Words.Get() == "You have 10 coins. What will it be?"; });

        const Words reason = { Titles::Talks, "Three answers. The lamp is too dear: it is shown, with the reason, but can't be picked.", "If: { ShowCoins: \">= 20\" }" };
        Check(reason, ReadSeconds, "It says why an answer is closed", [talk] {
            return talk->Answers.size() == 3 && !talk->Answers[0].CanBePicked && talk->Answers[1].CanBePicked && talk->Answers[0].Reason.Get() == "You need 20 coins, and you have 10.";
        });

        const Words change = { Titles::Talks, "They find 10 coins. The answer changes the number, the game hears it, and the lamp can be bought.", "Add: { ShowCoins: 10 }" };
        step(change, [talk] {
            talk->Changed.clear();
            talk->Pick(1);
        });
        Check(change, ReadSeconds, "An answer changes a number of the game", [talk] { return GetNumber(Str::ShowCoins) == 20 && talk->Changed == std::vector<std::string> { Str::ShowCoins } && talk->Answers.size() == 3 && talk->Answers[0].CanBePicked; });
        step(change, [talk] { talk->Pick(0); });
        Check(change, ReadSeconds, "The lamp costs 20", [talk] { return GetNumber(Str::ShowCoins) == 0 && talk->Answers.size() == 3 && !talk->Answers[0].CanBePicked; });

        const Words end = { Titles::Talks, "The last answer ends the talk. It begins again, and the smith knows them now.", "Once: Playthrough" };
        step(end, [talk] { talk->Pick(2); });
        Check(end, 0.0f, "The end is told once", [talk] { return talk->Ended == 1 && talk->Stopped == 0 && !talk->Running.IsRunning(); });
        step(end, [talk] { talk->Start(Str::ShowSmith); });
        Check(end, ReadSeconds, "A line with Once doesn't come again", [talk] { return talk->Said == std::vector<std::string> { "You have 0 coins. What will it be?" }; });
        step(end, [talk] { talk->Pick(2); });
    }

    void Director::WriteLeaving(const Ref<HeardTalk>& talk) {
        const auto step = [this](const Words& words, const std::function<void()>& change) {
            Do(words, LineSeconds, change);
            Watch(words, HearSeconds);
        };

        const Words leave = { Titles::Talks, "They leave in the middle of a story, at the second line. The game keeps the place.", "const TalkPlace place = talk.GetPlace();   talk.Stop();" };
        step(leave, [talk] { talk->Start(Str::ShowStory); });
        step(leave, [talk] { talk->Running.NextLine(); });
        step(leave, [talk] {
            talk->Left = talk->Running.GetPlace();
            talk->Running.Stop();
        });
        Check(leave, ReadSeconds, "A talk that is left is stopped, not ended", [talk] { return talk->Stopped == 1 && talk->Ended == 2 && !talk->Running.IsRunning(); });

        const Words back = { Titles::Talks, "They come back, and it goes on where it was.", "scene.StartDialogue( \"ShowStory\", { .At = place } );" };
        step(back, [talk] { talk->Start(Str::ShowStory, talk->Left); });
        Check(back, ReadSeconds, "It goes on at the second line", [talk] { return talk->Said == std::vector<std::string> { "How dark?" }; });

        const Words skip = { Titles::Talks, "The rest is skipped. The lines aren't shown, but what they do counts.", "talk.Skip();" };
        step(skip, [talk] {
            talk->Said.clear();
            talk->Running.Skip();
        });
        Check(skip, ReadSeconds, "Skipped lines still count", [talk] { return GetNumber(Str::ShowRings) == 1 && talk->Rung == 1; });
        Check(skip, ReadSeconds, "Skipping stops at the question", [talk] { return talk->Running.IsRunning() && talk->Answers.size() == 2 && talk->Said.size() <= 1; });
        step(skip, [talk] { talk->Pick(1); });
    }

    void Director::WriteTalkInSequence(const Ref<HeardTalk>& talk) {
        static constexpr float LampStart = -4.0f;
        static constexpr float LampMiddle = 0.0f;
        static constexpr float LampEnd = 4.0f;

        const auto getLampX = [] { return GetPlace(FindByName(Str::Lamp)).X; };
        const Words wait = { Titles::Talks, "The lamp goes to the middle. There it waits until the two have talked, and then it goes on.", "scene.StartSequence().MoveTo( ... ).Talk( \"ShowGreeting\" ).MoveTo( ... );" };
        Do(wait, 0.0f, [talk] {
            talk->Said.clear();
            const Entity lamp = FindByName(Str::Lamp);
            const float height = GetPlace(lamp).Y;
            Place(lamp, { LampStart, height });
            talk->Around = Scenes::GetCurrent()->StartSequence();
            talk->Around.MoveTo(lamp, { LampMiddle, height, 0.0f }, { .Seconds = 0.5f }).Talk(Str::ShowGreeting).MoveTo(lamp, { LampEnd, height, 0.0f }, { .Seconds = 0.5f });
        });
        Watch(wait, 1.5f);
        Check(wait, ReadSeconds, "The sequence waits for the talk", [talk, getLampX] { return IsNear(getLampX(), LampMiddle, 0.001f) && talk->Around.GetStep() == 2 && talk->Said.size() == 1; });

        Do(wait, LineSeconds, [talk] { talk->Running.NextLine(); });
        Watch(wait, HearSeconds);
        Do(wait, 0.0f, [talk] { talk->Running.NextLine(); });
        WaitFor(wait, MostSeconds, [talk] { return !talk->Around.IsRunning(); });
        Check(wait, ReadSeconds, "Then it goes on", [talk, getLampX] { return IsNear(getLampX(), LampEnd, 0.001f) && talk->Said.size() == 2 && !talk->Around.IsRunning(); });
    }
}
