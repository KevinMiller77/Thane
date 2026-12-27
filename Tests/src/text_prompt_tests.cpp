#include <doctest/doctest.h>

#include <cmath>

#include <Actions/Actions.h>
#include <Asset/AssetTypes.h>
#include <Graphics/TextLayout.h>

#include "error_log.h"
#include "placed_words.h"
#include "test_keys.h"

using namespace Thane;

namespace {
    struct Sign {
        Ref<Font> Letters = CreateRef<Font>();
        TextParams Params;

        Sign() {
            AssetTypes::RegisterEngineTypes();
            Params.RichText = true;

            Ref<ActionSet> world = CreateRef<ActionSet>();
            world->Add({ "Interact", { KeyCode::E, GamepadCode::South } });
            world->Add({ "Move", ActionKind::Axis2D, { TestKeys::WASD } });
            world->Add({ "Dance" });

            Actions::Reset();
            Actions::Push(world);
            Actions::Update(0.0f);
        }

        ~Sign() { Actions::Reset(); }

        std::vector<PlacedPrompt> Place(const std::string& text) const { return LayoutText(text, *Letters, Params).Prompts; }

        std::string GetWords(const std::string& text) const { return GetPlacedWords(LayoutText(text, *Letters, Params), *Letters); }
    };
}

