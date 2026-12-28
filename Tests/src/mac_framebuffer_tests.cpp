#include <doctest/doctest.h>

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_MACOS

#include <Metal/Metal.hpp>
#include <Platform/Graphics/Metal/MetalFramebuffer.h>
#include <Platform/Graphics/Metal/MetalRendererAPI.h>

#include "error_log.h"

using namespace Thane;

namespace {
    FramebufferSpecification WindowSized() {
        FramebufferSpecification spec;
        spec.Width = 1600;
        spec.Height = 900;
        spec.Attachments = { FramebufferTextureFormat::RGBA8, FramebufferTextureFormat::RED_INT, FramebufferTextureFormat::Depth };

        return spec;
    }
}

TEST_SUITE("Framebuffer on the Mac") {
    TEST_CASE("A framebuffer gives its memory back") {
        MTL::Device* device = MetalRendererAPI::GetDevice();
        if (!device)
            return;

        FramebufferSpecification spec = WindowSized();
        SUBCASE("One sample") {}
        SUBCASE("Four samples") { spec.Samples = 4; }

        size_t before = device->currentAllocatedSize();
        Ref<Framebuffer> kept = CreateRef<MetalFramebuffer>(spec);
        size_t memoryOfOne = device->currentAllocatedSize() - before;

        for (int i = 0; i < 10; i++)
            CreateRef<MetalFramebuffer>(spec);

        CHECK(device->currentAllocatedSize() < before + memoryOfOne * 2);
    }

    TEST_CASE("A picture after the last one is an error, and nothing is read from there") {
        if (!MetalRendererAPI::GetDevice())
            return;

        const Ref<Framebuffer> framebuffer = CreateRef<MetalFramebuffer>(WindowSized());
        ErrorLog log;
        CHECK(framebuffer->ReadPixel(2, 0, 0) == -1);
        framebuffer->ClearTextureAttachment(2, 1);
        framebuffer->ClearTextureAttachment(2, 1.0f);

        REQUIRE(log.Errors.size() == 3);
        for (const std::string& error : log.Errors)
            CHECK(error.find("out of bounds") != std::string::npos);
    }

    TEST_CASE("The picture of a framebuffer outlives it") {
        MTL::Device* device = MetalRendererAPI::GetDevice();
        if (!device)
            return;

        size_t before = device->currentAllocatedSize();
        Ref<Framebuffer> framebuffer = CreateRef<MetalFramebuffer>(WindowSized());
        Ref<Texture2D> picture = framebuffer->GetColorTexture();
        size_t memoryOfPicture = (size_t)picture->GetWidth() * picture->GetHeight() * 4;

        CHECK(picture->GetEnlarged() == Enlarged::Smooth);

        framebuffer = nullptr;
        CHECK(device->currentAllocatedSize() >= before + memoryOfPicture);
        CHECK(device->currentAllocatedSize() < before + memoryOfPicture * 2);

        picture = nullptr;
        CHECK(device->currentAllocatedSize() < before + memoryOfPicture);
    }
}

#endif
