workspace "Thane"
    startproject "FourWilds"
    configurations 
    { 
        "Debug",
        "Release"
    }

    multiprocessorcompile "On"

    filter "system:macosx"
        architecture "arm64"

    filter "system:windows or system:linux"
        architecture "x86_64"

    filter {}

include "Thane"

project "FourWilds"
    kind "ConsoleApp"
    ThaneApp("FourWilds/FourWilds.thane")

    targetdir ("bin/" .. outputdir .. "/%{prj.name}")
    objdir ("bin-int/" .. outputdir .. "/%{prj.name}")
    location ("build")

    debugdir("./FourWilds")

    files
    {
        "FourWilds/include/**.h",
        "FourWilds/src/**.cpp"
    }

    externalincludedirs
    {
        "FourWilds/include",
        "FourWilds/src"
    }

project "FullSuiteDemo"
    kind "ConsoleApp"
    ThaneApp("FullSuiteDemo/FullSuiteDemo.thane")

    targetdir ("bin/" .. outputdir .. "/%{prj.name}")
    objdir ("bin-int/" .. outputdir .. "/%{prj.name}")
    location ("build")

    debugdir("./FullSuiteDemo")

    files
    {
        "FullSuiteDemo/include/**.h",
        "FullSuiteDemo/src/**.cpp"
    }

    externalincludedirs { "FullSuiteDemo/include" }

local function DefineTemplateFolder()
    filter "files:**/NewGame.cpp"
        defines { 'THANE_TEMPLATE_DIR="' .. path.getabsolute("Tools/templates/game") .. '"' }

    filter {}
end

project "Thane"
    kind "ConsoleApp"
    ThaneApp()

    targetdir ("bin/" .. outputdir .. "/%{prj.name}")
    objdir ("bin-int/" .. outputdir .. "/%{prj.name}")
    location ("build")

    files
    {
        "Tools/src/**.h",
        "Tools/src/**.cpp"
    }

    DefineTemplateFolder()

project "Tests"
    kind "ConsoleApp"
    ThaneApp()

    targetdir ("bin/" .. outputdir .. "/%{prj.name}")
    objdir ("bin-int/" .. outputdir .. "/%{prj.name}")
    location ("build")

    defines { "THN_ENGINE" }

    files { "Tests/src/**.cpp", "Tools/src/**.cpp" }
    removefiles { "Tools/src/main.cpp" }

    externalincludedirs { "Thane/ext/doctest", "Tools/src" }

    DefineTemplateFolder()

    filter "files:**/command_tests.cpp"
        defines { 'THANE_TEST_ASSET_DIR="' .. path.getabsolute("Tests/assets") .. '"' }

    filter {}
