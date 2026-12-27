#include <doctest/doctest.h>

#include <Thane.h>

#include "black_texture.h"

using namespace Thane;

namespace {
    Str( Blade );
    Str( Door  );
    Str( Move  );
    Str( Swing );

    constexpr float Step = 1.0f / 60.0f;
    constexpr float FrameTime = 0.1f;

    const CollisionShape2D RightOfPicture = CollisionShape2D::Box({ 32.0f, 0.0f }, { 32.0f, 32.0f });

    using Heard = std::vector<std::string>;

    Heard s_Heard;

    class TouchListener : public NativeScript {
    protected:
        void OnOverlapBegin(const Contact2D& contact) override { s_Heard.push_back((contact.AlreadyInside ? "appeared " : "begin ") + contact.OtherCollider); }
        void OnOverlapEnd(const Contact2D& contact) override { s_Heard.push_back("end " + contact.OtherCollider); }
        void OnContactBegin(const Contact2D& contact) override { s_Heard.push_back("blocked by " + contact.OtherCollider); }
        void OnContactEnd(const Contact2D& contact) override { s_Heard.push_back("free of " + contact.OtherCollider); }
    };

    void AddPicture(Flipbook& book, const Ref<TileSet>& tiles) {
        if (tiles)
            book.AddFrame(tiles, 0);
        else
            book.AddFrame(Sprite::Create(nullptr, Recti { 0, 0, 32, 32 }));
    }

    Ref<Flipbook> BookWithBlade(uint32_t frames, const std::vector<uint32_t>& framesWithBlade, const Ref<TileSet>& tiles = nullptr) {
        Ref<Flipbook> book = CreateRef<Flipbook>();
        for (uint32_t i = 0; i < frames; i++)
            AddPicture(*book, tiles);
        for (uint32_t frame : framesWithBlade)
            book->AddCollider(frame, { RightOfPicture, CollisionTags::Trigger, Str::Blade });

        return book;
    }

    Ref<AnimSequence> MakeSequence(const Ref<Flipbook>& book, bool loops = false) {
        Ref<AnimSequence> sequence = CreateRef<AnimSequence>();
        sequence->SetFlipbook(book);
        sequence->SetFramesPerSecond(1.0f / FrameTime);
        sequence->SetLooping(loops);

        return sequence;
    }

    Ref<AnimStateMachine> MoveAndSwing(const Ref<AnimSequence>& move, const Ref<AnimSequence>& swing) {
        Ref<AnimSet> moves = CreateRef<AnimSet>();
        moves->AddSequence(Str::Move, move);
        moves->AddSequence(Str::Swing, swing);
        Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(moves);
        machine->AddState(Str::Move, Str::Move);
        machine->AddState(Str::Swing, Str::Swing);

        return machine;
    }

    struct Arena {
        Ref<Scene> Area = CreateRef<Scene>(RenderPassSpecification());
        Entity Monster = AddMonster({ 1.0f, 0.0f });

        Arena() { Area->OnPlay(); }

        Entity AddMonster(const Vec2f& position) {
            Entity monster = Area->CreateEntity("Monster");
            monster.GetComponent<TransformComponent>().Translation = { position.X, position.Y, 0.0f };
            monster.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.25f), CollisionTags::Body });
            monster.AddComponent<MoverComponent2D>();
            monster.AddComponent<NativeScriptComponent>().Bind<TouchListener>();

            return monster;
        }

        Entity Add(const Ref<AnimSequence>& sequence, const Vec2f& position = {}) {
            Ref<AnimSet> moves = CreateRef<AnimSet>();
            moves->AddSequence(Str::Move, sequence);
            Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>(moves);
            machine->AddState(Str::Move, Str::Move);

            return Add(machine, position);
        }

        Entity Add(const Ref<AnimStateMachine>& machine, const Vec2f& position = {}) {
            Entity entity = Area->CreateEntity("Animated");
            entity.GetComponent<TransformComponent>().Translation = { position.X, position.Y, 0.0f };
            entity.AddComponent<SpriteRendererComponent>();
            entity.AddComponent<SpriteAnimatorComponent>(machine);
            entity.AddComponent<SpriteColliderComponent>();

            return entity;
        }

        Heard StepAndHear() {
            s_Heard.clear();
            Area->OnFixedUpdateRuntime(Step);

            return s_Heard;
        }

        void UpdateAnimatorsWithoutTextures(float ts) {
            for (auto entity : Area->GetView<SpriteAnimatorComponent>()) {
                AnimInstance& animator = *Entity(entity, Area.get()).GetComponent<SpriteAnimatorComponent>().Animator;
                animator.Update(ts);
                animator.CollectShownPicture();
            }
        }

        Heard ShowNextFrame() {
            UpdateAnimatorsWithoutTextures(FrameTime);

            return StepAndHear();
        }

        size_t CountBlades() { return Area->GetPhysics().Overlap(CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.1f), { 1.0f, 0.0f }, { CollisionTags::Trigger }).size(); }

        float GetMonsterX() { return Monster.GetComponent<TransformComponent>().Translation.X; }
    };
}

