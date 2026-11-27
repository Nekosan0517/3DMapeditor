cmake_minimum_required(VERSION 3.21)

project(3DMapeditor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile_commands.json for tooling
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# --- DxLib (bundled NuGet package) ---
set(DXLIB_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/packages/DxLib.vc.3.2.4.3/build/native")
if(NOT EXISTS "${DXLIB_ROOT}/include/DxLib.h")
    message(FATAL_ERROR "DxLib headers not found at: ${DXLIB_ROOT}/include\n"
                        "Run: powershell -ExecutionPolicy Bypass -File scripts/restore_dxlib.ps1")
endif()

add_library(DxLib INTERFACE)
target_include_directories(DxLib SYSTEM INTERFACE "${DXLIB_ROOT}/include")
target_link_directories(DxLib INTERFACE "${DXLIB_ROOT}/lib")
target_link_libraries(DxLib INTERFACE d3d11 dxgi)

# --- vcpkg dependencies ---
find_package(imgui CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(assimp CONFIG REQUIRED)

# --- Project sources ---
set(APP_SOURCES
    src/app/Camera.cpp
    src/app/FileDialog.cpp
    src/app/HudOverlay.cpp
    src/app/InputManager.cpp
    src/app/VoxelToolsPanel.cpp
    src/app/Win.cpp
)

set(EDITOR_SOURCES
    src/editor/BlockActionHandler.cpp
    src/editor/Command.cpp
    src/editor/Edit.cpp
    src/editor/EditorState.cpp
    src/editor/HistoryManager.cpp
)

set(RENDER_SOURCES
    src/render/AssetCatalog.cpp
    src/render/EditorRenderer.cpp
    src/render/EditorRendererMinimap.cpp
    src/render/EditorRendererOverlay.cpp
    src/render/ImageManager.cpp
    src/render/TextureAtlas.cpp
)

set(MAP_SOURCES
    src/map/Map.cpp
    src/map/MapLoad.cpp
    src/map/MapOutput.cpp
)

set(CORE3D_SOURCES
    src/core3d/BlockRegistry.cpp
    src/core3d/Camera3D.cpp
    src/core3d/ImGuiManager.cpp
    src/core3d/MapJsonSerializer.cpp
    src/core3d/ModelCache.cpp
    src/core3d/ModelLoader.cpp
    src/core3d/VoxelEditor3D.cpp
    src/core3d/VoxelEditorUI.cpp
    src/core3d/VoxelHistory.cpp
    src/core3d/VoxelMap.cpp
    src/core3d/VoxelOperations.cpp
    src/core3d/VoxelRenderer3D.cpp
    src/core3d/VoxelSelection.cpp
)

add_executable(Mapeditor WIN32
    ${APP_SOURCES}
    ${EDITOR_SOURCES}
    ${RENDER_SOURCES}
    ${MAP_SOURCES}
    ${CORE3D_SOURCES}
)

# Includes are always written relative to src/ (e.g. "core3d/VoxelMap.h").
target_include_directories(Mapeditor PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_link_libraries(Mapeditor PRIVATE
    DxLib
    imgui::imgui
    nlohmann_json::nlohmann_json
    assimp::assimp
)

if(MSVC)
    target_compile_options(Mapeditor PRIVATE
        /W3
        /MP
        /permissive-
        /Zc:__cplusplus
        /utf-8   # all sources are UTF-8 (no BOM)
    )
    target_compile_definitions(Mapeditor PRIVATE
        _MBCS
        _CRT_SECURE_NO_WARNINGS
    )
    # Match DxLib / vcpkg dynamic runtime (/MD, /MDd)
    set_property(TARGET Mapeditor PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL"
    )
endif()
