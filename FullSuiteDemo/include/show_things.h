#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include <Thane.h>

namespace Demo {
    // Writes down who begins and ends to touch it
    class HearTouches : public Thane::NativeScript {
    public:
        const std::vector<std::string>& GetHeard() const { return m_Heard; }
        void Forget() { m_Heard.clear(); }

    protected:
        void OnContactBegin(const Thane::Contact2D& contact) override;
        void OnContactEnd(const Thane::Contact2D& contact) override;
        void OnOverlapBegin(const Thane::Contact2D& contact) override;
        void OnOverlapEnd(const Thane::Contact2D& contact) override;

    private:
        std::vector<std::string> m_Heard;
    };

    // Counts what its animation tells
    class HearNotifies : public Thane::NativeScript {
    public:
        int GetCount(const std::string& name) const;
        void Forget() { m_Counts.clear(); }

    protected:
        void OnNotify(const std::string& name) override;

    private:
        std::map<std::string, int> m_Counts;
    };

    // Goes where the action Go points
    class WalkByAction : public Thane::NativeScript {
    protected:
        void OnUpdate(float ts) override;
    };

    // Puts the guest beside the door, and as many crates into the room as were asked for
    class PrepareRoom : public Thane::NativeScript {
    protected:
        void OnCreate() override;
        void OnUpdate(float ts) override;
    };

    // Flies straight on, and back from whatever it hits
    class BounceOff : public Thane::NativeScript {
    public:
        int GetBounces() const { return m_Bounces; }

    protected:
        void OnCreate() override;
        void OnContactBegin(const Thane::Contact2D& contact) override;

    private:
        Thane::Vec2f m_Velocity;
        int m_Bounces = 0;
    };

    // A coin for the first who walks over it
    class GiveGold : public Thane::NativeScript {
    protected:
        void OnOverlapBegin(const Thane::Contact2D& contact) override;
    };

    // Puts 1000 things into the room, and sends the two on their way
    class FillRoom : public Thane::NativeScript {
    public:
        int GetGoldAtStart() const { return m_GoldAtStart; }
        int GetRounds() const { return m_Rounds; }
        int GetStarsDone() const { return m_StarsDone; }
        int GetTicks() const { return m_Ticks; }

    protected:
        void OnCreate() override;
        void OnUpdate(float ts) override;

    private:
        std::vector<Thane::Vec2f> AddCoins();
        void AddBalls(const std::vector<Thane::Vec2f>& coins);
        void AddStars();

        std::map<std::string, Thane::Vec2f> m_LastPlaces;
        int m_GoldAtStart = 0;
        int m_Rounds = 0;
        int m_StarsDone = 0;
        int m_Ticks = 0;
    };

    void RegisterShowThings();

    bool IsNear(float value, float wanted, float by = 0.03f);
    bool IsNear(const Thane::Vec2f& value, const Thane::Vec2f& wanted, float by = 0.03f);

    Thane::AnimInstance& GetAnimator(const std::string& name);

    void SetWords(const std::string& name, const Thane::Text& words);
    std::string GetWords(const std::string& name);

    void SetVelocity(const std::string& name, const Thane::Vec2f& velocity);
    std::vector<std::string> GetHeard(const std::string& name);
    bool HasHeard(const std::string& name, const std::vector<std::string>& wanted);

    bool MakesFiles();
    std::string GetMadePath(const std::string& file);
    std::filesystem::path GetMadeFile(const std::string& file);
    void RemoveMadeFiles();
}
