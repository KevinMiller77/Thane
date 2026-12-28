#include "Renderer2D.h"
#include <Graphics/ShaderNames.h>
#include <Core/Application.h>
#include <Core/EngineAssets.h>
#include <Debugging/Instrumentor.h>
#include <Graphics/Renderer.h>
#include <Graphics/RendererConfig.h>
#include <Prompts/InputPrompts.h>

#include <set>
#include <utility>

namespace Thane{
	static Renderer2DData s_2DData;

	// Made only while somebody records, because this is asked for every letter of the game
	template<typename Make>
	static void RecordStep(const Make& makeStep)
	{
		if (s_2DData.Recording)
			s_2DData.Recording->Steps.push_back(makeStep());
	}

	static Vec4f PackLimits(const AABB2D& limits)
	{
		return { limits.Min.X, limits.Min.Y, limits.Max.X, limits.Max.Y };
	}

	static Ref<Pipeline> CreateAlphaPipeline(const Ref<Shader>& shader, const BufferLayout& layout, bool depthTest)
	{
		PipelineSpecification spec;
		spec.Shader = shader;
		spec.Layout = layout;
		spec.Blend = BlendMode::Alpha;
		spec.DepthTest = depthTest;
		spec.DepthWrite = false;

		return Pipeline::Create(spec);
	}

	void Renderer2D::ReloadShaders()
	{
		// TexQuad
		s_2DData.TextureShader->Reload(true);
		s_2DData.TextureShader->Bind();

		// Tex samplers
		int32_t samplers[s_2DData.MaxTextureSlots];
		for (uint32_t i = 0; i < s_2DData.MaxTextureSlots; i++) {
			samplers[i] = i;
		}
		
		// Line
		s_2DData.LineShader->Reload(true);
	}

