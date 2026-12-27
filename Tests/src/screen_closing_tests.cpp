#include <doctest/doctest.h>

#include <functional>
#include <limits>
#include <string>
#include <vector>

#include <Thane.h>

#include "clock_widget.h"
#include "error_log.h"

#ifdef THN_PLATFORM_MACOS
#include "drawn_picture.h"
#endif

using namespace Thane;

namespace {
    using Names = std::vector<std::string>;

    struct Closing {
        Closing() { RunFrame(0.0f); }

        void RunFrame(float seconds, bool standsStill = false) {
            List.Update(seconds, seconds, standsStill);
            List.LayOut({ 1920.0f, 1080.0f });
        }

        Screen& AddPage(const std::string& name) {
            Screen& page = List.Add(name);
            page.Closing = { .Seconds = 1.0f, .Offset = { 0.0f, -100.0f }, .Opacity = 0.0f };

            return page;
        }

        Names GetClosing() {
            Names names;
            for (const ClosingScreen& screen : List.GetClosing().Get())
                names.push_back(screen.Name);

            return names;
        }

        ScreenList List;
        Screen& Map = AddPage("Map");
    };

    struct Eager : Widget {
        std::function<void()> WhenDrawn;

    protected:
        void OnDraw(const AABB2D& box) override { WhenDrawn(); }
    };
}

TEST_SUITE("Closing of a screen") {
    TEST_CASE("The screen goes at once with its widgets, and only a picture stays until the motion is done") {
        Closing ui;
        int deleted = 0;
        ui.Map.Add<Clock>().Deleted = &deleted;
        ui.RunFrame(0.0f);

        ui.Map.Close();
        CHECK(ui.List.GetFromBack().empty());
        CHECK(ui.GetClosing() == Names { "Map" });
        ui.RunFrame(0.5f);
        CHECK(deleted == 1);
        CHECK(ui.GetClosing() == Names { "Map" });
        ui.RunFrame(0.5f);
        CHECK(ui.GetClosing().empty());
    }

    TEST_CASE("Closed twice, it goes on as if it was closed once") {
        Closing ui;
        const Ref<Screen> map = ui.List.GetFromBack()[0];
        map->Close();
        ui.RunFrame(0.5f);
        map->Close();
        CHECK(ui.GetClosing().size() == 1);
        ui.RunFrame(0.5f);
        CHECK(ui.GetClosing().empty());
    }

    TEST_CASE("It takes no press, and the screen below does") {
        Closing ui;
        Button& below = ui.List.Add("Below").Add<Button>();
        Button& above = ui.AddPage("Above").Add<Button>();
        below.Width = below.Height = above.Width = above.Height = 100.0f;
        int belowClicks = 0, aboveClicks = 0;
        below.OnClick = [&] { belowClicks++; };
        above.OnClick = [&] { aboveClicks++; };
        ui.RunFrame(0.0f);

        ui.List.GetFromFront()[0]->Close();
        ui.List.MoveMouse(Vec2f(10.0f, 10.0f), false, MouseHeldBy {});
        CHECK(ui.List.PressMouse(MouseCode::ButtonLeft));
        ui.List.ReleaseMouse(MouseCode::ButtonLeft);
        CHECK(belowClicks == 1);
        CHECK(aboveClicks == 0);
    }

    TEST_CASE("Closed while it opens, it goes back from where it is") {
        Closing ui;
        Screen& shop = ui.AddPage("Shop");
        shop.Opening = shop.Closing;
        ui.RunFrame(0.0f);
        ui.RunFrame(0.25f);
        shop.Close();
        REQUIRE(ui.List.GetClosing().Get().size() == 1);
        CHECK(ui.List.GetClosing().Get()[0].Drawn.Offset == Vec2f(0.0f, -75.0f));
        CHECK(ui.List.GetClosing().Get()[0].Drawn.Opacity == 0.25f);
    }

    TEST_CASE("Opened again, the old picture goes, but not those of other screens") {
        Closing ui;
        ui.AddPage("Shop");
        ui.AddPage("");
        ui.RunFrame(0.0f);
        ui.List.CloseAll();
        CHECK(ui.GetClosing() == Names { "Map", "Shop", "" });

        ui.AddPage("Map");
        ui.AddPage("");
        CHECK(ui.GetClosing() == Names { "Shop", "" });
    }

    TEST_CASE("In a pause the picture stands still, and with UsesAppTime it goes on") {
        Closing ui;
        SUBCASE("Of the scene") { ui.Map.UsesAppTime = false; }
        SUBCASE("Of the app") { ui.Map.UsesAppTime = true; }

        const bool usesAppTime = ui.Map.UsesAppTime;
        ui.Map.Close();
        ui.RunFrame(2.0f, true);
        CHECK(ui.GetClosing().size() == (usesAppTime ? 0 : 1));
    }

    TEST_CASE("Without a motion, never laid out, not shown or when the whole list goes, nothing stays") {
        Closing ui;
        SUBCASE("Without a motion") {
            ui.Map.Closing = {};
            ui.Map.Close();
        }
        SUBCASE("Never laid out") {
            ui.AddPage("New").Close();
        }
        SUBCASE("Not shown") {
            ui.Map.IsShown = false;
            ui.RunFrame(0.0f);
            ui.Map.Close();
        }
        SUBCASE("The whole list") {
            ui.AddPage("Shop");
            ui.RunFrame(0.0f);
            ui.Map.Close();
            ui.List.Clear();
        }

        CHECK(ui.GetClosing().empty());
    }

    TEST_CASE("A time that is none is an error, and the screen goes at once") {
        for (float seconds : { -1.0f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() }) {
            CAPTURE(seconds);
            Closing ui;
            ErrorLog log;
            ui.Map.Closing.Seconds = seconds;
            ui.Map.Close();
            CHECK(ui.GetClosing().empty());
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find("Closing of Map takes") != std::string::npos);
        }
    }

