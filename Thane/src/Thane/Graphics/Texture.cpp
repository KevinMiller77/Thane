#include "Texture.h"

#include <Graphics/Image.h>
#include <Graphics/RendererAPI.h>
#include <Core/PlatformInfo.h>
#ifdef THN_GAPI_OPENGL
#include <Platform/Graphics/GL/GLTexture2D.h>
#include <Platform/Graphics/GL/GLTexture.h>
#endif
#ifdef THN_GAPI_METAL
#include <Platform/Graphics/Metal/MetalTexture2D.h>
#endif

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <algorithm>
#include <limits>

namespace Thane{

    uint32_t Texture::GetBPP(TextureFormat format)
	{
		switch (format)
		{
			case TextureFormat::RGB:    return 3;
			case TextureFormat::RGBA:   return 4;
			default: { LOG_ERR("[Texture][GetBPP] Unknown TextureFormat!\n"); abort(); }
		}
		return 0;
	}

	uint32_t Texture::CalculateMipMapCount(uint32_t width, uint32_t height)
	{
		uint32_t levels = 1;
		while ((width | height) >> levels)
			levels++;

		return levels;
	}
    
    Ref<Texture2D> Texture2D::Create(uint32_t width, uint32_t height)
	{
		switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None:    LOG_ERR("[Texture2D] RendererAPI::None is currently not supported!\n"); return nullptr;
#ifdef THN_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLTexture2D>(width, height);
#endif
#ifdef THN_GAPI_METAL
			case RendererAPI::API::Metal:   return CreateRef<MetalTexture2D>(width, height);
#endif
			default: { LOG_ERR("[Texture2D][Create] Platform is currently not supported!\n"); return nullptr; }
		}

		LOG_ERR("[Texture2D] Unknown RendererAPI!\n");
		return nullptr;
	}

	Ref<Texture2D> Texture2D::Create(const std::string& path)
	{
		return Create(Image::Load(path), path);
	}

	static Ref<Texture2D> CreateFromImage(const Image& image, const std::string& path, bool hasMipMaps)
	{
		switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None:    LOG_ERR("[Texture2D] RendererAPI::None is currently not supported!\n"); return nullptr;
#ifdef THN_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLTexture2D>(image, path, hasMipMaps);
#endif
#ifdef THN_GAPI_METAL
			case RendererAPI::API::Metal:   return CreateRef<MetalTexture2D>(image, path, hasMipMaps);
#endif
			default: { LOG_ERR("[Texture2D][Create] Platform is currently not supported!\n"); return nullptr; }
		}

		LOG_ERR("[Texture2D] Unknown RendererAPI!\n");
		return nullptr;
	}

	Ref<Texture2D> Texture2D::Create(const Image& image, const std::string& path)
	{
		return CreateFromImage(image, path, false);
	}

	Ref<Texture2D> Texture2D::CreateWithMipMaps(const Image& image)
	{
		return CreateFromImage(image, std::string(), true);
	}

	// RGBA, bottom row first, as in an Image. Only for pixels nothing has drawn yet: in Metal, a frame that isn't finished would show the new ones.
	void Texture2D::SetPart(const Recti& part, const std::vector<uint8_t>& pixels)
	{
		if (m_IsDrawnInto)
		{
			LOG_ERR("[Texture2D] The texture of a framebuffer can't be filled, only drawn into\n");
			return;
		}

		constexpr size_t BytesPerPixel = 4;
		if (part.Width <= 0 || part.Height <= 0 || pixels.size() != (size_t)part.Width * part.Height * BytesPerPixel)
		{
			LOG_ERR("[Texture2D] A part of %d x %d pixels can't be made of %zu bytes\n", part.Width, part.Height, pixels.size());
			return;
		}

		if (!part.IsInside((int)GetWidth(), (int)GetHeight()))
		{
			LOG_ERR("[Texture2D] A part of %d x %d pixels at %d, %d is outside a texture of %u x %u\n", part.Width, part.Height, part.Left, part.Bottom, GetWidth(), GetHeight());
			return;
		}

		UploadPart({ m_CornerInWhole.X + part.Left, m_CornerInWhole.Y + part.Bottom, part.Width, part.Height }, pixels.data());
	}

	// In texture coordinates. Smooth sampling stays between the centers of the outer pixels, or it would mix in what lies beside this part of the texture.
	AABB2D Texture2D::GetSampleLimits(float tilingFactor) const
	{
		constexpr float NoLimit = std::numeric_limits<float>::max();
		bool isTiled = tilingFactor != 1.0f;
		if (GetEnlarged() == Enlarged::Sharp || isTiled)
			return { Vec2f(-NoLimit), Vec2f(NoLimit) };

		Mat42f corners = GetTexCoords();
		Vec2f min = { std::min(corners[0].X, corners[2].X), std::min(corners[0].Y, corners[2].Y) };
		Vec2f max = { std::max(corners[0].X, corners[2].X), std::max(corners[0].Y, corners[2].Y) };
		Vec2f halfPixel = { (max.X - min.X) * 0.5f / GetWidth(), (max.Y - min.Y) * 0.5f / GetHeight() };

		return { min + halfPixel, max - halfPixel };
	}

    Ref<TextureCube> TextureCube::Create(TextureFormat format, uint32_t width, uint32_t height)
	{
		switch (RendererAPI::GetAPI())

		{
			case RendererAPI::API::None: return nullptr;
#ifdef THN_GAPI_OPENGL
			case RendererAPI::API::OpenGL: return CreateRef<GLTextureCube>(format, width, height);
#endif
			default: { LOG_ERR("[TextureCube][Create] Platform is not supported!\n"); abort(); }
		}
		LOG_ERR("[TextureCube] Unknown RendererAPI\n");
		return nullptr;
	}

	Ref<TextureCube> TextureCube::Create(const std::string& path)
	{
		return Create(Image::Load(path), path);
	}

	Ref<TextureCube> TextureCube::Create(const Image& cross, const std::string& path)
	{
		switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None: return nullptr;
#ifdef THN_GAPI_OPENGL
			case RendererAPI::API::OpenGL: return CreateRef<GLTextureCube>(cross, path);
#endif
			default: { LOG_ERR("[TextureCube] Not supported by this graphics API yet\n"); return nullptr; }
		}
	}

	bool TextureCube::IsCross(const Image& image)
	{
		return image.Width > 0 && image.Width % 4 == 0 && image.Width / 4 * 3 == image.Height;
	}

	std::vector<uint8_t> TextureCube::CutFace(const Image& cross, uint32_t face)
	{
		constexpr size_t BytesPerPixel = 4;
		constexpr struct { uint32_t Column, Row; } Places[] = { { 2, 1 }, { 0, 1 }, { 1, 0 }, { 1, 2 }, { 1, 1 }, { 3, 1 } };

		uint32_t side = cross.Width / 4;
		std::vector<uint8_t> pixels;
		pixels.reserve(side * side * BytesPerPixel);

		for (uint32_t row = 0; row < side; row++)
		{
			size_t imageRow = cross.Height - 1 - (Places[face].Row * side + row);
			auto start = cross.Pixels.begin() + (imageRow * cross.Width + Places[face].Column * side) * BytesPerPixel;
			pixels.insert(pixels.end(), start, start + side * BytesPerPixel);
		}

		return pixels;
	}


}