	void Renderer2D::Init()
	{
		/*

			Quad setup

		*/

		// Init a vertex array defining the buffer layour and index buffer
		s_2DData.QuadVertexArray = VertexArray::Create();
		s_2DData.QuadVertexBuffer = VertexBuffer::Create(s_2DData.MaxQuadVertices * sizeof(QuadVertex));
		s_2DData.QuadVertexBuffer->SetLayout({
			{ ShaderDataType::Float3, "Translation" },
            { ShaderDataType::Float3, "Rotation" },
            { ShaderDataType::Float3, "Scale" },
            { ShaderDataType::Float4, "QuadIndexPos" },

			{ ShaderDataType::Float4, "Color" },
			{ ShaderDataType::Float2, "TexCoord" },
			{ ShaderDataType::Float, "TexIndex" },
			{ ShaderDataType::Float, "TilingFactor" },
            { ShaderDataType::Int, "EntityID" },
			{ ShaderDataType::Float4, "TexLimits" },
			{ ShaderDataType::Float, "Smooth" }
		});
		s_2DData.QuadVertexArray->AddVertexBuffer(s_2DData.QuadVertexBuffer);
		s_2DData.QuadVertexBufferBase = new QuadVertex[s_2DData.MaxQuadVertices];

		uint32_t* quadIndices = new uint32_t[s_2DData.MaxQuadIndices];
		uint32_t offset = 0;
		for (uint32_t i = 0; i < s_2DData.MaxQuadIndices; i += 6)
		{
			quadIndices[i + 0] = offset + 0;
			quadIndices[i + 1] = offset + 1;
			quadIndices[i + 2] = offset + 2;

			quadIndices[i + 3] = offset + 2;
			quadIndices[i + 4] = offset + 3;
			quadIndices[i + 5] = offset + 0;

			offset += 4;
		}

		s_2DData.QuadIndexBuffer = IndexBuffer::Create(quadIndices, s_2DData.MaxQuadIndices);
		s_2DData.QuadVertexArray->SetIndexBuffer(s_2DData.QuadIndexBuffer);
		delete[] quadIndices;

		// Create or get the TexQuad shader for rendering Quads
		if (s_2DData.TextureShader == nullptr) {
			s_2DData.TextureShader = Shader::Create(EngineAssets::Path(ShaderPaths::TexQuad));
		} else {
			s_2DData.TextureShader = Renderer::GetShaderLibrary()->Get(ShaderNames::TexQuad);
		}
		assert((s_2DData.TextureShader));

		for (int depthTest = 0; depthTest < 2; depthTest++)
			s_2DData.QuadPipelines[depthTest] = CreateAlphaPipeline(s_2DData.TextureShader, s_2DData.QuadVertexBuffer->GetLayout(), depthTest);

		// Setup a blank white texture to be used with flat color quads
		s_2DData.WhiteTexture = Texture2D::Create(1, 1);
		uint32_t whiteTextureData = 0xffffffff;
		s_2DData.WhiteTexture->SetData(&whiteTextureData, sizeof(uint32_t));

		// Set first texture slot to 0
		s_2DData.TextureSlots[0] = s_2DData.WhiteTexture;

		// Setup a reusable quad vertex positions map
		s_2DData.QuadVertexPositions[0] = { -0.5f, -0.5f, 0.0f, 1.0f };
		s_2DData.QuadVertexPositions[1] = {  0.5f, -0.5f, 0.0f, 1.0f };
		s_2DData.QuadVertexPositions[2] = {  0.5f,  0.5f, 0.0f, 1.0f };
		s_2DData.QuadVertexPositions[3] = { -0.5f,  0.5f, 0.0f, 1.0f };

		/*

			Setup line

		 */

		// Create a vertex array for the line renderer
		s_2DData.LineVertexArray = VertexArray::Create();
			
		s_2DData.LineVertexBuffer = VertexBuffer::Create(s_2DData.MaxLineVertices * sizeof(LineVertex));
		s_2DData.LineVertexBuffer->SetLayout({
			{ ShaderDataType::Float3, "Position" },
			{ ShaderDataType::Float4, "Color" },
		});
		s_2DData.LineVertexArray->AddVertexBuffer(s_2DData.LineVertexBuffer);

		s_2DData.LineVertexBufferBase = new LineVertex[s_2DData.MaxLineVertices];

		uint32_t* lineIndicies = new uint32_t[s_2DData.MaxLineIndices];
		for (uint32_t i = 0; i < s_2DData.MaxLineIndices; i++)
		{
			lineIndicies[i] = i;
		}
		s_2DData.LineIndexBuffer = IndexBuffer::Create(lineIndicies, s_2DData.MaxLineIndices);
		s_2DData.LineVertexArray->SetIndexBuffer(s_2DData.LineIndexBuffer);
		delete[] lineIndicies;

		if (s_2DData.LineShader == nullptr) {
			s_2DData.LineShader = Shader::Create(EngineAssets::Path(ShaderPaths::Line));
		} else {
			s_2DData.LineShader = Renderer::GetShaderLibrary()->Get(ShaderNames::Line);
		}

		for (int depthTest = 0; depthTest < 2; depthTest++)
			s_2DData.LinePipelines[depthTest] = CreateAlphaPipeline(s_2DData.LineShader, s_2DData.LineVertexBuffer->GetLayout(), depthTest);
	}

	void Renderer2D::Shutdown()
	{
		delete[] s_2DData.QuadVertexBufferBase;
		delete[] s_2DData.LineVertexBufferBase;

		s_2DData = Renderer2DData();
	}

	// Once per frame: earlier passes' vertices may not be read by the GPU yet
	void Renderer2D::BeginFrame()
	{
		ResetQuads();

		s_2DData.LineVertexBuffer->SwapMemory();
		s_2DData.LineBatchStart = 0;
		s_2DData.LineVertexBufferPtr = s_2DData.LineVertexBufferBase;
	}

	void Renderer2D::BeginScene(const Mat4f& viewProj, bool depthTest)
	{
		DropOpenClips();
		ResetStats();
		s_2DData.CurrentMaterial = nullptr;
		s_2DData.Opacity = 1.0f;

		s_2DData.DepthTest = depthTest;
		s_2DData.viewProj = RendererConfig::ToClipSpace(viewProj);
		s_2DData.SeenArea = SeenArea2D(viewProj);

		s_2DData.TextureShader->SetUniformBuffer(ShaderUniforms::Camera, s_2DData.viewProj.elements, sizeof(Mat4f));

		s_2DData.TextureSlotIndex = 1;
	}

	void Renderer2D::EndScene()
	{
		FlushQuads();
		FlushLines();
		DropOpenClips();
	}

	const SeenArea2D& Renderer2D::GetSeenArea()
	{
		return s_2DData.SeenArea;
	}