#ifdef THN_PLATFORM_MACOS
    TEST_CASE("The picture moves and fades from where it was, and draws no widget again") {
        if (!DrawnPicture::CanDraw())
            return;

        ScreenList list;
        Screen& map = list.Add("Map");
        map.Closing = { .Seconds = 1.0f, .Offset = { 8.0f, 0.0f }, .Opacity = 0.0f };
        int draws = 0;
        Eager& box = map.Add<Eager>();
        box.Place = Place::BottomLeft;
        box.Width = box.Height = 8.0f;
        box.Back.Color = Vec4f(1.0f);
        box.WhenDrawn = [&] { draws++; };

        std::vector<float> wanted;
        SUBCASE("From its place") { wanted = { 0.0f, 0.5f, 0.5f, 0.0f }; }
        SUBCASE("While it opens") {
            map.Opening = { .Seconds = 1.0f, .Offset = { -8.0f, 0.0f }, .Opacity = 0.0f };
            wanted = { 0.0f, 0.25f, 0.25f, 0.0f };
        }

        for (float seconds : { 0.0f, 0.5f }) {
            map.Update(seconds);
            map.LayOut({ 16.0f, 8.0f });
        }
        DrawnPicture before(16, 8, [&] { map.Draw(1.0f); });
        map.Close();
        REQUIRE(list.GetClosing().Get().size() == 1);
        list.GetClosing().Update(0.5f, 0.5f, false);

        DrawnPicture halfway(16, 8, [&] { list.GetClosing().Get()[0].Draw(1.0f); });
        CHECK(draws == 1);
        const int places[] = { 1, 6, 9, 14 };
        for (size_t i = 0; i < wanted.size(); i++) {
            CAPTURE(places[i]);
            CHECK(halfway.GetColor(places[i], 4).X == doctest::Approx(wanted[i]).epsilon(0.02f));
        }
    }

    TEST_CASE("Set only when it closes, there is no picture, and that is an error") {
        if (!DrawnPicture::CanDraw())
            return;

        ErrorLog log;
        ScreenList list;
        Screen& map = list.Add("Map");
        list.Update(0.0f, 0.0f, false);
        list.LayOut({ 1920.0f, 1080.0f });
        DrawnPicture picture(8, 8, [&] { map.Draw(1.0f); });
        map.Closing.Seconds = 1.0f;
        map.Close();
        CHECK(list.GetClosing().Get().empty());
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Closing of Map was set after") != std::string::npos);
    }

    TEST_CASE("Closed while it is laid out but not drawn, as below a state that hides it, nothing of it shows up") {
        if (!DrawnPicture::CanDraw())
            return;

        ErrorLog log;
        Closing ui;
        SUBCASE("With a motion from the start") { ui.Map.Closing.Seconds = 1.0f; }
        SUBCASE("With one it gets while it is hidden") { ui.Map.Closing.Seconds = 0.0f; }

        DrawnPicture seen(8, 8, [&] { ui.List.DrawFromBack(); });
        ui.RunFrame(0.0f);
        ui.Map.Closing.Seconds = 1.0f;
        ui.Map.Close();
        CHECK(ui.GetClosing().empty());
        CHECK(log.Errors.empty());
    }

    TEST_CASE("The picture lies between the screens it was between") {
        if (!DrawnPicture::CanDraw())
            return;

        const Vec4f red = { 1.0f, 0.0f, 0.0f, 1.0f }, green = { 0.0f, 1.0f, 0.0f, 1.0f }, blue = { 0.0f, 0.0f, 1.0f, 1.0f };
        ScreenList list;
        const auto add = [&](const std::string& name, int layer, const Vec4f& color) -> Screen& {
            Screen& screen = list.Add(name);
            screen.Layer = layer;
            screen.Back.Color = color;
            return screen;
        };

        SUBCASE("By their order") {
            add("Low", 0, red);
            add("Gone", 0, green).Closing.Seconds = 1.0f;
            add("High", 0, blue).Offset = { 8.0f, 0.0f };
        }
        SUBCASE("By their layers") {
            add("High", 2, blue).Offset = { 8.0f, 0.0f };
            add("Gone", 1, green).Closing.Seconds = 1.0f;
            add("Low", 0, red);
        }

        list.Update(0.0f, 0.0f, false);
        list.LayOut({ 1920.0f, 1080.0f });
        DrawnPicture before(16, 8, [&] { list.DrawFromBack(); });
        list.GetFromBack()[1]->Close();
        REQUIRE(list.GetClosing().Get().size() == 1);

        DrawnPicture after(16, 8, [&] { list.DrawFromBack(); });
        CHECK(after.GetColor(2, 4) == green);
        CHECK(after.GetColor(13, 4) == blue);
    }
#endif
}
