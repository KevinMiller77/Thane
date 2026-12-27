#pragma once

#include <variant>
#include <vector>

#include <Core/Ref.h>
#include <Math/AABB2D.h>
#include <Math/Math.h>

namespace Thane {
    class Material;
    class Texture2D;

    struct RecordedQuad {
        Vec3f Position;
        Vec3f Scale;
        Vec3f Rotation;

        Ref<Texture2D> Texture;
        float TilingFactor = 1.0f;
        Mat42f TexCoords;
        AABB2D Limits;

        Vec4f Color;
        int EntityID = -1;
    };

    struct RecordedLine {
        Vec3f From;
        Vec3f To;
        Vec4f Color;
    };

    struct RecordedMaterial {
        Ref<Material> Used;
    };

    struct RecordedClip {
        AABB2D Area;
    };

    struct RecordedClipEnd {};
    struct RecordedLinesEnd {};

    struct RecordedDrawing {
        std::vector<std::variant<RecordedQuad, RecordedLine, RecordedMaterial, RecordedClip, RecordedClipEnd, RecordedLinesEnd>> Steps;
    };
}