	// What is drawn until PopClip is cut at the area, which is in the units of what is drawn. One inside another cuts at both.
	void Renderer2D::PushClip(const AABB2D& area)
	{
		RecordStep([&] { return RecordedClip { area }; });
		s_2DData.Clips.Push(ClipStack::ProjectToTarget(area, s_2DData.viewProj));
		UseCurrentClip();
	}

	void Renderer2D::PopClip()
	{
		RecordStep([] { return RecordedClipEnd(); });
		if (!s_2DData.Clips.Pop())
		{
			static bool s_IsReported = false;
			if (!std::exchange(s_IsReported, true))
				LOG_ERR("[Renderer2D] PopClip without a PushClip before it. This is only said once\n");

			return;
		}

		UseCurrentClip();
	}

	// For all that is drawn until it is set again, or until the next scene begins
	void Renderer2D::SetOpacity(float opacity)
	{
		s_2DData.Opacity = std::clamp(opacity, 0.0f, 1.0f);
	}

	float Renderer2D::GetOpacity()
	{
		return s_2DData.Opacity;
	}

	static Vec4f Fade(const Vec4f& color)
	{
		return { color.X, color.Y, color.Z, color.W * s_2DData.Opacity };
	}

	// What waits in the batches was drawn before the clip changed, so it goes first.
	void Renderer2D::UseCurrentClip()
	{
		FlushQuads();
		FlushLines();

		RendererConfig::SetClip(s_2DData.Clips.GetCurrent());
	}

	void Renderer2D::DropOpenClips()
	{
		if (s_2DData.Clips.GetCount() == 0)
			return;

		static bool s_IsReported = false;
		if (!std::exchange(s_IsReported, true))
			LOG_ERR("[Renderer2D] %zu PushClip without a PopClip. They end with the scene. This is only said once\n", s_2DData.Clips.GetCount());

		s_2DData.Clips.Clear();
		RendererConfig::SetClip(std::nullopt);
	}

	// In window points from the bottom left, over everything drawn before
	void Renderer2D::DrawOnScreen(const std::function<void(const Vec2f& screenSize)>& draw)
	{
		const Ref<Window> window = Application::Get()->GetWindow();
		Vec2f screenSize = { (float)window->GetWidth(), (float)window->GetHeight() };

		DrawOnScreen(screenSize, [&] { draw(screenSize); });
	}

	// The whole window, in units of which it has this many
	void Renderer2D::DrawOnScreen(const Vec2f& size, const std::function<void()>& draw)
	{
		RendererConfig::BeginMainPass(false, {});
		BeginScene(Mat4f::orthographic(0.0f, size.X, size.Y, 0.0f, -1.0f, 1.0f), false);
		draw();
		EndScene();
		RendererConfig::EndMainPass();
	}

	// Drawn as always, and kept so that it can be drawn again when what drew it is gone. What was drawn before it may have left a material set, and it has that too
	void Renderer2D::Record(RecordedDrawing& into, const std::function<void()>& draw)
	{
		into.Steps.clear();
		RecordedDrawing* const around = std::exchange(s_2DData.Recording, &into);
		RecordStep([] { return RecordedMaterial { s_2DData.CurrentMaterial }; });
		draw();
		s_2DData.Recording = around;
	}

	// The colors are as they were drawn, so the opacity is on top of the one they had then. It can also be above 1. The material is the one from before again
	void Renderer2D::DrawRecorded(const RecordedDrawing& drawing, const Vec2f& offset, float opacity)
	{
		const Ref<Material> before = s_2DData.CurrentMaterial;
		const Vec3f moved = { offset.X, offset.Y, 0.0f };
		const auto fade = [&](const Vec4f& color) { return Vec4f(color.X, color.Y, color.Z, std::min(color.W * opacity, 1.0f)); };

		for (const auto& step : drawing.Steps)
		{
			if (const auto* quad = std::get_if<RecordedQuad>(&step))
			{
				if (quad->Texture)
					AddQuad(quad->Position + moved, quad->Scale, quad->Rotation, quad->Texture, quad->TilingFactor, quad->TexCoords, quad->Limits, fade(quad->Color), quad->EntityID);
				else
					DrawQuad(quad->Position + moved, quad->Scale, quad->Rotation, fade(quad->Color), quad->EntityID);
			}
			else if (const auto* line = std::get_if<RecordedLine>(&step))
				DrawLine(line->From + moved, line->To + moved, fade(line->Color));
			else if (const auto* material = std::get_if<RecordedMaterial>(&step))
				SetMaterial(material->Used);
			else if (const auto* clip = std::get_if<RecordedClip>(&step))
				PushClip(clip->Area.GetMoved(offset));
			else if (std::holds_alternative<RecordedClipEnd>(step))
				PopClip();
			else
				DrawWaitingLines();
		}

		SetMaterial(before);
	}

