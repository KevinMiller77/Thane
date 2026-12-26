workspace "@Target@"
    startproject "@Target@"
    configurations { "Debug", "Release" }
    multiprocessorcompile "On"

    filter "system:macosx"
        architecture "arm64"

    filter "system:windows or system:linux"
        architecture "x86_64"

    filter {}

include "Thane/Thane"

project "@Target@"
    kind "ConsoleApp"
    ThaneApp("@Target@.thane")

    targetdir ("bin/" .. outputdir .. "/%{prj.name}")
    objdir ("bin-int/" .. outputdir .. "/%{prj.name}")
    location ("build")

    files { "src/**.h", "src/**.cpp" }
