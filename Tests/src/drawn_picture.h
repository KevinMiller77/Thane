#pragma once

#include <doctest/doctest.h>

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_MACOS

#include <chrono>
#include <cstdint>
#include <functional>
#include <thread>

#include <Metal/Metal.hpp>

#include <Graphics/Renderer.h>
#include <Graphics/Renderer2D.h>
#include <Platform/Graphics/Metal/MetalContext.h>
#include <Platform/Graphics/Metal/MetalFramebuffer.h>
#include <Platform/Graphics/Metal/MetalRendererAPI.h>

class DrawnPicture {
public:
    static bool CanDraw() { return Thane::MetalRendererAPI::GetDevice() != nullptr; }

    DrawnPicture(uint32_t width, uint32_t height, const std::function<void()>& draw) : m_Picture(width, height) {
        Thane::Renderer::Init(CreateRef<Thane::MetalContext>(nullptr));
        Thane::Renderer2D::BeginFrame();
        Draw(m_Picture, draw);

        Target copy(1, 1);
        Draw(copy, [&] { Thane::Renderer2D::DrawQuad(Thane::Vec2f(0.5f, 0.5f), Thane::Vec3f(1.0f), Thane::Vec3f(), m_Picture.GetColorTexture()); });
        WaitUntilDrawn(copy);

        Thane::Renderer::Shutdown();
    }

    Thane::Vec4f GetColor(int x, int y) {
        const uint32_t pixel = (uint32_t)m_Picture.ReadPixel(0, x, y);
        const auto part = [&](int shift) { return (float)((pixel >> shift) & 0xff) / 255.0f; };

        return { part(16), part(8), part(0), part(24) };
    }

private:
    struct Target : Thane::MetalFramebuffer {
        Target(uint32_t width, uint32_t height) : MetalFramebuffer(Describe(width, height)) {}

        static Thane::FramebufferSpecification Describe(uint32_t width, uint32_t height) {
            Thane::FramebufferSpecification spec;
            spec.Width = width;
            spec.Height = height;
            spec.Attachments = { Thane::FramebufferTextureFormat::RGBA8, Thane::FramebufferTextureFormat::RED_INT, Thane::FramebufferTextureFormat::Depth };
            spec.ClearColor = { 0.0f, 0.0f, 0.0f, 1.0f };

            return spec;
        }
    };

    static void Draw(Target& target, const std::function<void()>& draw) {
        const float width = (float)target.GetSpecification().Width, height = (float)target.GetSpecification().Height;
        target.Bind();
        Thane::Renderer2D::BeginScene(Thane::Mat4f::orthographic(0.0f, width, height, 0.0f, -1.0f, 1.0f), false);
        draw();
        Thane::Renderer2D::EndScene();
        target.Unbind();
    }

    static void WaitUntilDrawn(Target& copy) {
        for (int i = 0; i < 2000 && copy.ReadPixel(0, 0, 0) == 0; i++)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));

        REQUIRE(copy.ReadPixel(0, 0, 0) != 0);
    }

    Target m_Picture;
};

#endif