	void Renderer2D::FlushLines()
	{
		uint32_t vertexCount = (uint32_t)(s_2DData.LineVertexBufferPtr - s_2DData.LineVertexBufferBase);
		uint32_t batchVertexCount = vertexCount - s_2DData.LineBatchStart;
		if (batchVertexCount == 0)
			return;

		const LineVertex* batch = s_2DData.LineVertexBufferBase + s_2DData.LineBatchStart;
		s_2DData.LineVertexBuffer->SetData(batch, batchVertexCount * sizeof(LineVertex), s_2DData.LineBatchStart * sizeof(LineVertex));

		s_2DData.LinePipelines[s_2DData.DepthTest]->Bind();
		s_2DData.LineShader->SetUniformBuffer(ShaderUniforms::Camera, s_2DData.viewProj.elements, sizeof(Mat4f));
		s_2DData.LineVertexArray->Bind();

		RendererConfig::DrawElementsBaseVertex(PrimativeType::LINES, batchVertexCount, PrimativeDataType::UNSIGNED_INT, 0, s_2DData.LineBatchStart);
		s_2DData.Stats.DrawCalls++;

		s_2DData.LineBatchStart = vertexCount;
	}

	// Lines are only drawn at the end, over all quads. After this, what comes next lies over them
	void Renderer2D::DrawWaitingLines()
	{
		RecordStep([] { return RecordedLinesEnd(); });
		const size_t vertexCount = s_2DData.LineVertexBufferPtr - s_2DData.LineVertexBufferBase;
		if (vertexCount == s_2DData.LineBatchStart)
			return;

		FlushQuads();
		FlushLines();
	}

	void Renderer2D::FlushQuads()
	{
		uint32_t vertexCount = (uint32_t)(s_2DData.QuadVertexBufferPtr - s_2DData.QuadVertexBufferBase);
		uint32_t batchVertexCount = vertexCount - s_2DData.QuadBatchStart;
		if (batchVertexCount == 0)
			return;

		const QuadVertex* batch = s_2DData.QuadVertexBufferBase + s_2DData.QuadBatchStart;
		s_2DData.QuadVertexBuffer->SetData(batch, batchVertexCount * sizeof(QuadVertex), s_2DData.QuadBatchStart * sizeof(QuadVertex));

		Ref<Shader> shader = s_2DData.TextureShader;
		if (s_2DData.CurrentMaterial) {
			shader = s_2DData.CurrentMaterial->GetShader();
			GetMaterialPipeline(shader)->Bind();
		} else {
			s_2DData.QuadPipelines[s_2DData.DepthTest]->Bind();
		}

		// A material shader may have reused the camera's slot
		if (shader->HasUniformBuffer(ShaderUniforms::Camera))
			shader->SetUniformBuffer(ShaderUniforms::Camera, s_2DData.viewProj.elements, sizeof(Vec4f) * 4);

		Renderer::BindTimes(shader);

		if (s_2DData.CurrentMaterial)
			s_2DData.CurrentMaterial->Bind();

		for (uint32_t i = 0; i < s_2DData.TextureSlotIndex; i++)
			s_2DData.TextureSlots[i]->Bind(i);

		for (uint32_t i = s_2DData.TextureSlotIndex; i < s_2DData.MaxTextureSlots; i++)
			s_2DData.WhiteTexture->Bind(i);

		s_2DData.QuadVertexArray->Bind();

		RendererConfig::DrawElementsBaseVertex(PrimativeType::TRIANGLES, batchVertexCount / 4 * 6, PrimativeDataType::UNSIGNED_INT, 0, s_2DData.QuadBatchStart);
		s_2DData.Stats.DrawCalls++;

		s_2DData.QuadBatchStart = vertexCount;
		s_2DData.TextureSlotIndex = 1;
	}