TEST_SUITE("Prompts in text") {
    TEST_CASE("An action or an input in braces becomes its picture") {
        Sign sign;
        std::vector<PlacedPrompt> prompts = sign.Place("Press {Interact} or {Pad.South} to read");
        REQUIRE(prompts.size() == 2);
        CHECK(prompts[0].Input == KeyCode::E);
        CHECK(prompts[1].Input == GamepadCode::South);
    }

    TEST_CASE("An action with four keys shows all of them, side by side") {
        Sign sign;
        std::vector<PlacedPrompt> prompts = sign.Place("{Move}");
        REQUIRE(prompts.size() == 4);
        CHECK(prompts[1].Input == KeyCode::A);
        CHECK(prompts[3].Center.X - prompts[0].Center.X == doctest::Approx(3.0f));
    }

    TEST_CASE("A picture is as high as the line, and stands in its middle") {
        Sign sign;
        sign.Params.Size = 20.0f;
        PlacedPrompt prompt = sign.Place("{Key.E}").at(0);
        CHECK(prompt.Size == Vec2f(20.0f, 20.0f));
        CHECK(prompt.Center == Vec2f(10.0f, 10.0f));

        sign.Params.PromptSize = 1.5f;
        prompt = sign.Place("{Key.E}").at(0);
        CHECK(prompt.Size == Vec2f(30.0f, 30.0f));
        CHECK(prompt.Center == Vec2f(15.0f, 10.0f));
    }

    TEST_CASE("A wide key takes more room, and is as high as the others") {
        Sign sign;
        std::vector<PlacedPrompt> prompts = sign.Place("{Key.Space}{Key.E}");
        REQUIRE(prompts.size() == 2);
        CHECK(prompts[0].Size == Vec2f(2.0f, 1.0f));
        CHECK(prompts[0].Center.X == 1.0f);
        CHECK(prompts[1].Center.X == 2.5f);
    }

    TEST_CASE("A picture wraps like a word, and counts when a line is centered") {
        Sign sign;
        sign.Params.MaxWidth = 2.5f;
        sign.Params.Align = TextAlign::Center;

        std::vector<PlacedPrompt> prompts = sign.Place("{Key.E} {Key.Q} {Key.F}");
        REQUIRE(prompts.size() == 3);
        CHECK(prompts[0].Center.X == doctest::Approx(0.75f));
        CHECK(prompts[1].Center.Y == prompts[0].Center.Y);
        CHECK(prompts[2].Center.X == doctest::Approx(1.25f));
        CHECK(prompts[2].Center.Y < prompts[0].Center.Y);
    }

    TEST_CASE("A picture has the color of the text around it") {
        Sign sign;
        sign.Params.Color = { 1.0f, 1.0f, 1.0f, 0.5f };
        std::vector<PlacedPrompt> prompts = sign.Place("{Key.E}[color=#ff0000]{Key.E}[/color]");
        REQUIRE(prompts.size() == 2);
        CHECK(prompts[0].Color.W == 0.5f);
        CHECK(prompts[1].Color.X == 1.0f);
        CHECK(prompts[1].Color.Y == 0.0f);
    }

    TEST_CASE("Braces stay braces when they are doubled, never closed, or not in rich text") {
        Sign sign;
        ErrorLog log;
        CHECK(sign.GetWords("{{Interact}") == "{Interact}");
        CHECK(sign.GetWords("{Interact") == "{Interact");
        CHECK(sign.Place("{ {Interact} }").size() == 1);
        CHECK(log.Errors.empty());

        sign.Params.RichText = false;
        CHECK(sign.GetWords("{Interact}") == "{Interact}");

        Actions::Update(0.0f);
        CHECK(log.Errors.empty());
    }

    TEST_CASE("Without a picture there is text, and a wrong name is reported once") {
        Sign sign;
        ErrorLog log;
        CHECK(sign.GetWords("{Key.F13}, {Dance}") == "F13, Dance");
        CHECK(log.Errors.empty());

        for (int frame = 0; frame < 2; frame++) {
            CHECK(sign.GetWords("{Intract} {Kye.E}") == "{Intract} {Kye.E}");
            Actions::Update(0.0f);
        }

        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("{Interact}") != std::string::npos);
        CHECK(log.Errors[1].find("{Key.E}") != std::string::npos);
    }

    TEST_CASE("The name of an action without inputs may have letters of any language") {
        Sign sign;
        Ref<ActionSet> doors = CreateRef<ActionSet>();
        doors->Add({ "Öffnen" });
        Actions::Push(doors);
        Actions::Update(0.0f);

        ErrorLog log;
        std::vector<PlacedGlyph> glyphs = LayoutText("{Öffnen}", *sign.Letters, sign.Params).Glyphs;
        REQUIRE(glyphs.size() == 6);
        CHECK(glyphs[0].Glyph == sign.Letters->GetOwnGlyph(U'Ö'));
        CHECK(glyphs[5].Glyph == sign.Letters->GetOwnGlyph(U'n'));
        CHECK(log.Errors.empty());
    }

    TEST_CASE("Between Chinese letters, a key wraps like one of them, and a name in braces stays whole") {
        Sign sign;
        sign.Letters = Font::GetDefault();
        Ref<ActionSet> doors = CreateRef<ActionSet>();
        doors->Add({ "中文没" });
        Actions::Push(doors);
        Actions::Update(0.0f);

        float letter = LayoutText("文", *sign.Letters, sign.Params).Bounds.GetSize().X;
        auto countLines = [&](const std::string& text) { return std::round((LayoutText(text, *sign.Letters, sign.Params).Bounds.GetSize().Y - 1.0f) / sign.Letters->GetLineHeight()) + 1.0f; };

        sign.Params.MaxWidth = letter * 2.5f;
        CHECK(countLines("文{中文没}") == 2);
        CHECK(countLines("文中文没") == 2);
        CHECK(countLines("{中文没}") == 1);

        sign.Params.MaxWidth = letter + 1.1f;
        CHECK(sign.Place("文{Key.E}文").at(0).Center.X == doctest::Approx(letter + 0.5f));
        CHECK(countLines("文{Key.E}文") == 2);
        CHECK(sign.Place("文{Key.E}。").at(0).Center.X == doctest::Approx(0.5f));
    }

    TEST_CASE("The keys of one action stay on one line") {
        Sign sign;
        sign.Params.MaxWidth = 4.5f;
        std::vector<PlacedPrompt> prompts = sign.Place("{Key.E} {Move}");
        REQUIRE(prompts.size() == 5);
        CHECK(prompts[1].Center.Y < prompts[0].Center.Y);
        CHECK(prompts[4].Center.Y == prompts[1].Center.Y);
        CHECK(sign.GetWords("{Move}") == "   ");
    }

    TEST_CASE("The keys of one action are cut off together") {
        Sign sign;
        sign.Params.Overflow = TextOverflow::Dots;
        sign.Params.MaxLines = 1;
        sign.Params.MaxWidth = 2.5f;

        CHECK(sign.Place("{Key.E}{Move}").size() == 1);
        CHECK(sign.Place("{Key.E}{Key.Q}{Move}").size() == 2);
        CHECK(sign.Place("{Move}").empty());
        CHECK(sign.GetWords("{Move}") == "...");
    }
}