TEST_SUITE("Shapes on frames") {
    TEST_CASE("A shape is there while its frames are shown, and one swing hits once") {
        Ref<TileSet> tiles;
        SUBCASE("Sprites") {}
#ifdef THN_PLATFORM_MACOS
        SUBCASE("Tiles") { tiles = CreateRef<TileSet>(BlackTexture(), 32, 32); }
#endif

        Arena arena;
        Ref<Flipbook> book = BookWithBlade(5, { 1 }, tiles);
        book->AddCollider(2, { CollisionShape2D::Box({ 36.0f, 4.0f }, { 24.0f, 24.0f }), CollisionTags::Trigger, Str::Blade });
        arena.Add(MakeSequence(book));

        CHECK(arena.StepAndHear() == Heard());
        CHECK(arena.ShowNextFrame() == Heard { "appeared Blade" });
        CHECK(arena.StepAndHear() == Heard());
        CHECK(arena.ShowNextFrame() == Heard());
        CHECK(arena.ShowNextFrame() == Heard { "end Blade" });
        CHECK(arena.ShowNextFrame() == Heard());
    }

    TEST_CASE("The shape stays while the animation stands still at its end") {
        Arena arena;
        arena.Add(MakeSequence(BookWithBlade(2, { 1 })));

        CHECK(arena.ShowNextFrame() == Heard { "appeared Blade" });
        for (int i = 0; i < 5; i++)
            CHECK(arena.ShowNextFrame() == Heard());
    }

    TEST_CASE("Each direction has the shapes of its own flipbook, flipped as it is drawn") {
        Arena arena;
        Ref<AnimSequence> sequence = CreateRef<AnimSequence>(4);
        sequence->SetDirection(Direction::East, BookWithBlade(1, { 0 }));
        sequence->SetDirection(Direction::West, BookWithBlade(1, { 0 }), true);
        sequence->SetDirection(Direction::North, BookWithBlade(1, {}));
        Entity hero = arena.Add(sequence);
        AnimInstance& animator = *hero.GetComponent<SpriteAnimatorComponent>().Animator;

        animator.SetFacingAngle(Direction::East);
        CHECK(arena.StepAndHear() == Heard { "appeared Blade" });
        animator.SetFacingAngle(Direction::West);
        CHECK(arena.StepAndHear() == Heard { "end Blade" });
        CHECK(arena.Area->GetPhysics().Overlap(CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.1f), { -1.0f, 0.0f }, {}).size() == 1);

        animator.SetFacingAngle(Direction::East);
        CHECK(arena.StepAndHear() == Heard { "begin Blade" });
        animator.SetFacingAngle(Direction::North);
        CHECK(arena.StepAndHear() == Heard { "end Blade" });
    }

    TEST_CASE("Everybody who uses the flipbook has its shapes") {
        Arena arena;
        Ref<AnimSequence> swing = MakeSequence(BookWithBlade(2, { 1 }));
        arena.Add(swing);
        arena.Add(swing, { 0.1f, 0.0f });

        CHECK(arena.ShowNextFrame() == Heard { "appeared Blade", "appeared Blade" });
    }

    TEST_CASE("A solid shape that appears inside a mover pushes it out") {
        Arena arena;
        Ref<Flipbook> closing = BookWithBlade(2, {});
        closing->AddCollider(1, { CollisionShape2D::Box({ 0.0f, 0.0f }, { 36.0f, 32.0f }), CollisionTags::Solid, Str::Door });
        arena.Add(MakeSequence(closing), { 0.3f, 0.0f });

        arena.StepAndHear();
        CHECK(arena.GetMonsterX() == doctest::Approx(1.0f));
        arena.ShowNextFrame();
        CHECK(arena.GetMonsterX() == doctest::Approx(1.175f).epsilon(0.02));
    }

    TEST_CASE("A slow computer hits what a fast one hits, once") {
        for (int stepsPerFrame : { 1, 3, 12, 30 }) {
            CAPTURE(stepsPerFrame);
            Arena arena;
            Ref<Flipbook> book = BookWithBlade(6, { 1 });
            book->AddCollider(2, { CollisionShape2D::Circle({ 40.0f, 16.0f }, 8.0f), CollisionTags::Trigger, Str::Blade });
            arena.Add(MakeSequence(book));

            Heard all;
            for (int step = 0; step < 90; step++) {
                if (step % stepsPerFrame == 0)
                    arena.UpdateAnimatorsWithoutTextures(Step * (float)stepsPerFrame);
                for (const std::string& heard : arena.StepAndHear())
                    all.push_back(heard);
            }

            CHECK(all == Heard { "appeared Blade", "end Blade" });
        }
    }

    TEST_CASE("Frames that a fast screen shows between two steps count, and only for one step") {
        Arena arena;
        arena.Add(MakeSequence(BookWithBlade(5, { 1 })));

        for (int i = 0; i < 3; i++)
            arena.UpdateAnimatorsWithoutTextures(FrameTime);
        CHECK(arena.CountBlades() == 0);
        CHECK(arena.StepAndHear() == Heard { "appeared Blade" });
        CHECK(arena.CountBlades() == 0);
        CHECK(arena.StepAndHear() == Heard { "end Blade" });
    }

    TEST_CASE("Skipped shapes with one name are one shape with several pieces") {
        Arena arena;
        Ref<Flipbook> book = BookWithBlade(5, { 1 });
        book->AddCollider(2, { CollisionShape2D::Box({ -32.0f, 0.0f }, { 32.0f, 32.0f }), CollisionTags::Trigger, Str::Blade });
        book->AddCollider(3, { CollisionShape2D::Box({ 36.0f, 0.0f }, { 28.0f, 32.0f }), CollisionTags::Trigger, Str::Blade });
        arena.Add(MakeSequence(book));
        arena.AddMonster({ -1.0f, 0.0f });

        arena.UpdateAnimatorsWithoutTextures(4.0f * FrameTime);
        CHECK(arena.StepAndHear().size() == 2);
        CHECK(arena.StepAndHear() == Heard { "end Blade", "end Blade" });
    }

    TEST_CASE("AlreadyInside is only set if the earliest picture touches, as on a fast computer") {
        for (int updates : { 1, 3 }) {
            CAPTURE(updates);
            Arena arena;
            Ref<Flipbook> book = BookWithBlade(4, { 2 });
            book->AddCollider(1, { CollisionShape2D::Circle({ 0.0f, 0.0f }, 1.0f), CollisionTags::Trigger, Str::Blade });
            arena.Add(MakeSequence(book));

            Heard all;
            for (int i = 0; i < updates; i++) {
                arena.UpdateAnimatorsWithoutTextures(3.0f * FrameTime / (float)updates);
                for (const std::string& heard : arena.StepAndHear())
                    all.push_back(heard);
            }

            REQUIRE_FALSE(all.empty());
            CHECK(all[0] == "begin Blade");
        }
    }

    TEST_CASE("A swing that a script plays counts from its first frame, in the direction it is shown") {
        Arena arena;
        Entity hero = arena.Add(MakeSequence(BookWithBlade(1, {}), true));
        AnimInstance& animator = *hero.GetComponent<SpriteAnimatorComponent>().Animator;
        arena.StepAndHear();

        Ref<AnimSequence> swing = CreateRef<AnimSequence>(4);
        swing->SetFramesPerSecond(1.0f / FrameTime);
        swing->SetDirection(Direction::East, BookWithBlade(2, { 0 }));
        swing->SetDirection(Direction::South, BookWithBlade(2, {}));

        animator.PlayOverride(swing);
        animator.SetFacingAngle(Direction::East);
        arena.UpdateAnimatorsWithoutTextures(1.0f);
        CHECK_FALSE(animator.IsOverridePlaying());
        CHECK(arena.StepAndHear() == Heard { "appeared Blade" });
        CHECK(arena.StepAndHear() == Heard { "end Blade" });

        hero.GetComponent<SpriteColliderComponent>().Enabled = false;
        animator.PlayOverride(swing);
        arena.UpdateAnimatorsWithoutTextures(1.0f);
        CHECK(arena.StepAndHear() == Heard());
        hero.GetComponent<SpriteColliderComponent>().Enabled = true;
        CHECK(arena.StepAndHear() == Heard());
    }

    TEST_CASE("A frame that was there in a step doesn't count again after it") {
        Arena arena;
        Entity hero = arena.Add(MakeSequence(BookWithBlade(1, {}), true));
        hero.GetComponent<SpriteAnimatorComponent>().Animator->PlayOverride(MakeSequence(BookWithBlade(3, { 0 })));

        CHECK(arena.StepAndHear() == Heard { "appeared Blade" });
        CHECK(arena.ShowNextFrame() == Heard { "end Blade" });
    }

    TEST_CASE("A skipped picture is flipped as it would have been shown") {
        Arena arena;
        Ref<AnimSequence> swing = CreateRef<AnimSequence>(4);
        swing->SetFramesPerSecond(1.0f / FrameTime);
        swing->SetDirection(Direction::West, BookWithBlade(3, { 1 }), true);
        Entity hero = arena.Add(swing, { 2.0f, 0.0f });
        hero.GetComponent<SpriteAnimatorComponent>().Animator->SetFacingAngle(Direction::West);

        arena.UpdateAnimatorsWithoutTextures(2.0f * FrameTime);
        CHECK(arena.StepAndHear() == Heard { "appeared Blade" });
    }

    TEST_CASE("A state that starts later counts from its first frame too") {
        for (uint32_t frameWithBlade : { 0u, 1u }) {
            CAPTURE(frameWithBlade);
            Arena arena;
            Ref<AnimStateMachine> machine = MoveAndSwing(MakeSequence(BookWithBlade(2, {}), true), MakeSequence(BookWithBlade(4, { frameWithBlade })));
            machine->AddTransition(Str::Move, Str::Swing).OnTrigger(Str::Swing);
            AnimInstance& animator = *arena.Add(machine).GetComponent<SpriteAnimatorComponent>().Animator;
            for (int i = 0; i < 20; i++)
                CHECK(arena.ShowNextFrame() == Heard());

            SUBCASE("By a trigger") { animator.SetTrigger(Str::Swing); }
            SUBCASE("By a jump") { animator.JumpToState(Str::Swing); }

            arena.UpdateAnimatorsWithoutTextures(3.0f * FrameTime);
            CHECK(arena.StepAndHear() == Heard { "appeared Blade" });
            CHECK(arena.StepAndHear() == Heard { "end Blade" });
        }
    }

    TEST_CASE("What an override covers hits nobody") {
        Arena arena;
        Entity hero = arena.Add(MakeSequence(BookWithBlade(8, { 1, 5 }), true));
        AnimInstance& animator = *hero.GetComponent<SpriteAnimatorComponent>().Animator;
        arena.StepAndHear();

        animator.PlayOverride(MakeSequence(BookWithBlade(3, {})));
        SUBCASE("Only covered") {
            arena.UpdateAnimatorsWithoutTextures(4.5f * FrameTime);
            CHECK(arena.StepAndHear() == Heard());
        }
        SUBCASE("Covered, and seen after it") {
            arena.UpdateAnimatorsWithoutTextures(6.5f * FrameTime);
            CHECK(arena.StepAndHear() == Heard { "appeared Blade" });
        }
        CHECK_FALSE(animator.IsOverridePlaying());
    }

    TEST_CASE("A state that follows itself counts from its first frame again") {
        Arena arena;
        Ref<AnimStateMachine> machine = MoveAndSwing(MakeSequence(BookWithBlade(2, { 0 }), true), MakeSequence(BookWithBlade(1, {})));
        machine->AddTransition(Str::Move, Str::Move).AfterSequenceEnds();
        AnimInstance& animator = *arena.Add(machine).GetComponent<SpriteAnimatorComponent>().Animator;
        CHECK(arena.StepAndHear() == Heard { "appeared Blade" });
        arena.UpdateAnimatorsWithoutTextures(1.1f * FrameTime);
        CHECK(arena.StepAndHear() == Heard { "end Blade" });

        arena.UpdateAnimatorsWithoutTextures(FrameTime);
        animator.PlayOverride(MakeSequence(BookWithBlade(3, {})));
        arena.UpdateAnimatorsWithoutTextures(FrameTime);
        CHECK(arena.StepAndHear() == Heard { "appeared Blade" });
    }

    TEST_CASE("An override counts from its first frame when the state under it changes") {
        Arena arena;
        Ref<AnimStateMachine> machine = MoveAndSwing(MakeSequence(BookWithBlade(1, {}), true), MakeSequence(BookWithBlade(1, {}), true));
        machine->AddTransition(Str::Move, Str::Swing).OnTrigger(Str::Swing);
        AnimInstance& animator = *arena.Add(machine).GetComponent<SpriteAnimatorComponent>().Animator;
        arena.StepAndHear();

        animator.PlayOverride(MakeSequence(BookWithBlade(3, { 0 })));
        animator.SetTrigger(Str::Swing);
        arena.UpdateAnimatorsWithoutTextures(2.0f * FrameTime);
        CHECK(animator.GetStateName() == Str::Swing);
        CHECK(arena.StepAndHear() == Heard { "appeared Blade" });
    }

    TEST_CASE("A frame counts when an override ends in the middle of it") {
        Arena arena;
        Ref<Flipbook> book = BookWithBlade(4, { 1 });
        book->SetHoldTicks(1, 2);
        AnimInstance& animator = *arena.Add(MakeSequence(book)).GetComponent<SpriteAnimatorComponent>().Animator;
        arena.StepAndHear();

        animator.PlayOverride(MakeSequence(BookWithBlade(2, {})));
        arena.UpdateAnimatorsWithoutTextures(4.5f * FrameTime);
        CHECK(arena.StepAndHear() == Heard { "appeared Blade" });
    }

    TEST_CASE("A state that is left in the update in which it turns hits nobody in the new direction") {
        Arena arena;
        arena.AddMonster({ -1.0f, 0.0f });

        Ref<AnimSequence> swing = CreateRef<AnimSequence>(4);
        swing->SetFramesPerSecond(1.0f / FrameTime);
        swing->SetDirection(Direction::East, BookWithBlade(3, { 0 }));
        swing->SetDirection(Direction::West, BookWithBlade(3, { 0 }), true);

        Ref<AnimStateMachine> machine = MoveAndSwing(MakeSequence(BookWithBlade(1, {})), swing);
        machine->AddState(Str::Door, Str::Move);
        machine->AddTransition(Str::Move, Str::Swing).AfterSequenceEnds();
        machine->AddTransition(Str::Swing, Str::Door).OnTrigger(Str::Door);

        AnimInstance& animator = *arena.Add(machine).GetComponent<SpriteAnimatorComponent>().Animator;
        animator.SetFacingAngle(Direction::East);
#ifdef THN_PLATFORM_MACOS
        arena.Area->UpdateScriptsAndAnimators(FrameTime);
#else
        arena.UpdateAnimatorsWithoutTextures(FrameTime);
#endif

        Heard heard = { "appeared Blade" };
        SUBCASE("After a step") {
            CHECK(arena.StepAndHear() == heard);
            heard = { "end Blade" };
        }
        SUBCASE("Drawn, but in no step yet") {}

        animator.SetFacingAngle(Direction::West);
        animator.SetTrigger(Str::Door);
        arena.UpdateAnimatorsWithoutTextures(FrameTime);
        CHECK(arena.StepAndHear() == heard);
    }

    TEST_CASE("What was shown before the physics starts over doesn't count") {
        Arena arena;
        arena.Add(MakeSequence(BookWithBlade(5, { 1 })));
        arena.UpdateAnimatorsWithoutTextures(3.0f * FrameTime);

        arena.Area->GetPhysics().Reset();
        CHECK(arena.StepAndHear() == Heard());
    }

    TEST_CASE("A skipped solid shape touches, but only the shown one blocks") {
        Arena arena;
        Ref<Flipbook> closing = BookWithBlade(5, {});
        auto addDoor = [&](uint32_t frame, float left) { closing->AddCollider(frame, { CollisionShape2D::Box({ left, 0.0f }, { 24.0f, 32.0f }), CollisionTags::Solid, Str::Door }); };

        SUBCASE("On one side") {
            addDoor(1, 20.0f);
        }
        SUBCASE("Over the mover, from one side to the other") {
            addDoor(1, 12.0f);
            addDoor(2, 36.0f);
            addDoor(3, 60.0f);
        }
        SUBCASE("The last one stays") {
            addDoor(2, 36.0f);
            addDoor(4, 20.0f);
            arena.Add(MakeSequence(closing));
            arena.UpdateAnimatorsWithoutTextures(4.0f * FrameTime);
            CHECK(arena.StepAndHear() == Heard { "blocked by Door" });
            CHECK(arena.GetMonsterX() == doctest::Approx(1.125f).epsilon(0.02));
            return;
        }

        arena.Add(MakeSequence(closing));
        arena.UpdateAnimatorsWithoutTextures(4.0f * FrameTime);
        CHECK(arena.StepAndHear() == Heard { "blocked by Door" });
        CHECK(arena.GetMonsterX() == 1.0f);
        CHECK(arena.StepAndHear() == Heard { "free of Door" });
    }

    TEST_CASE("A skipped shape of a mover doesn't push it out of a wall") {
        Arena arena;
        Ref<Flipbook> book = BookWithBlade(3, {});
        book->AddCollider(1, { RightOfPicture, CollisionTags::Body });
        Entity hero = arena.Add(MakeSequence(book), { 0.0f, 5.0f });
        hero.AddComponent<MoverComponent2D>();
        hero.AddComponent<NativeScriptComponent>().Bind<TouchListener>();
        Entity wall = arena.Area->CreateEntity("Wall");
        wall.GetComponent<TransformComponent>().Translation = { 1.5f, 5.0f, 0.0f };
        wall.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.3f), CollisionTags::Solid, Str::Door });

        arena.UpdateAnimatorsWithoutTextures(2.0f * FrameTime);
        CHECK(arena.StepAndHear() == Heard { "blocked by Door" });
        CHECK(hero.GetComponent<TransformComponent>().Translation.X == 0.0f);
    }

    TEST_CASE("A question between two steps doesn't end a touch that goes on") {
        Arena arena;
        arena.Add(MakeSequence(BookWithBlade(5, { 1, 3 })));
        CHECK(arena.ShowNextFrame() == Heard { "appeared Blade" });

        arena.UpdateAnimatorsWithoutTextures(FrameTime);
        CHECK(arena.CountBlades() == 0);
        CHECK(arena.ShowNextFrame() == Heard());
        CHECK(arena.ShowNextFrame() == Heard { "end Blade" });
    }
}