	void Renderer2D::SetMaterial(const Ref<Material>& material)
	{
		Ref<Material> usable = material && material->GetShader() ? material : nullptr;
		if (usable == s_2DData.CurrentMaterial)
			return;

		RecordStep([&] { return RecordedMaterial { usable }; });
		FlushQuads();
		s_2DData.CurrentMaterial = usable;
	}

	void Renderer2D::DrawString(const std::string& text, const Ref<Font>& font, const Vec3f& position, float size, const Vec4f& color, int entityID)
	{
		TextParams params;
		params.Size = size;
		params.Color = color;
		DrawString(text, font, position, params, entityID);
	}

	void Renderer2D::DrawString(const std::string& text, const Ref<Font>& font, const Vec3f& position, const TextParams& params, int entityID, const Vec3f& rotation)
	{
		if (font)
			DrawString(LayoutText(text, *font, params), position, entityID, rotation);
	}

	void Renderer2D::DrawString(const TextLayout& layout, const Vec3f& position, int entityID, const Vec3f& rotation, size_t shownLetters)
	{
		if (!s_2DData.TextMaterial)
			s_2DData.TextMaterial = Material::Create(Shader::Create(EngineAssets::Path(ShaderPaths::Text)));

		SetMaterial(s_2DData.TextMaterial);

		Quat turn(rotation);
		float size = layout.LetterSize;

		for (const PlacedGlyph& placed : layout.Glyphs)
		{
			const Glyph& glyph = *placed.Glyph;
			Ref<Texture2D> picture = Font::GetPicture(glyph);
			if (!picture || placed.Letter >= shownLetters)
				continue;

			Vec3f center = position + turn.Rotate({
				placed.Pen.X + (glyph.Offset.X + glyph.Size.X * 0.5f) * size,
				placed.Pen.Y + (glyph.Offset.Y + glyph.Size.Y * 0.5f) * size,
				0.0f
			});
			Vec3f scale = { glyph.Size.X * size, glyph.Size.Y * size, 1.0f };
			float weightInTilingFactor = placed.Bold ? 2.0f : 1.0f;
			DrawQuad(center, scale, rotation, picture, weightInTilingFactor, placed.Color, false, false, entityID);
		}

		SetMaterial(nullptr);

		for (const PlacedPrompt& prompt : layout.Prompts)
		{
			Ref<Texture2D> picture = InputPrompts::GetPicture(prompt.Input);
			Vec3f center = position + turn.Rotate({ prompt.Center.X, prompt.Center.Y, 0.0f });
			if (picture && prompt.Letter < shownLetters)
				DrawQuad(center, { prompt.Size.X, prompt.Size.Y, 1.0f }, rotation, picture, 1.0f, prompt.Color, false, false, entityID);
		}
	}

	Ref<Pipeline> Renderer2D::GetMaterialPipeline(const Ref<Shader>& shader)
	{
		auto key = std::make_pair(shader.get(), s_2DData.DepthTest);
		auto it = s_2DData.MaterialPipelines.find(key);
		if (it != s_2DData.MaterialPipelines.end())
			return it->second;

		Ref<Pipeline> pipeline = CreateAlphaPipeline(shader, s_2DData.QuadVertexBuffer->GetLayout(), s_2DData.DepthTest);
		s_2DData.MaterialPipelines[key] = pipeline;
		return pipeline;
	}

	void Renderer2D::FlushAndReset()
	{
		FlushQuads();
		ResetQuads();
	}

	void Renderer2D::ResetQuads()
	{
		s_2DData.QuadVertexBuffer->SwapMemory();
		s_2DData.QuadIndexCount = 0;
		s_2DData.QuadBatchStart = 0;
		s_2DData.QuadVertexBufferPtr = s_2DData.QuadVertexBufferBase;

		s_2DData.TextureSlotIndex = 1;
	}


	void Renderer2D::DrawQuad(const Vec2f& position, const Vec3f& scale, const Vec3f& rotation, const Vec4f& color, int entityID)
	{
		DrawQuad({ position.X, position.Y, 0.0f }, scale, rotation, color, entityID);
	}

