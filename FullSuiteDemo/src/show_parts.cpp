#include <show_parts.h>

#include <director.h>
#include <pause_menu.h>

using namespace Thane;

namespace Demo {
    Str( Saves    );
    Str( Moving   );
    Str( Figures  );
    Str( Pictures );
    Str( Time     );
    Str( Motion   );
    Str( Menus    );
    Str( Talks    );
    Str( Words    );
    Str( Input    );
    Str( Sounds   );
    Str( Rooms    );
    Str( Made     );
    Str( Together );

    static const Vec4f Yellow = { 1.0f, 0.85f, 0.35f, 1.0f };
    static const Vec4f PanelColor = { 0.03f, 0.04f, 0.07f, 0.97f };

    const std::vector<ShowPart>& GetShowParts() {
        static const std::vector<ShowPart> s_Parts = {
            { Str::Saves, "1 to 15. What is kept, saved and loaded", &Director::WriteSaves },
            { Str::Moving, "16. Moving things", &Director::WriteMoving },
            { Str::Figures, "17. Figures", &Director::WriteFigures },
            { Str::Pictures, "18. The camera and pictures", &Director::WritePictures },
            { Str::Time, "19. Time", &Director::WriteTime },
            { Str::Motion, "20. Motion", &Director::WriteMotion },
            { Str::Menus, "21. Menus", &Director::WriteMenus },
            { Str::Talks, "22. Talks", &Director::WriteTalks },
            { Str::Words, "23. Words and tables", &Director::WriteWords },
            { Str::Input, "24. Input", &Director::WriteInput },
            { Str::Sounds, "25. Sound", &Director::WriteSounds },
            { Str::Rooms, "26. Rooms", &Director::WriteRooms },
            { Str::Made, "27. Made in code", &Director::WriteMade },
            { Str::Together, "28. All at once", &Director::WriteTogether }
        };

        return s_Parts;
    }

    PartsMenu::PartsMenu() : AppState("PartsMenu") {
        PausesBelow = true;
    }

    static void Choose(const std::string& part) {
        AppStates::Use({});
        Events::Send(PartChosen { part });
    }

    void PartsMenu::OnAttach() {
        Screen& screen = AddScreen("Parts");
        screen.OnBack = [this] { Close(); };

        Column& page = screen.Add<Column>();
        page.Place = Place::Center;
        page.Padding = Vec2f(48.0f, 36.0f);
        page.Gap = 12.0f;
        page.Back.Color = PanelColor;

        Thane::Label& title = page.Add<Thane::Label>("Start one part");
        title.Size = 44.0f;
        title.Color = Yellow;

        const auto addButton = [&page](const std::string& words) -> Button& {
            Button& button = page.Add<Button>(words);
            button.Width = 900.0f;
            return button;
        };
        Button& all = addButton("All of it, from the start");
        all.StartsFocused = true;
        all.OnClick = [] { Choose(""); };
        for (const ShowPart& part : GetShowParts())
            addButton(part.Title).OnClick = [name = part.Name] { Choose(name); };
        addButton("Back").OnClick = [this] { Close(); };
    }
}
