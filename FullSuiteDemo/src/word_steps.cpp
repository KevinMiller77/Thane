#include <director.h>
#include <show_things.h>
#include <wares.h>

using namespace Thane;

namespace Demo {
    namespace Titles {
        constexpr char Words[] = "23. Words and tables";
    }

    Str( ShowWords );
    Str( ShowGate  );

    Str( ShowCoins );
    Str( ShowRings );

    Str( Hello     );
    Str( Coins     );
    Str( Number    );
    Str( Shop      );
    Str( Bell      );

    Str( en        );
    Str( de        );
    Str( pl        );

    static constexpr float ReadSeconds = 3.0f;
    static constexpr float HearSeconds = 0.1f;

    static Text GetCoinWords(float coins) {
        return TextID("Show.Coins", { { Str::Coins, coins } });
    }

    static Variables& GetFacts() {
        return Storage::Get(Lifetime::Playthrough).GetValues();
    }

    // The engine looks for changed files when the window is chosen again
    static void ComeBackToWindow() {
        WindowFocusEvent event;
        Application::Get()->OnEvent(event);
    }

    void Director::WriteWords() {
        OpenScene({ Titles::Words, "Words in several languages, a shop from a file, and facts that files and code share.", "scenes/Show/ShowWords.thicket" }, Str::ShowWords);
        WriteLanguages();
        WriteTables();
        WriteFacts();
    }

    void Director::WriteLanguages() {
        const Ref<int> changes = CreateRef<int>(0);
        const Ref<Listener> hears = CreateRef<Listener>();
        const Ref<std::string> before = CreateRef<std::string>();
        const auto useLanguage = [this](const Words& words, const char* code) {
            Do(words, 0.0f, [code] { Languages::Set(code); });
            Watch(words, HearSeconds);
        };

        const Words german = { Titles::Words, "The first words stand in the scene, by their name in a table. The game changes the language.", "Languages::Set( \"de\" );" };
        Do(german, 0.0f, [changes, hears, before] {
            *before = Languages::GetCurrent().Code;
            Languages::Set(Str::en);
            *hears = Events::Listen<LanguageChanged>([changes](const LanguageChanged&) { ++*changes; });

            SetWords(Str::Coins, GetCoinWords(2.0f));
            SetWords(Str::Number, TextID("Show.Number", { { Str::Number, 1234567.5 } }));
        });
        Check(german, ReadSeconds, "The words of the scene are English", [] { return GetWords(Str::Hello) == "Good morning!" && GetWords(Str::Number) == "1234567.50"; });
        useLanguage(german, Str::de);
        Check(german, ReadSeconds, "Then they are German, and it is told once", [changes] { return GetWords(Str::Hello) == "Guten Morgen!" && GetWords(Str::Coins) == "2 Münzen" && *changes == 1; });
        Check(german, ReadSeconds, "Numbers are written the German way", [] { return GetWords(Str::Number) == "1.234.567,50"; });

        const Words polish = { Titles::Words, "Polish has another word for 1, for 2 and for 5. 22 is like 2, and 1.5 is like none of them.", "TextID( \"Show.Coins\", { { \"Coins\", 5 } } );" };
        useLanguage(polish, Str::pl);
        Do(polish, 0.0f, [] { SetWords(Str::Coins, GetCoinWords(5.0f)); });
        Check(polish, ReadSeconds, "1, 2, 5, 22 and 1.5 have the right word", [] {
            const std::vector<std::pair<float, std::string>> wanted = { { 1.0f, "1 moneta" }, { 2.0f, "2 monety" }, { 5.0f, "5 monet" }, { 22.0f, "22 monety" }, { 1.5f, "1,5 monety" } };
            return std::ranges::all_of(wanted, [](const auto& one) { return GetCoinWords(one.first).Get() == one.second; });
        });
        Check(polish, ReadSeconds, "What is missing comes in the first language", [] { return TextID("Show.OnlyEnglish").Get() == "Only in English"; });
        Do(polish, 0.0f, [hears, before] {
            *hears = {};
            Languages::Set(*before);
        });
    }

