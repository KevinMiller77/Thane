#include <Platform/Graphics/GL/GLContext.h>

#include <cstdio>
#include <cstdlib>
#include <string>

#include <glad/glad.h>
#include <Core/ErrorBox.h>
#include <Core/PlatformInfo.h>
#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

#ifdef THN_PLATFORM_WINDOWS

// See https://www.opengl.org/registry/specs/ARB/wgl_create_context.txt for all values
#define WGL_CONTEXT_MAJOR_VERSION_ARB             0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB             0x2092
#define WGL_CONTEXT_PROFILE_MASK_ARB              0x9126

#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB          0x00000001

// See https://www.opengl.org/registry/specs/ARB/wgl_pixel_format.txt for all values
#define WGL_DRAW_TO_WINDOW_ARB                    0x2001
#define WGL_ACCELERATION_ARB                      0x2003
#define WGL_SUPPORT_OPENGL_ARB                    0x2010
#define WGL_DOUBLE_BUFFER_ARB                     0x2011
#define WGL_PIXEL_TYPE_ARB                        0x2013
#define WGL_COLOR_BITS_ARB                        0x2014
#define WGL_DEPTH_BITS_ARB                        0x2022
#define WGL_STENCIL_BITS_ARB                      0x2023

#define WGL_FULL_ACCELERATION_ARB                 0x2027
#define WGL_TYPE_RGBA_ARB                         0x202B

#endif

namespace Thane {

#ifdef THN_PLATFORM_WINDOWS
    typedef HGLRC WINAPI wglCreateContextAttribsARB_type(HDC hdc, HGLRC hShareContext,
        const int *attribList);
    wglCreateContextAttribsARB_type *wglCreateContextAttribsARB = nullptr;

    typedef BOOL WINAPI wglChoosePixelFormatARB_type(HDC hdc, const int *piAttribIList,
        const FLOAT *pfAttribFList, UINT nMaxFormats, int *piFormats, UINT *nNumFormats);
    wglChoosePixelFormatARB_type *wglChoosePixelFormatARB = nullptr;

    typedef BOOL (APIENTRY *PFNWGLSWAPINTERVALFARPROC)(int);
    PFNWGLSWAPINTERVALFARPROC wglSwapIntervalEXT = nullptr;
    void* GetAnyGLFuncAddress(const char *name)
    {
        void *p = (void *)wglGetProcAddress(name);
        if(p == 0 ||
            (p == (void*)0x1) || (p == (void*)0x2) || (p == (void*)0x3) ||
            (p == (void*)-1) )
        {
            HMODULE module = LoadLibraryA("opengl32.dll");
            p = (void *)GetProcAddress(module, name);
        }

        return p;
    }
    HWND s_Window = nullptr;

    LogStr( CantStart,   "The game can't start" );
    LogStr( NeedsOpenGL, "It needs OpenGL 4.6, and this computer doesn't offer it. A newer driver for the graphics card may help." );
    LogStr( Offers,      "\n\nThis computer has: " );

    LogStr( FirstClass,   "RegisterClass of the first window" );
    LogStr( FirstWindow,  "CreateWindow of the first window" );
    LogStr( FirstPixels,  "SetPixelFormat of the first window" );
    LogStr( FirstContext, "wglCreateContext of the first window" );
    LogStr( Functions,    "loading its functions" );
    LogStr( NoExtensions, "no wglCreateContextAttribsARB or wglChoosePixelFormatARB" );
    LogStr( NoWindow,     "no window" );
    LogStr( ChosenPixels, "wglChoosePixelFormatARB" );
    LogStr( Pixels,       "SetPixelFormat" );
    LogStr( Context,      "wglCreateContextAttribsARB" );

    static std::string s_Offered;

    // Ends the program at once, because without a context every call to OpenGL would crash. The player reads why
    [[noreturn]] static void StopWithoutOpenGL(const char* step) {
        LOG_ERR("[GL] No OpenGL 4.6 context, because of: %s, error %lu. This computer has: %s\n", step, GetLastError(), s_Offered.c_str());
        ErrorBox::Show(LogStr::CantStart, LogStr::NeedsOpenGL + (s_Offered.empty() ? std::string() : LogStr::Offers + s_Offered));
        fflush(nullptr);
        std::_Exit(EXIT_FAILURE);
    }

    static std::string DescribeOffered() {
        const char* version = (const char*)glGetString(GL_VERSION);
        const char* card = (const char*)glGetString(GL_RENDERER);

        return version && card ? std::string(version) + ", " + card : std::string();
    }

