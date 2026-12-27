#include <try_it/stations.h>

#include <array>

#include <try_it/controls.h>
#include <try_it/station_page.h>
#include <try_it/try_it.h>

using namespace Thane;

namespace Demo {
    Str( Count );

    static const std::vector<TryDevice> KeysAndMouse = { TryDevice::Keys, TryDevice::Mouse };

    static void BuildTypewriter(StationPage& page, Panel& area) {
        static const std::array<std::string, 6> Lines = {
            "The lighthouse keeper looked up from the logbook and listened. There it was again, somewhere below the stairs.",
            "Wait.[wait=0.8] Did you hear that?[wait=0.8] It came from [color=#FFD959]the old boiler room[/color].",
            "[speed=0.3]Slowly now, one step after the other[/speed], and then [speed=3]run as fast as you can to the other side of the harbour![/speed]",
            "Zoë drank a café crème in Łódź, and Ångström wrote Ελλάδα and Москва on the wall.",
            "Press {UIAccept} to go on. [color=#8CF28C]Green words that are long enough to go on in the next line, so that the tag spans two of them,[/color] and white ones.",
            "Ok."
        };
        static constexpr std::array<float, 4> Speeds = { 40.0f, 10.0f, 200.0f, 0.0f };

        const Ref<size_t> line = CreateRef<size_t>(0);
        const Ref<int> done = CreateRef<int>(0);

        Column& column = AddMiddleColumn(area);
        Panel& box = column.Add<Panel>();
        box.Width = 900.0f;
        box.Height = 220.0f;
        box.Padding = Vec2f(28.0f, 22.0f);
        box.Back.Color = BoxColor;

        Label& words = AddWords(box, [line] { return Text(Lines[*line]); }, 32.0f, WordColor);
        words.Width = Size::Fill();
        words.Typewriter = { .LettersPerSecond = Speeds.front() };
        words.OnTyped = [done] { TryIt::Saw("All letters are there, " + std::to_string(++*done)); };

        Row& row = AddControlRow(column);
        AddButton(row, "Next line", [line] { *line = (*line + 1) % Lines.size(); });
        AddButton(row, "Say it again", [&words] { words.TypeAgain(); });
        AddButton(row, "Show all", [&words] { words.ShowAll(); });

        Choice& speed = AddChoice(column, "Letters a second", { "40", "10", "200", "All at once" });
        speed.OnChange = [&words](size_t option) { words.Typewriter.LettersPerSecond = Speeds[option]; };
        AddWords(column, [&words, done] { return Text(std::string(words.IsTyping() ? "Typing" : "Done") + ", finished " + std::to_string(*done) + " times"); }, WordSize, WordColor);
    }

    static void BuildLiveValues(StationPage& page, Panel& area) {
        static constexpr float Seconds = 0.05f;
        static constexpr int Whole = 200;

        const Ref<int> count = CreateRef<int>(0);
        const Ref<bool> isCounting = CreateRef<bool>(true);
        page.Every(Seconds, [count, isCounting] { *count += *isCounting ? 1 : 0; });

        Column& column = AddMiddleColumn(area);
        Label& typed = AddWords(column, [count] { return Text("You have caught {Count} fish since this morning.", { { Str::Count, *count } }); }, 36.0f, WordColor);
        typed.Typewriter = { .LettersPerSecond = 15.0f };
        typed.OnTyped = [] { TryIt::Saw("The line with the number is typed"); };

        AddWords(column, [count] { return Text(std::to_string(*count) + " of a new text each time"); }, 36.0f, WordColor);

        Bar& bar = column.Add<Bar>([count] { return (float)(*count % Whole) / Whole; });
        bar.Width = 700.0f;
        bar.Height = 30.0f;

        Slider& slider = AddSlider(column, "Follows the bar, unless you hold it");
        slider.Value = [count] { return (float)(*count % Whole) / Whole; };

        Row& row = AddControlRow(column);
        AddButton(row, "Stop or go on", [isCounting] { *isCounting = !*isCounting; });
        AddButton(row, "From 0", [count] { *count = 0; });
        AddButton(row, "Type it again", [&typed] { typed.TypeAgain(); });
    }

    static void UseTextScale(float scale) {
        UISettings settings = UISettings::GetCurrent();
        settings.TextScale = scale;
        UISettings::Use(settings);
    }

    static void BuildNarrowBoxes(StationPage& page, Panel& area) {
        static constexpr float Narrowest = 60.0f;
        static constexpr float Widest = 460.0f;

        const float scaleBefore = UISettings::GetCurrent().TextScale;
        page.OnLeave = [scaleBefore] { UseTextScale(scaleBefore); };

        Column& column = AddMiddleColumn(area);
        Slider& width = AddSlider(column, "Width of the boxes");
        width.Min = Narrowest;
        width.Max = Widest;
        width.Value = 260.0f;

        Slider& scale = AddSlider(column, "Scale of all text");
        scale.Min = 0.5f;
        scale.Max = 2.0f;
        scale.Value = scaleBefore;
        scale.OnChange = [](float value) { UseTextScale(value); };

        Row& row = column.Add<Row>();
        row.Gap = 30.0f;
        for (const auto& [name, overflow] : { std::pair { "Grows", TextOverflow::Grow }, std::pair { "Gets dots", TextOverflow::Dots }, std::pair { "Shrinks", TextOverflow::Shrink } }) {
            Column& box = row.Add<Column>();
            box.Width = Widest;
            box.Gap = UsualGap;
            AddWords(box, name, WordSize, WordColor);

            Label& words = AddWords(box, "Donaudampfschifffahrtsgesellschaft and a few short words after it, so that there are several lines.", 30.0f, WordColor);
            words.Back.Color = BoxColor;
            words.Overflow = overflow;
            words.MaxLines = overflow == TextOverflow::Grow ? 0 : 4;
            page.Every(1.0f / 30.0f, [&words, &width] { words.Width = width.Value.Get(); });
        }
    }

    StationPart MakeLetterStations() {
        return { "4. Letters", {
            { "Typewriter", "Lines typed letter by letter",
              "Go through all lines. Say one again, show all of it early, and go on in the middle. Change the speed meanwhile, also to all at once.",
              "No word jumps to the next line while it is typed. No tag can be read. Each line that you let finish, or show at once, counts one.",
              KeysAndMouse, BuildTypewriter },
            { "LiveValues", "A number that counts up, live values",
              "Watch the line with the fish. Then hold the slider while it moves, and let go.",
              "The line is typed once and only its number goes on. While you hold the slider it is yours, and then it follows again.",
              KeysAndMouse, BuildLiveValues },
            { "NarrowBoxes", "Long words, narrow boxes, other scales",
              "Make the boxes narrow and wide, and the text little and large.",
              "Only the first box may get higher than four lines. With dots or shrinking nothing sticks out of the box, and no line is cut in half.",
              KeysAndMouse, BuildNarrowBoxes }
        } };
    }
}
