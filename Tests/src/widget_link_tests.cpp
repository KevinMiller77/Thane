#include <doctest/doctest.h>

#include <Thane.h>
#include <UI/WidgetLink.h>

#include "clicked_page.h"

using namespace Thane;

TEST_SUITE("A link to a widget") {
    TEST_CASE("It is empty as soon as its widget has left the screen") {
        ClickedPage page;
        Panel& part = page.Window.Add<Panel>();
        Button& button = part.Add<Button>();
        const WidgetLink link(&button), another(&button), other(&part);
        CHECK(link.Get() == &button);

        SUBCASE("Removed") { button.Remove(); }
        SUBCASE("Together with what is around it") {
            part.Remove();
            CHECK_FALSE(other);
        }
        SUBCASE("The screen has closed") { page.Window.Close(); }
        CHECK_FALSE(link);
        CHECK_FALSE(another);
        page.RunFrame();
        CHECK_FALSE(link);
    }

    TEST_CASE("It may outlive the whole screen, and there is none to a widget without a screen") {
        WidgetLink link;
        CHECK_FALSE(link);
        {
            Screen screen;
            link = &screen.Add<Button>();
            CHECK(link);
        }
        CHECK_FALSE(link);

        ClickedPage page;
        Button& button = page.Window.Add<Button>();
        button.Remove();
        CHECK_FALSE(WidgetLink(&button));
    }
}