	void Renderer2D::DrawQuad(const Vec3f& position, const Vec3f& scale, const Vec3f& rotation, const Vec4f& color, int entityID)
	{
		RecordStep([&] { return RecordedQuad { .Position = position, .Scale = scale, .Rotation = rotation, .Color = Fade(color), .EntityID = entityID }; });

		constexpr size_t quadVertexCount = 4;
		const float textureIndex = 0.0f; // White Texture
		Vec2f textureCoords[4] = { Vec2f( 0.0f, 0.0f ), Vec2f( 1.0f, 0.0f ), Vec2f( 1.0f, 1.0f ), Vec2f( 0.0f, 1.0f ) };
		const float tilingFactor = 1.0f;
		const Vec4f texLimits = PackLimits(s_2DData.WhiteTexture->GetSampleLimits(tilingFactor));

		if (s_2DData.QuadIndexCount >= Renderer2DData::MaxQuadIndices)
			FlushAndReset();

		for (size_t i = 0; i < quadVertexCount; i++)
		{
            s_2DData.QuadVertexBufferPtr->EntityID = entityID;
            s_2DData.QuadVertexBufferPtr->Translation = position;
            s_2DData.QuadVertexBufferPtr->Scale = scale;
            s_2DData.QuadVertexBufferPtr->Rotation = rotation;
            s_2DData.QuadVertexBufferPtr->Color = Fade(color);
			s_2DData.QuadVertexBufferPtr->TexCoord = textureCoords[i];
			s_2DData.QuadVertexBufferPtr->TexIndex = textureIndex;
			s_2DData.QuadVertexBufferPtr->TilingFactor = tilingFactor;
			s_2DData.QuadVertexBufferPtr->TexLimits = texLimits;
			s_2DData.QuadVertexBufferPtr->Smooth = 0.0f;
            s_2DData.QuadVertexBufferPtr->QuadIndexPos = s_2DData.QuadVertexPositions[i];
			s_2DData.QuadVertexBufferPtr++;
		}

		s_2DData.QuadIndexCount += 6;

		s_2DData.Stats.QuadCount++;
	}

	void Renderer2D::DrawQuad(const Vec2f& position, const Vec3f& scale, const Vec3f& rotation, const Ref<Texture2D>& texture, float tilingFactor, const Vec4f& tintColor, bool flipX, bool flipY, int entityID)
	{
		DrawQuad({ position.X, position.Y, 0.0f }, scale, rotation, texture, tilingFactor, tintColor, flipX, flipY, entityID);
	}

	void Renderer2D::DrawQuad(const Vec3f& position, const Vec3f& scale, const Vec3f& rotation, const Ref<Texture2D>& texture, float tilingFactor, const Vec4f& tintColor, bool flipX, bool flipY, int entityID)
	{
		// Corners run bottom-left, bottom-right, top-right, top-left
		Mat42f texCoords = texture->GetTexCoords();
		if (flipX) {
			std::swap(texCoords[0], texCoords[1]);
			std::swap(texCoords[2], texCoords[3]);
		}
		if (flipY) {
			std::swap(texCoords[0], texCoords[3]);
			std::swap(texCoords[1], texCoords[2]);
		}

		AddQuad(position, scale, rotation, texture, tilingFactor, texCoords, texture->GetSampleLimits(tilingFactor), tintColor, entityID);
	}

	static void ReportTooManyRepeats(const Sprite& sprite)
	{
		static std::set<GUID> s_Reported;
		if (s_Reported.insert(sprite.GetID()).second)
			LOG_ERR("[Renderer2D] %s would repeat more than %u times in one box, so its middle is stretched. Make the middle or PixelSize larger\n", sprite.GetCodeNameOrID().c_str(), Renderer2DData::MaxQuads);
	}

	void Renderer2D::DrawSprite(const Ref<Sprite>& sprite, const AABB2D& box, const SpriteParams& params)
	{
		if (!sprite)
			return;

		const Ref<Texture2D>& texture = sprite->GetTexture();
		const Mat42f corners = texture->GetTexCoords();
		const Vec2f picture = sprite->GetSizeInPixels();

		SpriteBorder border = sprite->GetBorder();
		if (CountSpriteParts(picture, border, box, params) > (float)Renderer2DData::MaxQuads)
		{
			ReportTooManyRepeats(*sprite);
			border.Middle = BorderMiddle::Stretch;
		}

		for (const SpritePart& part : CutSprite(picture, border, box, params))
		{
			const SpriteCoords coords = FindSpriteCoords(part, picture, corners, texture->GetEnlarged());
			const Vec2f middle = (part.Box.Min + part.Box.Max) * 0.5f, size = part.Box.GetSize();

			AddQuad({ middle.X, middle.Y, 0.0f }, { size.X, size.Y, 1.0f }, Vec3f(), texture, 1.0f, coords.Corners, coords.Limits, params.Color, -1);
		}
	}

