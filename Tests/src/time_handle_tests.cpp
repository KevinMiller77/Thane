#include <doctest/doctest.h>

#include <functional>
#include <memory>

#include <Motion/TimeHandle.h>
#include <Motion/TimedTask.h>

using namespace Thane;

namespace {
    class FourSeconds : public TimedTask {
    public:
        FourSeconds() : TimedTask(nullptr) {}

        float GetProgress() const override { return Passed / 4.0f; }
        float GetSecondsLeft() const override { return 4.0f - Passed; }

        float Passed = 1.0f;
        int Finished = 0;
        std::function<void()> OnDone;

    protected:
        void RunToEnd() override {
            Passed = 4.0f;
            Finished++;
            if (OnDone)
                OnDone();
        }
    };
}

TEST_SUITE("Time handle") {
    TEST_CASE("It says how far something is, and can end it, but only once") {
        const Ref<FourSeconds> task = CreateRef<FourSeconds>();
        TimeHandle handle(task);
        CHECK(handle.IsRunning());
        CHECK(handle.GetProgress() == 0.25f);
        CHECK(handle.GetSecondsLeft() == 3.0f);

        SUBCASE("Stopped, it stays where it was") {
            handle.Stop();
            handle.Finish();
            CHECK(handle.GetProgress() == 0.25f);
            CHECK(task->Finished == 0);
        }

        SUBCASE("Finished, it is at its end") {
            handle.Finish();
            handle.Finish();
            CHECK(handle.GetProgress() == 1.0f);
            CHECK(task->Finished == 1);
        }

        CHECK_FALSE(handle.IsRunning());
        CHECK(handle.GetSecondsLeft() == 0.0f);
    }

    TEST_CASE("What runs at the end can use the handle") {
        Ref<FourSeconds> task = CreateRef<FourSeconds>();
        TimeHandle handle(task);

        SUBCASE("Finished once more, it still ends only once") {
            task->OnDone = [&] { handle.Finish(); };
            handle.Finish();
            CHECK(task->Finished == 1);
            CHECK_FALSE(handle.IsRunning());
        }

        SUBCASE("It runs until its end is over, unless it is stopped there") {
            task->OnDone = [&] {
                CHECK(handle.IsRunning());
                handle.Stop();
                CHECK_FALSE(handle.IsRunning());
            };
            handle.Finish();
            CHECK(task->Finished == 1);
        }

        SUBCASE("Replaced, the old one is kept until it is through") {
            const std::weak_ptr<FourSeconds> old = task;
            const Ref<FourSeconds> next = CreateRef<FourSeconds>();
            task->OnDone = [&] {
                handle = TimeHandle(next);
                CHECK_FALSE(old.expired());
            };
            task = nullptr;

            handle.Finish();
            CHECK(old.expired());
            CHECK(handle.IsRunning());
        }
    }

    TEST_CASE("Thrown away or replaced, it ends nothing, and a copy is for the same thing") {
        const Ref<FourSeconds> task = CreateRef<FourSeconds>();
        TimeHandle handle(task);
        TimeHandle copy = handle;
        handle = {};
        CHECK(copy.IsRunning());

        copy.Stop();
        CHECK_FALSE(TimeHandle(task).IsRunning());
    }

    TEST_CASE("An empty one is safe") {
        TimeHandle handle;
        handle.Stop();
        handle.Finish();
        CHECK_FALSE(handle.IsRunning());
        CHECK(handle.GetProgress() == 0.0f);
        CHECK(handle.GetSecondsLeft() == 0.0f);
    }
}