TEST_SUITE("Collision events") {
    TEST_CASE("A question between two steps finds what is there, and nothing that is undone is heard") {
        Arena arena;
        Entity hero = arena.Area->CreateEntity("Hero");
        hero.AddComponent<MoverComponent2D>();
        Entity sword = arena.Area->CreateEntity("Sword");
        sword.SetParent(hero);
        sword.GetComponent<TransformComponent>().Translation = { 1.0f, 0.0f, 0.0f };

        const Collider2D blade = { CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.2f), CollisionTags::Trigger, Str::Blade };
        sword.AddComponent<ColliderComponent2D>().Add(blade);
        CHECK(arena.StepAndHear() == Heard { "appeared Blade" });

        SUBCASE("Switched off and on") {
            sword.GetComponent<ColliderComponent2D>().SetEnabled(Str::Blade, false);
            CHECK(arena.CountBlades() == 0);
            sword.GetComponent<ColliderComponent2D>().SetEnabled(Str::Blade, true);
        }
        SUBCASE("The component removed and added again") {
            sword.RemoveComponent<ColliderComponent2D>();
            CHECK(arena.CountBlades() == 0);
            sword.AddComponent<ColliderComponent2D>().Add(blade);
        }
        SUBCASE("Taken off its holder and given back") {
            sword.ClearParent();
            CHECK(arena.CountBlades() == 1);
            sword.SetParent(hero);
        }

        CHECK(arena.CountBlades() == 1);
        CHECK(arena.StepAndHear() == Heard());

        sword.RemoveComponent<ColliderComponent2D>();
        CHECK(arena.StepAndHear() == Heard { "end Blade" });
        sword.AddComponent<ColliderComponent2D>().Add(blade);
        CHECK(arena.StepAndHear() == Heard { "appeared Blade" });
    }

    TEST_CASE("Moved away and back between two steps isn't a teleport") {
        Arena arena;
        Entity trap = arena.Area->CreateEntity("Trap");
        trap.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Circle({ 1.0f, 0.5f }, 0.25f), CollisionTags::Trigger, Str::Blade });
        CHECK(arena.StepAndHear() == Heard());

        trap.GetComponent<TransformComponent>().Translation.X = 9.0f;
        CHECK(arena.CountBlades() == 0);
        trap.GetComponent<TransformComponent>().Translation.X = 0.0f;
        trap.GetComponent<ColliderComponent2D>().SetShape(Str::Blade, CollisionShape2D::Circle({ 1.0f, 0.5f }, 0.4f));
        CHECK(arena.StepAndHear() == Heard { "begin Blade" });
    }

    TEST_CASE("A sword taken off its holder is a new one, also after a question") {
        Arena arena;
        Entity hero = arena.Area->CreateEntity("Hero");
        hero.AddComponent<MoverComponent2D>();
        Entity sword = arena.Area->CreateEntity("Sword");
        sword.SetParent(hero);
        sword.GetComponent<TransformComponent>().Translation = { 1.0f, 0.0f, 0.0f };
        sword.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.2f), CollisionTags::Trigger, Str::Blade });
        CHECK(arena.StepAndHear() == Heard { "appeared Blade" });

        sword.ClearParent();
        CHECK(arena.CountBlades() == 1);
        CHECK(arena.StepAndHear() == Heard { "end Blade", "appeared Blade" });
    }

    TEST_CASE("Two shapes with one name are still the same two when both are back") {
        Arena arena;
        Entity trap = arena.Add(MakeSequence(BookWithBlade(1, { 0 })), { 0.0f, 3.0f });
        trap.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Circle({ 1.0f, -3.0f }, 0.2f), CollisionTags::Trigger, Str::Blade });
        CHECK(arena.StepAndHear() == Heard { "appeared Blade" });

        trap.GetComponent<ColliderComponent2D>().SetEnabled(Str::Blade, false);
        CHECK(arena.CountBlades() == 0);
        trap.GetComponent<SpriteColliderComponent>().Enabled = false;
        CHECK(arena.CountBlades() == 0);

        trap.GetComponent<ColliderComponent2D>().SetEnabled(Str::Blade, true);
        trap.GetComponent<SpriteColliderComponent>().Enabled = true;
        CHECK(arena.CountBlades() == 1);
        CHECK(arena.StepAndHear() == Heard());
    }
}
