#include <try_it/real_menu.h>

#include <sounds.h>
#include <try_it/controls.h>
#include <try_it/opened_menu.h>
#include <try_it/try_it.h>

using namespace Thane;

namespace Demo {
    static constexpr float MenuWidth = 760.0f;

    static const ScreenMotion Softly = { .Seconds = 0.2f, .Ease = Ease::OutCubic, .Offset = { 0.0f, -40.0f }, .Opacity = 0.0f };

    struct GameSaves {
        std::vector<std::string> Names = { "Harbour, day 12", "Lighthouse, day 9", "Boiler room, day 7", "Workshop, day 4", "Cave, day 3", "Workshop, day 2", "Pier, day 1" };
    };

    static void OpenSoftly(const std::string& name, const std::function<void(OpenedMenu&, Column&)>& fill) {
        OpenedMenu::Open(name, [fill](OpenedMenu& opened, Column& menu) {
            opened.GetScreen().Opening = opened.GetScreen().Closing = Softly;
            opened.CloseOnBack();
            fill(opened, menu);
        });
    }

    static void Ask(const std::string& question, const std::function<void()>& onYes) {
        OpenSoftly(question, [onYes](OpenedMenu& opened, Column& menu) {
            AddButton(menu, "Yes", [&opened, onYes] {
                opened.Close();
                onYes();
            }).Width = ButtonWidth;

            Button& no = AddButton(menu, "No", [&opened] { opened.Close(); });
            no.Width = ButtonWidth;
            no.StartsFocused = true;
        });
    }

    static void AddVolume(Widget& parent, const std::string& name, Volume kind) {
        Slider& slider = AddSlider(parent, name);
        slider.Width = Size::Fill();
        slider.Value = [kind] { return GetVolume(kind); };
        slider.OnChange = [kind](float value) { SetVolume(kind, value); };
        slider.OnRelease = [] { PlaySound(Str::ShowClick); };
    }

    static void AddScale(Widget& parent, const std::string& name, float UISettings::* scale) {
        Slider& slider = AddSlider(parent, name);
        slider.Width = Size::Fill();
        slider.Min = 0.7f;
        slider.Max = 1.3f;
        slider.Step = 0.1f;
        slider.KeyStep = 0.1f;
        slider.Value = [scale] { return UISettings::GetCurrent().*scale; };
        slider.OnChange = [scale](float value) {
            UISettings settings = UISettings::GetCurrent();
            settings.*scale = value;
            UISettings::Use(settings);
        };
    }

    static void OpenOptions() {
        OpenSoftly("Options", [](OpenedMenu& opened, Column& menu) {
            menu.Width = MenuWidth;
            Choice& tabs = AddChoice(menu, "", { "Sound", "Picture" });
            tabs.AsTabs = true;

            Column& sound = menu.Add<Column>();
            sound.IsShown = [&tabs] { return tabs.GetChosen() == 0; };
            sound.Width = Size::Fill();
            sound.Gap = UsualGap;
            AddVolume(sound, "All", Volume::Master);
            AddVolume(sound, "Music", Volume::Music);
            AddVolume(sound, "Effects", Volume::Effects);

            Column& picture = menu.Add<Column>();
            picture.IsShown = [&tabs] { return tabs.GetChosen() == 1; };
            picture.Width = Size::Fill();
            picture.Gap = UsualGap;
            AddScale(picture, "Size of the menus", &UISettings::Scale);
            AddScale(picture, "Size of the text", &UISettings::TextScale);

            Toggle& fullscreen = picture.Add<Toggle>("Fullscreen");
            fullscreen.Value = [] { return !Application::Get()->GetWindow()->IsWindowed(); };
            fullscreen.OnChange = [](bool isOn) { Application::Get()->GetWindow()->ToggleFullscreen(); };

            menu.Add<Button>("Back").OnClick = [&opened] { opened.Close(); };
        });
    }

    static void OpenSaves(const Ref<GameSaves>& saves) {
        OpenSoftly("Load a game", [saves](OpenedMenu& opened, Column& menu) {
            menu.Width = MenuWidth;
            AddWords(menu, "These are only for this page. Your real saves stay as they are.", WordSize, WordColor);

            const Ref<size_t> chosen = CreateRef<size_t>(0);
            List& list = menu.Add<List>();
            list.Width = Size::Fill();
            list.Height = 300.0f;
            list.Gap = 4.0f;
            list.Back.Color = BoxColor;
            list.Count = [saves] { return saves->Names.size(); };
            list.ShowItem = [saves](Row& row, size_t index) { AddWords(row, saves->Names[index], WordSize, WordColor); };
            list.OnFocus = [chosen](size_t index) { *chosen = index; };
            list.OnChoose = [saves, &list](size_t index) {
                const std::string name = saves->Names[index];
                OpenSoftly(name, [saves, name, &list](OpenedMenu& picked, Column& choices) {
                    AddButton(choices, "Load", [&picked, name] {
                        TryIt::Saw(name + " is loaded");
                        picked.Close();
                    }).Width = ButtonWidth;
                    AddButton(choices, "Delete", [&picked, saves, name, &list] {
                        Ask("Delete " + name + "?", [&picked, saves, name, &list] {
                            std::erase(saves->Names, name);
                            list.Refresh();
                            picked.Close();
                        });
                    }).Width = ButtonWidth;
                });
            };

            menu.Add<Button>("Back").OnClick = [&opened] { opened.Close(); };
        });
    }

    void BuildRealMenu(StationPage& page, Panel& area) {
        const UISettings before = UISettings::GetCurrent();
        page.OnLeave = [before] { UISettings::Use(before); };

        const Ref<GameSaves> saves = CreateRef<GameSaves>();
        Column& column = AddMiddleColumn(area);
        column.GoesAround = true;
        AddWords(column, "THE LIGHTHOUSE", 72.0f, WordColor);
        AddButton(column, "New game", [saves] {
            Ask("Begin a new game?", [saves] {
                saves->Names.insert(saves->Names.begin(), "Harbour, day 1");
                TryIt::Saw("A new game begins");
            });
        }).Width = ButtonWidth;

        Button& load = AddButton(column, "Load a game", [saves] { OpenSaves(saves); });
        load.Width = ButtonWidth;
        load.IsEnabled = [saves] { return !saves->Names.empty(); };

        AddButton(column, "Options", OpenOptions).Width = ButtonWidth;
        AddButton(column, "Quit", [] { Ask("Leave the game?", [] { TryIt::Saw("The game would end"); }); }).Width = ButtonWidth;
    }
}
