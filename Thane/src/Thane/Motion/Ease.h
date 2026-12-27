#pragma once

#include <optional>
#include <string>
#include <vector>

#include <Core/ThaneInternal.h>
#include <Scene/OwnedFunction.h>

namespace YAML {
    class Node;
}

namespace Thane {
    class Ease {
    public:
        static const Ease Linear;

        static const Ease InSine, OutSine, InOutSine;
        static const Ease InQuad, OutQuad, InOutQuad;
        static const Ease InCubic, OutCubic, InOutCubic;
        static const Ease InQuart, OutQuart, InOutQuart;
        static const Ease InExpo, OutExpo, InOutExpo;

        static const Ease InBack, OutBack, InOutBack;
        static const Ease InElastic, OutElastic, InOutElastic;
        static const Ease InBounce, OutBounce, InOutBounce;

        static Ease Steps(int count);
        static Ease Register(const std::string& name, const OwnedFunction<float(float)>& function);

        constexpr Ease() = default;

        bool operator==(const Ease& other) const = default;

        void Save(YAML::Node& data) const;
        void Load(const YAML::Node& data);

    THANE_INTERNAL:
        static void ForgetFunctions();

        float Apply(float part) const;

    private:
        enum class Shape { Linear, Sine, Quad, Cubic, Quart, Expo, Back, Elastic, Bounce, Steps, Registered };
        enum class Way { None, In, Out, InOut };

        constexpr Ease(Shape shape, Way way, int number = 0) : m_Shape(shape), m_Way(way), m_Number(number) {}

        static std::vector<Ease> GetNamed();
        static std::optional<Ease> Find(const std::string& name);

        std::string GetName() const;
        float ApplyIn(float part) const;

        Shape m_Shape = Shape::Linear;
        Way m_Way = Way::None;
        int m_Number = 0;
    };

    inline constexpr Ease Ease::Linear       {};

    inline constexpr Ease Ease::InSine       { Shape::Sine,    Way::In    };
    inline constexpr Ease Ease::OutSine      { Shape::Sine,    Way::Out   };
    inline constexpr Ease Ease::InOutSine    { Shape::Sine,    Way::InOut };
    inline constexpr Ease Ease::InQuad       { Shape::Quad,    Way::In    };
    inline constexpr Ease Ease::OutQuad      { Shape::Quad,    Way::Out   };
    inline constexpr Ease Ease::InOutQuad    { Shape::Quad,    Way::InOut };
    inline constexpr Ease Ease::InCubic      { Shape::Cubic,   Way::In    };
    inline constexpr Ease Ease::OutCubic     { Shape::Cubic,   Way::Out   };
    inline constexpr Ease Ease::InOutCubic   { Shape::Cubic,   Way::InOut };
    inline constexpr Ease Ease::InQuart      { Shape::Quart,   Way::In    };
    inline constexpr Ease Ease::OutQuart     { Shape::Quart,   Way::Out   };
    inline constexpr Ease Ease::InOutQuart   { Shape::Quart,   Way::InOut };
    inline constexpr Ease Ease::InExpo       { Shape::Expo,    Way::In    };
    inline constexpr Ease Ease::OutExpo      { Shape::Expo,    Way::Out   };
    inline constexpr Ease Ease::InOutExpo    { Shape::Expo,    Way::InOut };
    inline constexpr Ease Ease::InBack       { Shape::Back,    Way::In    };
    inline constexpr Ease Ease::OutBack      { Shape::Back,    Way::Out   };
    inline constexpr Ease Ease::InOutBack    { Shape::Back,    Way::InOut };
    inline constexpr Ease Ease::InElastic    { Shape::Elastic, Way::In    };
    inline constexpr Ease Ease::OutElastic   { Shape::Elastic, Way::Out   };
    inline constexpr Ease Ease::InOutElastic { Shape::Elastic, Way::InOut };
    inline constexpr Ease Ease::InBounce     { Shape::Bounce,  Way::In    };
    inline constexpr Ease Ease::OutBounce    { Shape::Bounce,  Way::Out   };
    inline constexpr Ease Ease::InOutBounce  { Shape::Bounce,  Way::InOut };
}