	void Renderer2D::AddQuad(const Vec3f& position, const Vec3f& scale, const Vec3f& rotation, const Ref<Texture2D>& texture, float tilingFactor, const Mat42f& texCoords, const AABB2D& limits, const Vec4f& tintColor, int entityID)
	{
		RecordStep([&] { return RecordedQuad { position, scale, rotation, texture, tilingFactor, texCoords, limits, Fade(tintColor), entityID }; });

		constexpr size_t quadVertexCount = 4;

		if (s_2DData.QuadIndexCount >= Renderer2DData::MaxQuadIndices)
			FlushAndReset();

		float textureIndex = 0.0f;
		for (uint32_t i = 1; i < s_2DData.TextureSlotIndex; i++)
		{
			if (s_2DData.TextureSlots[i]->GetRendererID() == texture->GetRendererID())
			{
				textureIndex = (float)i;
				break;
			}
		}

		if (textureIndex == 0.0f)
		{
			if (s_2DData.TextureSlotIndex >= Renderer2DData::MaxTextureSlots)
				FlushQuads();

			textureIndex = (float)s_2DData.TextureSlotIndex;
			s_2DData.TextureSlots[s_2DData.TextureSlotIndex] = texture;
			s_2DData.TextureSlotIndex++;
		}

		bool isSmooth = texture->GetEnlarged() == Enlarged::Smooth;
		Vec4f texLimits = PackLimits(limits);

		for (size_t i = 0; i < quadVertexCount; i++)
		{
            s_2DData.QuadVertexBufferPtr->EntityID = entityID;
            s_2DData.QuadVertexBufferPtr->Translation = position;
            s_2DData.QuadVertexBufferPtr->Rotation = rotation;
            s_2DData.QuadVertexBufferPtr->Scale = scale;
			s_2DData.QuadVertexBufferPtr->Color = Fade(tintColor);
			s_2DData.QuadVertexBufferPtr->TexCoord = texCoords[i];
			s_2DData.QuadVertexBufferPtr->TexIndex = textureIndex;
			s_2DData.QuadVertexBufferPtr->TilingFactor = tilingFactor;
			s_2DData.QuadVertexBufferPtr->TexLimits = texLimits;
			s_2DData.QuadVertexBufferPtr->Smooth = isSmooth ? 1.0f : 0.0f;
            s_2DData.QuadVertexBufferPtr->QuadIndexPos = s_2DData.QuadVertexPositions[i];

			s_2DData.QuadVertexBufferPtr++;
		}

		s_2DData.QuadIndexCount += 6;

		s_2DData.Stats.QuadCount++;
	}

	void Renderer2D::DrawLine(const Vec3f& p0, const Vec3f& p1, const Vec4f& color)
	{
		uint32_t vertexCount = (uint32_t)(s_2DData.LineVertexBufferPtr - s_2DData.LineVertexBufferBase);
		if (vertexCount + 2 > Renderer2DData::MaxLineVertices)
		{
			LOG_ERR("[Renderer2D] More than %u lines in one frame, the rest aren't drawn\n", Renderer2DData::MaxLines);
			return;
		}

		RecordStep([&] { return RecordedLine { p0, p1, Fade(color) }; });
		s_2DData.LineVertexBufferPtr->Position = p0;
		s_2DData.LineVertexBufferPtr->Color = Fade(color);
		s_2DData.LineVertexBufferPtr++;

		s_2DData.LineVertexBufferPtr->Position = p1;
		s_2DData.LineVertexBufferPtr->Color = Fade(color);
		s_2DData.LineVertexBufferPtr++;

		s_2DData.Stats.LineCount++;
	}

	void Renderer2D::ResetStats()
	{
		s_2DData.Stats = Renderer2DStatistics();
	}

	Renderer2DStatistics Renderer2D::GetStats()
	{
		return s_2DData.Stats;
	}
}
