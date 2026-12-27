#include "GLTexture2D.h"

#include <Thane_pch.h>
#include <glad/glad.h>
#include <Graphics/Image.h>
#include <Utils/Logging.h>

namespace Thane{
    GLTexture2D::GLTexture2D(uint32_t width, uint32_t height)
		: Width(width), Height(height)
	{
		THN_PROFILE_FUNCTION();
		Allocate(1);
	}

	GLTexture2D::GLTexture2D(const Image& image, const std::string& path, bool hasMipMaps)
		: Path(path), Width(image.Width), Height(image.Height)
	{
		THN_PROFILE_FUNCTION();
		m_Valid = image.Loaded;

		uint32_t levels = hasMipMaps ? CalculateMipMapCount(Width, Height) : 1;
		Allocate(levels);
		SetData(image.Pixels.data(), (uint32_t)image.Pixels.size());

		Image smaller = image;
		for (uint32_t level = 1; level < levels; level++)
		{
			smaller = smaller.ShrinkToHalf();
			glTextureSubImage2D(*ID, level, 0, 0, smaller.Width, smaller.Height, GL_RGBA, GL_UNSIGNED_BYTE, smaller.Pixels.data());
		}
	}

	GLTexture2D::GLTexture2D(const GLTexture2D& parent, uint32_t width, uint32_t height, const Mat42f& textureCoords)
		: Path(parent.Path), Width(width), Height(height), ID(parent.ID), TextureCoords(textureCoords)
	{
		m_Valid = parent.m_Valid;
		m_IsDrawnInto = parent.m_IsDrawnInto;
		m_Enlarged = parent.m_Enlarged;
	}

	GLTexture2D::GLTexture2D(uint32_t id, uint32_t width, uint32_t height)
		: Width(width), Height(height), ID(CreateRef<uint32_t>(id))
	{
		m_IsDrawnInto = true;
		*m_Enlarged = Enlarged::Smooth;
	}

	void GLTexture2D::Allocate(uint32_t levels)
	{
		ID = Ref<uint32_t>(new uint32_t(0), [](uint32_t* id) {
			glDeleteTextures(1, id);
			delete id;
		});

		glCreateTextures(GL_TEXTURE_2D, 1, ID.get());
		glTextureStorage2D(*ID, levels, GL_RGBA8, Width, Height);

		int widthInMemory = 0;
		glGetTextureLevelParameteriv(*ID, 0, GL_TEXTURE_WIDTH, &widthInMemory);
		if (widthInMemory == 0)
		{
			m_Valid = false;
			LOG_ERR("[GL][Texture2D] Failed to allocate texture!\n");
		}

		glTextureParameteri(*ID, GL_TEXTURE_MIN_FILTER, levels > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
		glTextureParameteri(*ID, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

		glTextureParameteri(*ID, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTextureParameteri(*ID, GL_TEXTURE_WRAP_T, GL_REPEAT);
	}

	void GLTexture2D::SetData(const void* data, uint32_t size)
	{
		THN_PROFILE_FUNCTION();
		constexpr uint32_t bytesPerPixel = 4;
		if (size != Width * Height * bytesPerPixel)
		{
			LOG_ERR("[GL][Texture2D] Data must be entire texture!\n");
			return;
		}

		glTextureSubImage2D(*ID, 0, 0, 0, Width, Height, GL_RGBA, GL_UNSIGNED_BYTE, data);
	}

	void GLTexture2D::UploadPart(const Recti& part, const uint8_t* pixels)
	{
		THN_PROFILE_FUNCTION();
		glTextureSubImage2D(*ID, 0, part.Left, part.Bottom, part.Width, part.Height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	}

	void GLTexture2D::Bind(uint32_t slot) const
	{
		glBindTextureUnit(slot, *ID);
	}

	void GLTexture2D::SetEnlarged(Enlarged enlarged)
	{
		Texture2D::SetEnlarged(enlarged);
		glTextureParameteri(*ID, GL_TEXTURE_MAG_FILTER, enlarged == Enlarged::Smooth ? GL_LINEAR : GL_NEAREST);
	}

	//	Pixel counts in
	Ref<Texture2D> GLTexture2D::GetSubTexture(int xPosPixels, int yPosPixels, int xSizePixels, int ySizePixels)
	{
		float w = (float)Width;
		float h = (float)Height;

		Vec2f botL = { (float)(xPosPixels) 				 / w ,  (yPosPixels) / h };  // 0, 1
		Vec2f botR = { (float)(xPosPixels + xSizePixels) / w , (yPosPixels)	/ h	};  //  1, 1
		Vec2f topL = { (float)(xPosPixels) 				 / w , (yPosPixels + ySizePixels) / h	}; // 0, 0
		Vec2f topR = { (float)(xPosPixels + xSizePixels) / w , (yPosPixels + ySizePixels) / h 	};  // 1 0

		Mat42f out = { botL, botR, topR, topL};

		Ref<GLTexture2D> part = CreateRef<GLTexture2D>(*this, xSizePixels, ySizePixels, out);
		part->m_CornerInWhole = m_CornerInWhole + Vec2i(xPosPixels, yPosPixels);

		return part;
	}
}