    void Director::WriteTables() {
        const Ref<Ref<WaresFile>> file = CreateRef<Ref<WaresFile>>();
        const auto write = [this, file](const Words& words, const std::function<std::string(const std::string&)>& change) {
            Do(words, 0.0f, [file, change] {
                (*file)->Write(change((*file)->GetOriginal()));
                ComeBackToWindow();
            });
            Watch(words, HearSeconds);
            Do(words, 0.0f, [] { SetWords(Str::Shop, DescribeWares()); });
        };

        const Words rows = { Titles::Words, "A shop from a table. The lamp names another row: the oil that comes with it.", "ware.ComesWith->Name" };
        Do(rows, 0.0f, [file] {
            *file = CreateRef<WaresFile>();
            SetWords(Str::Shop, DescribeWares());
        });
        Check(rows, ReadSeconds, "A row finds the row that it names", [] {
            const Ware& lamp = Tables::Get<Ware>("Lamp");
            return Tables::GetAll<Ware>().size() == 4 && lamp.Price == 30 && lamp.ComesWith->Name.Get() == "Bottle of oil" && lamp.ComesWith->Price == 5 && !Tables::Exists<Ware>("Hat");
        });

        const Words changed = { Titles::Words, "Somebody changes the file in an editor, and comes back to the game. The lamp is dearer, and there is a hat.", "Lamp: { Name: Lamp, Price: 31, ComesWith: Oil }" };
        write(changed, [](const std::string& text) { return Replace(text, "Price: 30", "Price: 31") + "    Hat: { Name: Hat, Price: 7, ComesWith: Rope }\n"; });
        Check(changed, ReadSeconds, "The game has the new rows at once", [] { return Tables::Get<Ware>("Lamp").Price == 31 && Tables::Exists<Ware>("Hat") && Tables::Get<Ware>("Hat").ComesWith->Price == 12; });

        const Words broken = { Titles::Words, "Now they save it in the middle of a word, and it can't be read.", "" };
        write(broken, [](const std::string& text) { return text.substr(0, text.size() * 3 / 4) + " ["; });
        Check(broken, ReadSeconds, "A broken file changes nothing", [] { return Tables::Get<Ware>("Lamp").Price == 31 && Tables::GetAll<Ware>().size() == 5; });

        const Words back = { Titles::Words, "The file is as it was.", "" };
        write(back, [](const std::string& text) { return text; });
        Check(back, ReadSeconds, "Put right, it counts again", [] { return Tables::Get<Ware>("Lamp").Price == 30 && Tables::GetAll<Ware>().size() == 4; });
        Do(back, 0.0f, [file] { file->reset(); });
    }

    void Director::WriteFacts() {
        const Ref<std::vector<std::string>> heard = CreateRef<std::vector<std::string>>();
        const Ref<std::vector<Listener>> hears = CreateRef<std::vector<Listener>>();
        const auto askGate = [this](const Words& words) {
            Do(words, 0.0f, [] { Scenes::GetCurrent()->StartDialogue(Str::ShowGate); });
            Watch(words, HearSeconds);
        };
        const Ref<std::optional<StorageSnapshot>> snapshot = CreateRef<std::optional<StorageSnapshot>>();

        const Words gate = { Titles::Words, "A talk asks for a fact of the game: how often did the bell ring? Not yet, so the gate stays closed.", "If: { ShowRings: \">= 2\" }" };
        Do(gate, 0.0f, [heard, hears] {
            hears->push_back(Events::Listen<VariableChanged>([heard](const VariableChanged& changed) { heard->push_back(changed.Name); }));
            hears->push_back(Events::Listen<DialogueSaid>([](const DialogueSaid& said) {
                SetWords(Str::Bell, said.Line.Words.Get());
                said.Talk.Stop();
            }));
        });
        askGate(gate);
        Check(gate, ReadSeconds, "A fact that was never set has its default", [] { return !GetFacts().Has(Str::ShowRings) && GetWords(Str::Bell) == "Ring twice, please."; });

        const Words rings = { Titles::Words, "The code rings twice. Whoever listens hears each change, and the gate opens.", "values.Set( \"ShowRings\", 2 );" };
        Do(rings, 0.0f, [] {
            GetFacts().Set(Str::ShowRings, 1);
            GetFacts().Set(Str::ShowRings, 2);
            GetFacts().Set(Str::ShowRings, 2);
        });
        Watch(rings, HearSeconds);
        askGate(rings);
        Check(rings, ReadSeconds, "Two changes are heard, the same again isn't", [heard] { return *heard == std::vector<std::string> { Str::ShowRings, Str::ShowRings }; });
        Check(rings, ReadSeconds, "The condition in the file sees it", [] { return GetWords(Str::Bell) == "The gate is open."; });

        const Words again = { Titles::Words, "The game takes a snapshot, changes two facts, and goes back to it. As for a try that failed.", "Storage::Restore( snapshot );" };
        Do(again, 0.0f, [heard, snapshot] {
            *snapshot = Storage::TakeSnapshot(Lifetime::Playthrough);
            GetFacts().Set(Str::ShowRings, 9);
            GetFacts().Set(Str::ShowCoins, 500);
            heard->clear();
        });
        Watch(again, 1.0f);
        Do(again, 0.0f, [snapshot] { Storage::Restore(**snapshot); });
        Watch(again, HearSeconds);
        Check(again, ReadSeconds, "The snapshot brings both back, and tells it", [heard] {
            std::ranges::sort(*heard);
            return GetFacts().Get(Str::ShowRings, 0) == 2 && !GetFacts().Has(Str::ShowCoins) && *heard == std::vector<std::string> { Str::ShowCoins, Str::ShowRings };
        });
        Do(again, 0.0f, [hears] { hears->clear(); });
    }
}
