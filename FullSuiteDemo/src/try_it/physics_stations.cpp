#include <try_it/stations.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

#include <try_it/controls.h>
#include <try_it/figure.h>
#include <try_it/scene_parts.h>
#include <try_it/station_page.h>
#include <try_it/try_it.h>
#include <try_it/try_scenes.h>

using namespace Thane;

namespace Demo {
    Str( WallRoom  );
    Str( ShapeRoom );
    Str( AreaRoom  );
    Str( TagRoom   );
    Str( RayRoom   );
    Str( TileRoom  );

    Str( Camera    );
    Str( First     );
    Str( Second    );
    Str( Shape     );
    Str( Area      );
    Str( Keeper    );
    Str( Thing     );
    Str( Looker    );
    Str( Line      );
    Str( Barrel    );

    Str( Workshop  );
    Str( Planks    );
    Str( Oil       );
    Str( Ledge     );
    Str( Walls     );

    Str( Attack    );
    Str( Swing     );

    static const std::vector<TryDevice> KeysStickMouse = { TryDevice::Keys, TryDevice::Stick, TryDevice::Mouse };
    static const std::vector<TryDevice> KeysAndMouse = { TryDevice::Keys, TryDevice::Mouse };

    static const Vec4f White = { 1.0f, 1.0f, 1.0f, 1.0f };

    static void ShowOutlines(StationPage& page) {
        const bool wereShown = ShapeOutlines::IsEnabled();
        ShapeOutlines::SetEnabled(true);
        page.OnLeave = [wereShown] { ShapeOutlines::SetEnabled(wereShown); };
    }

    static void AddOutlineSwitch(Widget& parent) {
        AddToggle(parent, "Outlines", true, [](bool isOn) { ShapeOutlines::SetEnabled(isOn); });
    }

    static std::string DescribeFit(bool fits) {
        return fits ? "     [color=#8CF28C]That fits[/color]" : "     [color=#FF6666]That doesn't fit[/color]";
    }

    static void BuildWallRoom(Scene& scene) {
        static constexpr float FeetWidth = 0.7f;
        static constexpr float RowHeight = 0.9f;

        AddCamera(scene, RoomColor);
        AddWallsAround(scene, { 18.0f, 5.0f }, { 0.0f, 0.2f });

        float left = -9.0f;
        for (const float gap : { FeetWidth + 0.1f, FeetWidth + 0.02f, FeetWidth }) {
            AddWall(scene, "Row", { left + 1.0f, RowHeight, 0.0f }, { 2.0f, 0.3f });
            left += 2.0f + gap;
        }
        AddWall(scene, "Row", { left + 0.5f, RowHeight, 0.0f }, { 1.0f, 0.3f });

        AddWall(scene, "Slope", { 2.2f, 0.4f, 0.0f }, { 2.5f, 0.3f }, 0.35f);
        AddWall(scene, "Slope", { 4.8f, 0.4f, 0.0f }, { 2.5f, 0.3f }, 0.79f);
        AddWall(scene, "Slope", { 7.0f, 0.4f, 0.0f }, { 2.5f, 0.3f }, 1.3f);
        AddFigure(scene, { -3.9f, -1.2f, 0.0f });
    }

    static Text DescribePlace() {
        const Entity figure = FindIn(Str::WallRoom, Str::Figure);
        if (!figure)
            return {};

        const Vec3f place = figure.GetWorldTransform().Translation;
        return Text("Place " + DescribeNumber(place.X) + ", " + DescribeNumber(place.Y) + "     Touches " + std::to_string(figure.GetScene()->GetPhysics().GetTouching(figure).size()));
    }

    static void BuildWalls(StationPage& page, Panel& area) {
        Scenes::Switch(Str::WallRoom);
        ShowOutlines(page);

        Column& column = AddLowColumn(area);
        AddWords(column, DescribePlace, WordSize, WordColor);
        Row& row = AddControlRow(column);
        AddSliderFor(row, "Speed", 0.2f, 80.0f, 4.5f, [](float speed) {
            if (const Entity figure = FindIn(Str::WallRoom, Str::Figure))
                figure.GetScript<FigureControl>()->Speed = speed;
        });
        AddOutlineSwitch(row);
        AddButton(row, "Back to the start", [] { Scenes::Reload(); });
    }

