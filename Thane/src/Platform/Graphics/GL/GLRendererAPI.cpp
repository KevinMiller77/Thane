#include "GLRendererAPI.h"

#include <Graphics/ClipStack.h>
#include <Utils/Logging.h>
#include <glad/glad.h>

namespace Thane{
    static void APIENTRY GLMessageCallback(
		unsigned source,
		unsigned type,
		unsigned id,
		unsigned severity,
		int length,
		const char* message,
		const void* userParam)
	{
		switch (severity)
		{
			case GL_DEBUG_SEVERITY_HIGH:         LOG_ERR("[GL] %s\n", message); return;
			case GL_DEBUG_SEVERITY_MEDIUM:       LOG_ERR("[GL] %s\n", message); return;
			case GL_DEBUG_SEVERITY_LOW:          LOG_WRN("[GL] %s\n", message); return;
			case GL_DEBUG_SEVERITY_NOTIFICATION: LOG_INF("[GL] %s\n", message); return;
		}
		
		LOG_INF("[GL] A message has an unknown severity\n");
	}


    Ref<GLContext> GLRendererAPI::s_Context = nullptr;

    void GLRendererAPI::Init(Ref<GraphicsContext> context) 
    {
        s_Context = CastRef<GLContext>(context);

        glEnable(GL_DEBUG_OUTPUT);
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        glDebugMessageCallback(GLMessageCallback, nullptr);        
        glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, NULL, GL_FALSE);

        glDisable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        SetMSAA(false);
        glDisable(GL_BLEND);

        glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
        glHint(GL_POLYGON_SMOOTH_HINT, GL_NICEST);
    }

    void GLRendererAPI::SetViewport(uint32 x, uint32 y, uint32 width, uint32 height)
    {
        glViewport(x, y, width, height);
    }

    void GLRendererAPI::SetClearColor(const Vec4f& color)
    {
        glClearColor(color.X, color.Y, color.Z, color.W);
    }
    
    void GLRendererAPI::SetMSAA(bool enabled)
    {
        if (enabled)
        {
            glEnable(GL_MULTISAMPLE);
            return;
        }
        glDisable(GL_MULTISAMPLE);
    }

    // The first pass of a frame always clears, or what is half transparent adds up from frame to frame.
    void GLRendererAPI::BeginMainPass(bool clear, const Vec4f& color)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        const Vec2u size = s_Context->GetDrawableSize();
        glViewport(0, 0, size.X, size.Y);
        SetClip(std::nullopt);

        if (clear)
            Clear(color);
        else if (!s_Context->IsWindowCleared())
            Clear({ 0.0f, 0.0f, 0.0f, 1.0f });

        s_Context->SetWindowCleared();
    }

    void GLRendererAPI::SetClip(const std::optional<AABB2D>& partOfTarget)
    {
        if (!partOfTarget)
        {
            glDisable(GL_SCISSOR_TEST);
            return;
        }

        GLint viewport[4];
        glGetIntegerv(GL_VIEWPORT, viewport);
        Recti pixels = ClipStack::ToPixels(*partOfTarget, { viewport[2], viewport[3] });

        glEnable(GL_SCISSOR_TEST);
        glScissor(viewport[0] + pixels.Left, viewport[1] + pixels.Bottom, pixels.Width, pixels.Height);
    }

    void GLRendererAPI::Clear()
    {
        // The last pipeline may have turned depth writes off, which also stops the clear
        glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }
    
    void GLRendererAPI::Clear(Vec4f color) {
        glClearColor(color.X, color.Y, color.Z, color.W);
        glDepthMask(GL_TRUE);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    }


    void GLRendererAPI::DrawElementsBaseVertex(PrimativeType mode, uint32_t size, PrimativeDataType type, void* indices, uint32_t base) {
        
        GLenum drawmode;
        switch(mode) {
            case(PrimativeType::TRIANGLES):
                drawmode = GL_TRIANGLES;
                break;
            case(PrimativeType::LINES):
                drawmode = GL_LINES;
                break;
            default:
                drawmode = GL_TRIANGLES;
                break;
        }

        GLenum drawDataType;
        switch(type) {
            case(PrimativeDataType::UNSIGNED_BYTE):
                drawDataType = GL_UNSIGNED_BYTE;
                break;
            case(PrimativeDataType::UNSIGNED_SHORT):
                drawDataType = GL_UNSIGNED_SHORT;
                break;
            case(PrimativeDataType::UNSIGNED_INT):
                drawDataType = GL_UNSIGNED_INT;
                break;
            default:
                drawDataType = GL_UNSIGNED_BYTE;
                break;
        }

        glDrawElementsBaseVertex(drawmode, size, drawDataType, indices, base);
    }

	
}