    void loadWGLFunctions() {
        // Before we can load extensions, we need a dummy OpenGL context, created using a dummy window.
        // We use a dummy window because you can only set the pixel format for a window once. For the
        // real window, we want to use wglChoosePixelFormatARB (so we can potentially specify options
        // that aren't available in PIXELFORMATDESCRIPTOR), but we can't load and use that before we
        // have a context.
        WNDCLASSA window_class = {};
        window_class.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
        window_class.lpfnWndProc = DefWindowProcA;
        window_class.hInstance = GetModuleHandle(0);
        window_class.lpszClassName = "Dummy_WGL_djuasiodwa";

        if (!RegisterClassA(&window_class))
            StopWithoutOpenGL(LogStr::FirstClass);

        HWND dummy_window = CreateWindowExA(
            0,
            window_class.lpszClassName,
            "Dummy OpenGL Window",
            0,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            0,
            0,
            window_class.hInstance,
            0);

        if (!dummy_window)
            StopWithoutOpenGL(LogStr::FirstWindow);

        HDC dummy_dc = GetDC(dummy_window);

        PIXELFORMATDESCRIPTOR pfd = {};
        pfd.nSize = sizeof(pfd);
        pfd.nVersion = 1;
        pfd.iPixelType = PFD_TYPE_RGBA;
        pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        pfd.cColorBits = 32;
        pfd.cAlphaBits = 8;
        pfd.iLayerType = PFD_MAIN_PLANE;
        pfd.cDepthBits = 24;
        pfd.cStencilBits = 8;

        int pixel_format = ChoosePixelFormat(dummy_dc, &pfd);
        if (!pixel_format || !SetPixelFormat(dummy_dc, pixel_format, &pfd))
            StopWithoutOpenGL(LogStr::FirstPixels);

        HGLRC dummy_context = wglCreateContext(dummy_dc);
        if (!dummy_context || !wglMakeCurrent(dummy_dc, dummy_context))
            StopWithoutOpenGL(LogStr::FirstContext);

        // init glad
        if (!gladLoadGLLoader((GLADloadproc)GetAnyGLFuncAddress))
            StopWithoutOpenGL(LogStr::Functions);

        s_Offered = DescribeOffered();

        wglCreateContextAttribsARB = (wglCreateContextAttribsARB_type*)wglGetProcAddress("wglCreateContextAttribsARB");
        wglChoosePixelFormatARB = (wglChoosePixelFormatARB_type*)wglGetProcAddress("wglChoosePixelFormatARB");
        wglSwapIntervalEXT = (PFNWGLSWAPINTERVALFARPROC)wglGetProcAddress("wglSwapIntervalEXT");
        if (!wglCreateContextAttribsARB || !wglChoosePixelFormatARB)
            StopWithoutOpenGL(LogStr::NoExtensions);

        wglMakeCurrent(dummy_dc, 0);
        wglDeleteContext(dummy_context);
        ReleaseDC(dummy_window, dummy_dc);
        DestroyWindow(dummy_window);
        UnregisterClassA(window_class.lpszClassName, window_class.hInstance);
    }

    bool GLContext::InitContext_Int(void* window) {
        if (!IsWindow((HWND)window))
            StopWithoutOpenGL(LogStr::NoWindow);

        s_Window = (HWND)window;

        loadWGLFunctions();

        int pixel_format_attribs[] = {
            WGL_DRAW_TO_WINDOW_ARB,     GL_TRUE,
            WGL_SUPPORT_OPENGL_ARB,     GL_TRUE,
            WGL_DOUBLE_BUFFER_ARB,      GL_TRUE,
            WGL_ACCELERATION_ARB,       WGL_FULL_ACCELERATION_ARB,
            WGL_PIXEL_TYPE_ARB,         WGL_TYPE_RGBA_ARB,
            WGL_COLOR_BITS_ARB,         32,
            WGL_DEPTH_BITS_ARB,         24,
            WGL_STENCIL_BITS_ARB,       8,
            0
        };

        int pixel_format = 0;
        UINT num_formats = 0;
        HDC real_dc = GetDC((HWND)window);
        if (!wglChoosePixelFormatARB(real_dc, pixel_format_attribs, 0, 1, &pixel_format, &num_formats) || num_formats == 0)
            StopWithoutOpenGL(LogStr::ChosenPixels);

        PIXELFORMATDESCRIPTOR pfd;
        DescribePixelFormat(real_dc, pixel_format, sizeof(pfd), &pfd);
        if (!SetPixelFormat(real_dc, pixel_format, &pfd))
            StopWithoutOpenGL(LogStr::Pixels);

        // Specify that we want to create an OpenGL 4.6 core profile context
        int gl46_attribs[] = {
            WGL_CONTEXT_MAJOR_VERSION_ARB, 4,
            WGL_CONTEXT_MINOR_VERSION_ARB, 6,
            WGL_CONTEXT_PROFILE_MASK_ARB,  WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
            0,
        };

        HGLRC gl46_context = wglCreateContextAttribsARB(real_dc, 0, gl46_attribs);
        if (!gl46_context || !wglMakeCurrent(real_dc, gl46_context))
            StopWithoutOpenGL(LogStr::Context);

        s_DeviceContext = real_dc;
        return true;
    }

    bool GLContext::SwapBuffers_Int() {
        return ::SwapBuffers((HDC)s_DeviceContext);
    }

    bool GLContext::GetDrawableSize_Int(uint32_t& width, uint32_t& height) {
        RECT client;
        if (!GetClientRect(WindowFromDC((HDC)s_DeviceContext), &client))
            return false;

        width = (uint32_t)(client.right - client.left);
        height = (uint32_t)(client.bottom - client.top);
        return true;
    }

    void GLContext::SetVSync_Int(bool vsync) {
        assert((wglSwapIntervalEXT != NULL));

        if (vsync) {
            if (wglSwapIntervalEXT) {
                wglSwapIntervalEXT(1);
            }
        } else {   
            if (wglSwapIntervalEXT) {
                wglSwapIntervalEXT(0);
            }
        }
    }
#endif
}