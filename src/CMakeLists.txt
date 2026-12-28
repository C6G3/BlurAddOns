# Everything but the plugin's start, so that the tests can use it too.
add_library(addons STATIC
    AddOns.cpp
    Camera.cpp
    CarFiles.cpp
    DataPack.cpp
    Device.cpp
    Exchange.cpp
    GameCheck.cpp
    Guard.cpp
    Lamps.cpp
    Lan.cpp
    LightSetup.cpp
    Lights.cpp
    Loading.cpp
    LobbyCar.cpp
    Log.cpp
    LuaGuard.cpp
    Menus.cpp
    MirrorSetup.cpp
    Mirrors.cpp
    OwnSettings.cpp
    Package.cpp
    PakFile.cpp
    PartNames.cpp
    Pictures.cpp
    Rev.cpp
    Sections.cpp
    Settings.cpp
    ShaderPatch.cpp
    Showroom.cpp
    Silhouettes.cpp
    Source.cpp
    Text.cpp)
target_link_libraries(addons PUBLIC project_options minhook bcrypt dsound user32 ws2_32)

add_library(BlurAddOns MODULE Plugin.cpp plugin.rc)
target_link_libraries(BlurAddOns PRIVATE addons)
configure_file(version.h.in version.h @ONLY)
target_include_directories(BlurAddOns PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
# The script is a part of the resource file: build it again when the script changes.
set_source_files_properties(plugin.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/lua/addon_cars.lua")
set_target_properties(BlurAddOns PROPERTIES SUFFIX ".asi")