    // Goes where the keys say, without a picture that has to follow
    class MoveByHand : public NativeScript {
    public:
        float Speed = 1.5f;

    protected:
        void OnUpdate(float ts) override { GetComponent<MoverComponent2D>().Velocity = Actions::GetAxis2D(Str::TryMove) * Speed; }
    };

    static const std::vector<std::pair<const char*, CollisionShape2D>>& ListShapes() {
        static const std::vector<std::pair<const char*, CollisionShape2D>> s_Shapes = {
            { "Box", CollisionShape2D::Box({ -0.7f, -0.5f }, { 1.4f, 1.0f }) },
            { "Triangle", CollisionShape2D::Polygon({ { -0.8f, -0.6f }, { 0.8f, -0.6f }, { 0.0f, 0.8f } }) },
            { "Hook", CollisionShape2D::Polygon({ { -0.8f, -0.8f }, { 0.8f, -0.8f }, { 0.8f, -0.4f }, { -0.4f, -0.4f }, { -0.4f, 0.8f }, { -0.8f, 0.8f } }) },
            { "Circle", CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.7f) },
            { "Capsule", CollisionShape2D::Capsule({ -0.6f, 0.0f }, { 0.6f, 0.0f }, 0.3f) }
        };

        return s_Shapes;
    }

    static Entity AddShape(Scene& scene, const std::string& name, const Vec3f& place, const std::string& tag) {
        Entity entity = scene.CreateEntity(name);
        entity.GetComponent<TransformComponent>().Translation = place;
        entity.AddComponent<ColliderComponent2D>().Add({ ListShapes().front().second, tag, Str::Shape });

        return entity;
    }

    static void BuildShapeRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        scene.FindEntity(Str::Camera).GetComponent<CameraComponent>().Camera.SetOrthographicSize(7.0f);
        AddShape(scene, Str::Second, { 1.0f, 0.3f, 0.0f }, CollisionTags::Trigger);

        Entity first = AddShape(scene, Str::First, { -1.5f, 0.3f, 0.0f }, CollisionTags::Body);
        first.AddComponent<MoverComponent2D>();
        first.AddComponent<NativeScriptComponent>().Bind<MoveByHand>();
    }

    static Text DescribeTouch() {
        const Entity first = FindIn(Str::ShapeRoom, Str::First);
        if (!first)
            return {};

        const bool touches = !first.GetScene()->GetPhysics().GetTouching(first).empty();
        return Text(touches ? "[color=#8CF28C]They touch[/color]" : "They don't touch");
    }

    static void AddShapeControls(Widget& parent, const std::string& entity) {
        const auto change = [entity](const std::function<void(Entity)>& make) {
            if (const Entity found = FindIn(Str::ShapeRoom, entity))
                make(found);
        };

        std::vector<Text> names;
        for (const auto& [name, shape] : ListShapes())
            names.push_back(name);

        Row& row = AddControlRow(parent);
        AddChoice(row, entity, names).OnChange = [change](size_t option) {
            change([&](Entity found) { found.GetComponent<ColliderComponent2D>().SetShape(Str::Shape, ListShapes()[option].second); });
        };
        AddSliderFor(row, "Turned", 0.0f, 6.28f, 0.0f, [change](float turned) { change([&](Entity found) { found.GetComponent<TransformComponent>().Rotation.Z = turned; }); });
        AddSliderFor(row, "Width", -2.0f, 2.0f, 1.0f, [change](float width) { change([&](Entity found) { found.GetComponent<TransformComponent>().Scale.X = width; }); });
        AddSliderFor(row, "Height", -2.0f, 2.0f, 1.0f, [change](float height) { change([&](Entity found) { found.GetComponent<TransformComponent>().Scale.Y = height; }); });
    }

    static void BuildShapes(StationPage& page, Panel& area) {
        Scenes::Switch(Str::ShapeRoom);
        ShowOutlines(page);

        Column& column = AddLowColumn(area);
        AddWords(column, DescribeTouch, 36.0f, WordColor);
        AddShapeControls(column, Str::First);
        AddShapeControls(column, Str::Second);
    }

    struct WalkerPlan {
        const char* Name;
        float Height;
        float Speed;
    };

    static constexpr std::array<WalkerPlan, 3> Walkers = { { { "Slow", 1.6f, 1.0f }, { "Usual", 0.4f, 2.5f }, { "Quick", -0.8f, 9.0f } } };

    // Goes to and fro, and is green for as long as it heard that it is in an area
    class WalkThrough : public NativeScript {
    protected:
        void OnCreate() override { m_Speed = std::ranges::find(Walkers, GetEntity().GetName(), &WalkerPlan::Name)->Speed; }

        void OnUpdate(float ts) override {
            static constexpr float TurnsAt = 7.0f;

            const float place = GetComponent<TransformComponent>().Translation.X;
            if (std::abs(place) > TurnsAt)
                m_Speed = place > 0.0f ? -std::abs(m_Speed) : std::abs(m_Speed);
            GetComponent<MoverComponent2D>().Velocity = { m_Speed, 0.0f };
        }

        void OnOverlapBegin(const Contact2D& contact) override { Show(++m_Inside); }
        void OnOverlapEnd(const Contact2D& contact) override { Show(--m_Inside); }

    private:
        void Show(int inside) { GetComponent<SpriteRendererComponent>().Color = inside > 0 ? GreenColor : RedColor; }

        float m_Speed = 0.0f;
        int m_Inside = 0;
    };

    class NoticeWho : public NativeScript {
    public:
        int GetCame() const { return m_Came; }
        int GetLeft() const { return m_Left; }

    protected:
        void OnOverlapBegin(const Contact2D& contact) override {
            m_Came++;
            TryIt::Saw(contact.Other.GetName() + (contact.AlreadyInside ? " is suddenly inside" : " came in"));
        }

        void OnOverlapEnd(const Contact2D& contact) override {
            m_Left++;
            TryIt::Saw((contact.Other.IsValid() ? contact.Other.GetName() : std::string("Somebody removed")) + " left");
        }

    private:
        int m_Came = 0;
        int m_Left = 0;
    };

    // Remembers who is there, because asking a scene for a name that is gone counts as an error
    class KeepAll : public NativeScript {
    public:
        void AddMissing();
        Entity Find(const std::string& name) { return m_All[name].IsValid() ? m_All[name] : Entity(); }

    protected:
        void OnCreate() override { AddMissing(); }

    private:
        std::map<std::string, Entity> m_All;
    };

    static Entity AddArea(Scene& scene) {
        Entity area = AddBox(scene, Str::Area, { 0.0f, 0.4f, 0.0f }, { 0.2f, 0.3f, 0.5f, 1.0f }, { 5.0f, 4.0f, 1.0f });
        area.GetComponent<SpriteRendererComponent>().SortLayer = -1;
        area.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ -0.5f, -0.5f }, { 1.0f, 1.0f }), CollisionTags::Trigger, Str::Shape });
        area.AddComponent<NativeScriptComponent>().Bind<NoticeWho>();

        return area;
    }

    static Entity AddWalker(Scene& scene, const WalkerPlan& plan) {
        Entity walker = AddBox(scene, plan.Name, { -6.0f, plan.Height, 0.0f }, RedColor);
        walker.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ -0.5f, -0.5f }, { 1.0f, 1.0f }), CollisionTags::Body, Str::Shape });
        walker.AddComponent<MoverComponent2D>();
        walker.AddComponent<NativeScriptComponent>().Bind<WalkThrough>();

        return walker;
    }

    void KeepAll::AddMissing() {
        for (const WalkerPlan& plan : Walkers) {
            if (!Find(plan.Name))
                m_All[plan.Name] = AddWalker(*GetScene(), plan);
        }
        if (!Find(Str::Area))
            m_All[Str::Area] = AddArea(*GetScene());
    }

    static void BuildAreaRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        scene.CreateEntity(Str::Keeper).AddComponent<NativeScriptComponent>().Bind<KeepAll>();
    }

    static ScriptHandle<KeepAll> FindKeeper() {
        const Entity keeper = FindIn(Str::AreaRoom, Str::Keeper);
        return keeper ? keeper.GetScript<KeepAll>() : ScriptHandle<KeepAll>();
    }

    static Entity FindKept(const std::string& name) {
        const ScriptHandle<KeepAll> keeper = FindKeeper();
        return keeper ? keeper->Find(name) : Entity();
    }

    static Text DescribeArea() {
        const Entity area = FindKept(Str::Area);
        if (!area || !area.GetScript<NoticeWho>())
            return "The area is gone";

        const int came = area.GetScript<NoticeWho>()->GetCame();
        const int left = area.GetScript<NoticeWho>()->GetLeft();
        const std::vector<Contact2D> inside = area.GetScene()->GetPhysics().GetTouching(area);
        std::string names;
        for (const Contact2D& contact : inside)
            names += " " + contact.Other.GetName();

        return Text("Came in: " + std::to_string(came) + "     Left: " + std::to_string(left) + "     Inside now:" + (names.empty() ? " nobody" : names) + DescribeFit(came - left == (int)inside.size()));
    }

    static void WithShapeOf(const std::string& name, const std::function<void(Entity, ColliderComponent2D&)>& change) {
        if (const Entity found = FindKept(name))
            change(found, found.GetComponent<ColliderComponent2D>());
    }

    static void BuildAreas(StationPage& page, Panel& area) {
        static constexpr float Outside = -6.0f;

        Scenes::Switch(Str::AreaRoom);
        ShowOutlines(page);

        Column& column = AddLowColumn(area);
        AddWords(column, DescribeArea, WordSize, WordColor);

        Row& row = AddControlRow(column);
        AddButton(row, "Remove who is inside", [] {
            WithShapeOf(Str::Area, [](Entity found, ColliderComponent2D&) {
                for (const Contact2D& contact : found.GetScene()->GetPhysics().GetTouching(found))
                    found.GetScene()->RemoveEntity(contact.Other);
            });
        });
        AddButton(row, "Remove the area", [] { WithShapeOf(Str::Area, [](Entity found, ColliderComponent2D&) { found.GetScene()->RemoveEntity(found); }); });
        AddButton(row, "Bring all back", [] {
            if (const ScriptHandle<KeepAll> keeper = FindKeeper())
                keeper->AddMissing();
        });

        Row& others = AddControlRow(column);
        AddToggle(others, "Area is on", true, [](bool isOn) { WithShapeOf(Str::Area, [&](Entity, ColliderComponent2D& shapes) { shapes.SetEnabled(Str::Shape, isOn); }); });
        AddToggle(others, "Slow is on", true, [](bool isOn) { WithShapeOf("Slow", [&](Entity, ColliderComponent2D& shapes) { shapes.SetEnabled(Str::Shape, isOn); }); });
        AddButton(others, "Put Slow inside", [] { WithShapeOf("Slow", [](Entity found, ColliderComponent2D&) { found.GetComponent<TransformComponent>().Translation.X = 0.0f; }); });
        AddButton(others, "Put Slow outside", [] { WithShapeOf("Slow", [](Entity found, ColliderComponent2D&) { found.GetComponent<TransformComponent>().Translation.X = Outside; }); });
    }

    class CountTouches : public NativeScript {
    public:
        int GetBlocking() const { return m_Blocking; }
        int GetOverlapping() const { return m_Overlapping; }

    protected:
        void OnContactBegin(const Contact2D& contact) override { m_Blocking++; }
        void OnContactEnd(const Contact2D& contact) override { m_Blocking--; }
        void OnOverlapBegin(const Contact2D& contact) override { m_Overlapping++; }
        void OnOverlapEnd(const Contact2D& contact) override { m_Overlapping--; }

    private:
        int m_Blocking = 0;
        int m_Overlapping = 0;
    };

    static void BuildTagRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        AddWallsAround(scene, { 18.0f, 5.0f }, { 0.0f, 0.2f });
        AddFigure(scene, { -3.0f, 0.0f, 0.0f });

        Entity thing = AddBox(scene, Str::Thing, { 1.0f, 0.4f, 0.0f }, BlueColor, { 3.0f, 2.0f, 1.0f });
        thing.GetComponent<SpriteRendererComponent>().SortLayer = -1;
        thing.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ -0.5f, -0.5f }, { 1.0f, 1.0f }), Str::Oil, Str::Shape });
        thing.AddComponent<NativeScriptComponent>().Bind<CountTouches>();
    }

    static Text DescribeAnswer() {
        const Entity thing = FindIn(Str::TagRoom, Str::Thing);
        if (!thing || !thing.GetScript<CountTouches>())
            return {};

        const int blocking = thing.GetScript<CountTouches>()->GetBlocking();
        const int overlapping = thing.GetScript<CountTouches>()->GetOverlapping();
        const CollisionTags& tags = CollisionTags::GetCurrent();
        const CollisionAnswer answer = tags.GetAnswer(*tags.Find(thing.GetComponent<ColliderComponent2D>().Find(Str::Shape)->Tag), *tags.Find(CollisionTags::Body));
        const bool fits = (blocking == 0 || answer == CollisionAnswer::Block) && (overlapping == 0 || answer == CollisionAnswer::Overlap) && blocking >= 0 && overlapping >= 0;

        return Text(std::string("Now it ") + (answer == CollisionAnswer::Block ? "blocks" : answer == CollisionAnswer::Overlap ? "notices" : "ignores") + " you     Heard as blocked: "
            + std::to_string(blocking) + "     Heard as inside: " + std::to_string(overlapping) + DescribeFit(fits));
    }

    static void BuildTags(StationPage& page, Panel& area) {
        Scenes::Switch(Str::TagRoom);
        const CollisionTags before = CollisionTags::GetCurrent();
        const bool wereShown = ShapeOutlines::IsEnabled();
        ShapeOutlines::SetEnabled(true);
        page.OnLeave = [before, wereShown] {
            CollisionTags::Use(before);
            ShapeOutlines::SetEnabled(wereShown);
        };

        Column& column = AddLowColumn(area);
        AddWords(column, DescribeAnswer, WordSize, WordColor);
        Row& row = AddControlRow(column);
        AddChoice(row, "Its tag", { Str::Oil, CollisionTags::Solid, CollisionTags::Trigger }).OnChange = [](size_t option) {
            const std::array<const char*, 3> tags = { Str::Oil, CollisionTags::Solid, CollisionTags::Trigger };
            if (const Entity thing = FindIn(Str::TagRoom, Str::Thing))
                thing.GetComponent<ColliderComponent2D>().SetTag(Str::Shape, tags[option]);
        };
        AddChoice(row, "Oil and you", { "Block", "Overlap", "Ignore" }).OnChange = [](size_t option) {
            static constexpr std::array<CollisionAnswer, 3> Answers = { CollisionAnswer::Block, CollisionAnswer::Overlap, CollisionAnswer::Ignore };
            CollisionTags tags = CollisionTags::GetCurrent();
            tags.SetAnswer(Str::Oil, CollisionTags::Body, Answers[option]);
            CollisionTags::Use(tags);
        };
    }

    enum class Question { ClosestHit, AllHits, WideHit, UnderMouse, Nearest };

    // Asks each frame, and puts a number on each hit in the order of the answer
    class AskWithMouse : public NativeScript {
    public:
        Vec2f Mouse = { 5.0f, 1.0f };
        Question Asked = Question::ClosestHit;
        size_t Filter = 0;

        const std::string& GetAnswer() const { return m_Answer; }

    protected:
        void OnUpdate(float ts) override {
            const Vec3f place = GetEntity().GetWorldTransform().Translation;
            const Vec2f from = { place.X, place.Y };
            ShowLine(from);

            size_t shown = 0;
            m_Answer.clear();
            for (const Hit2D& hit : Ask(from)) {
                ShowNumber(shown++, hit.Point);
                m_Answer += "  " + std::to_string(shown) + " " + hit.Owner.GetName() + " (" + hit.Tag + ")";
            }
            for (; shown < m_Numbers.size(); shown++)
                m_Numbers[shown].GetComponent<TextComponent>().Text = "";
        }

    private:
        QueryFilter2D MakeFilter() const {
            if (Filter == 1)
                return { { CollisionTags::Solid }, GetEntity() };
            if (Filter == 2)
                return { { CollisionTags::Trigger }, GetEntity() };

            return { {}, GetEntity() };
        }

        std::vector<Hit2D> Ask(const Vec2f& from) {
            static const CollisionShape2D s_Ball = CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.4f);

            PhysicsWorld2D& physics = GetScene()->GetPhysics();
            if (Asked == Question::AllHits)
                return physics.RaycastAll(from, Mouse, MakeFilter());
            if (Asked == Question::UnderMouse)
                return physics.Overlap(s_Ball, Mouse, MakeFilter());

            if (Asked == Question::Nearest) {
                const Entity nearest = physics.FindNearest<ColliderComponent2D>(CollisionShape2D::Circle({ 0.0f, 0.0f }, 3.0f), Mouse, MakeFilter());
                const Vec3f place = nearest ? nearest.GetWorldTransform().Translation : Vec3f();
                return nearest ? std::vector<Hit2D> { { .Owner = nearest, .Tag = "nearest", .Point = { place.X, place.Y } } } : std::vector<Hit2D>();
            }

            const std::optional<Hit2D> hit = Asked == Question::WideHit ? physics.CastShape(s_Ball, from, Mouse, MakeFilter()) : physics.Raycast(from, Mouse, MakeFilter());
            return hit ? std::vector<Hit2D> { *hit } : std::vector<Hit2D>();
        }

        void ShowLine(const Vec2f& from) {
            const Vec2f way = Mouse - from;
            TransformComponent& line = GetScene()->FindEntity(Str::Line).GetComponent<TransformComponent>();
            line.Translation = { from.X + way.X * 0.5f, from.Y + way.Y * 0.5f, 0.0f };
            line.Rotation.Z = std::atan2(way.Y, way.X);
            line.Scale = { Vec2f::Magnitude(way), Asked == Question::WideHit ? 0.8f : 0.03f, 1.0f };
        }

        void ShowNumber(size_t index, const Vec2f& place) {
            if (index == m_Numbers.size()) {
                m_Numbers.push_back(GetScene()->CreateEntity("Number"));
                m_Numbers.back().AddComponent<TextComponent>("", 0.5f).SortLayer = 2;
            }

            m_Numbers[index].GetComponent<TransformComponent>().Translation = { place.X, place.Y, 0.0f };
            m_Numbers[index].GetComponent<TextComponent>().Text = std::to_string(index + 1);
        }

        std::vector<Entity> m_Numbers;
        std::string m_Answer;
    };

    static void BuildRayRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        AddWallsAround(scene, { 18.0f, 5.0f }, { 0.0f, 0.2f });

        const std::array<Vec3f, 5> places = { { { 2.0f, 1.0f, 0.0f }, { 4.5f, 1.4f, 0.0f }, { 7.0f, 0.5f, 0.0f }, { -4.5f, 1.0f, 0.0f }, { 3.5f, -1.0f, 0.0f } } };
        for (size_t i = 0; i < places.size(); i++)
            AddShape(scene, ListShapes()[i].first, places[i], i % 2 == 0 ? CollisionTags::Solid : CollisionTags::Trigger).GetComponent<ColliderComponent2D>().SetShape(Str::Shape, ListShapes()[i].second);

        AddBox(scene, Str::Line, {}, { 1.0f, 0.85f, 0.35f, 0.5f });
        AddBox(scene, Str::Looker, { -1.5f, 0.0f, 0.0f }, GreenColor, { 0.3f, 0.3f, 1.0f }).AddComponent<NativeScriptComponent>().Bind<AskWithMouse>();
    }

    static void WithLooker(const std::function<void(AskWithMouse&)>& change) {
        const Entity looker = FindIn(Str::RayRoom, Str::Looker);
        if (looker && looker.GetScript<AskWithMouse>())
            change(*looker.GetScript<AskWithMouse>());
    }

    static void BuildRays(StationPage& page, Panel& area) {
        Scenes::Switch(Str::RayRoom);
        ShowOutlines(page);
        page.OnInput = [](const Event& event) {
            const Entity camera = FindIn(Str::RayRoom, Str::Camera);
            if (camera && event.GetEventType() == EventType::MouseMoved)
                WithLooker([&](AskWithMouse& looker) { looker.Mouse = FindInWorld(camera, static_cast<const MouseMovedEvent&>(event).getPos()); });
        };

        Column& column = AddLowColumn(area);
        AddWords(column, [] {
            std::string answer;
            WithLooker([&](AskWithMouse& looker) { answer = looker.GetAnswer(); });
            return Text(answer.empty() ? "Nothing is hit" : "Hit:" + answer);
        }, WordSize, WordColor);

        Row& row = AddControlRow(column);
        AddChoice(row, "Ask for", { "The closest hit", "All hits", "A wide ray", "Under the mouse", "The nearest to the mouse" }).OnChange = [](size_t option) {
            WithLooker([&](AskWithMouse& looker) { looker.Asked = (Question)option; });
        };
        AddChoice(row, "Only", { "All tags", "Solid", "Trigger" }).OnChange = [](size_t option) { WithLooker([&](AskWithMouse& looker) { looker.Filter = option; }); };
    }

    // Looks which picture the one who hits shows at that moment
    class HearHits : public NativeScript {
    public:
        int GetHits() const { return m_Hits; }
        bool CameWithItsPicture() const { return m_CameWithItsPicture; }

    protected:
        void OnOverlapBegin(const Contact2D& contact) override {
            if (contact.OtherTag != Str::Attack)
                return;

            const std::vector<Collider2D>& shapes = GetAnimator(contact.Other).GetSprite()->GetColliders();
            m_CameWithItsPicture = std::ranges::any_of(shapes, [](const Collider2D& shape) { return shape.Tag == Str::Attack; });
            m_Hits++;

            GetComponent<SpriteRendererComponent>().Color = RedColor;
            After(0.15f, [this] { GetComponent<SpriteRendererComponent>().Color = White; });
        }

    private:
        int m_Hits = 0;
        bool m_CameWithItsPicture = true;
    };

    static void BuildTileRoom(Scene& scene) {
        AddCamera(scene, RoomColor);
        AddMaps(scene, Str::Workshop, { Str::Planks, Str::Oil, Str::Ledge, Str::Walls });
        AddThingAt(scene, Str::Barrel, Str::Barrel, { 10.2f, 6.0f, 0.0f }).AddComponent<NativeScriptComponent>().Bind<HearHits>();

        const Entity figure = AddFigure(scene, { 9.0f, 6.0f, 0.0f });
        scene.FindEntity(Str::Camera).AddComponent<CameraFollowComponent2D>(figure).StaysOnMap = true;
    }

    static Text DescribeHits() {
        const Entity figure = FindIn(Str::TileRoom, Str::Figure);
        const Entity barrel = FindIn(Str::TileRoom, Str::Barrel);
        if (!figure || !figure.GetScript<CountNotifies>() || !barrel.GetScript<HearHits>())
            return {};

        const Ref<Sprite> picture = GetAnimator(figure).GetSprite();
        const bool hits = picture && std::ranges::any_of(picture->GetColliders(), [](const Collider2D& shape) { return shape.Tag == Str::Attack; });
        return Text("Swings: " + std::to_string(figure.GetScript<CountNotifies>()->GetCount(Str::Swing)) + "     Hits: " + std::to_string(barrel.GetScript<HearHits>()->GetHits())
            + (hits ? "     This picture hits" : "     This picture doesn't hit") + DescribeFit(barrel.GetScript<HearHits>()->CameWithItsPicture()));
    }

    static void BuildTiles(StationPage& page, Panel& area) {
        Scenes::Switch(Str::TileRoom);
        ShowOutlines(page);

        Column& column = AddLowColumn(area);
        column.Back.Color = { 0.0f, 0.0f, 0.0f, 0.75f };
        AddWords(column, DescribeHits, WordSize, WordColor);

        Row& row = AddControlRow(column);
        AddSliderFor(row, "Play rate", 0.05f, 3.0f, 1.0f, [](float rate) {
            if (const Entity figure = FindIn(Str::TileRoom, Str::Figure))
                GetAnimator(figure).PlayRate = rate;
        });
        AddToggle(row, "Tiles have shapes", true, [](bool isOn) {
            for (const char* set : { Str::Planks, Str::Oil, Str::Ledge, Str::Walls }) {
                if (const Entity map = FindIn(Str::TileRoom, std::string(Str::Workshop) + set))
                    map.GetComponent<TileMapColliderComponent>().Enabled = isOn;
            }
        });
        AddToggle(row, "Barrel has a shape", true, [](bool isOn) {
            if (const Entity barrel = FindIn(Str::TileRoom, Str::Barrel))
                barrel.GetComponent<SpriteColliderComponent>().Enabled = isOn;
        });
        AddOutlineSwitch(row);
    }

    std::vector<SceneFunction> ListPhysicsScenes() {
        return {
            { Str::WallRoom, BuildWallRoom },
            { Str::ShapeRoom, BuildShapeRoom },
            { Str::AreaRoom, BuildAreaRoom },
            { Str::TagRoom, BuildTagRoom },
            { Str::RayRoom, BuildRayRoom },
            { Str::TileRoom, BuildTileRoom }
        };
    }

    StationPart MakePhysicsStations() {
        return { "11. Physics", {
            { "Walls", "Walls, corners, gaps and slopes",
              "Walk with W A S D or the right stick, straight and slanted, along everything and into each corner. Then faster and faster.",
              "You slide along, never stick, shake or go through a wall. The first two gaps let your feet through. The third is exactly as wide as they are, and needs to be a hair wider.",
              KeysStickMouse, BuildWalls, StationBelow::Scene },
            { "Shapes", "Every shape against every shape",
              "Move the left one slowly to the other with W A S D or the right stick. Turn and stretch both, also below zero, which mirrors them.",
              "They touch is there exactly while the two outlines touch or lie in each other, also in the bend of the hook.",
              KeysStickMouse, BuildShapes, StationBelow::Scene },
            { "Areas", "An area that notices who is inside",
              "Remove, switch off and move the boxes while they are inside and outside. Do the same with the area.",
              "Each box is green exactly while it is inside. Nobody comes in twice or forgets to leave, so the numbers fit.",
              KeysAndMouse, BuildAreas, StationBelow::Scene },
            { "Tags", "Who blocks whom, changed while they touch",
              "Stand against the blue thing and in it, W A S D or the right stick, and change both settings each time.",
              "The new answer counts at once. If it begins to block while you are inside, it pushes you out the shortest way.",
              KeysStickMouse, BuildTags, StationBelow::Scene },
            { "Rays", "Rays and questions that follow the mouse",
              "Move the mouse over and behind the shapes, with each question and each filter.",
              "The numbers count from the green box on, the closest first. Each stands on the edge that is hit. A shape with another tag is passed.",
              { TryDevice::Mouse }, BuildRays, StationBelow::Scene },
            { "TileShapes", "Tiles with shapes, and a picture that hits",
              "Walk along the edges, W A S D or the right stick. Hit the barrel with J or the right shoulder button, at each play rate, also while walking.",
              "You stop at the outlines. A swing hits at most once, when the wrench is there and never before. A swing that is too far away hits nothing.",
              KeysStickMouse, BuildTiles, StationBelow::Scene }
        } };
    }
}
