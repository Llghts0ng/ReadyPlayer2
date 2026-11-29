cmake_minimum_required(VERSION 3.21)

# Ready Player-2 Skyrim adapter: an SKSE plugin built on CommonLibSSE-NG (GPL-3.0-or-later),
# pinned as a Git submodule in extern/CommonLibSSE-NG. Build with build.cmd.
project(
	ReadyPlayer2
	LANGUAGES CXX
	VERSION 1.0.17
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Flat Skyrim (SE and AE, which includes 1.7.104); no VR.
set(ENABLE_SKYRIM_SE ON CACHE BOOL " " FORCE)
set(ENABLE_SKYRIM_AE ON CACHE BOOL " " FORCE)
set(ENABLE_SKYRIM_VR OFF CACHE BOOL " " FORCE)
set(BUILD_TESTS OFF CACHE BOOL "Disable CommonLib tests" FORCE)

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/extern/CommonLibSSE-NG CommonLibSSE EXCLUDE_FROM_ALL)
get_target_property(COMMONLIB_SRC_DIR CommonLibSSE SOURCE_DIR)
include(${COMMONLIB_SRC_DIR}/cmake/CommonLibSSE.cmake)

# Uses Address Library, so the plugin keeps working across Skyrim updates.
add_commonlibsse_plugin(${PROJECT_NAME}
	AUTHOR "Ready Player-2 contributors"
	SOURCES src/plugin.cpp src/StrCompat.cpp src/BlockTest.cpp src/Travel.cpp src/Bridge.cpp src/PoseTest.cpp src/AvatarLink.cpp src/AvatarRender.cpp src/SteveControls.cpp src/Overlay.cpp src/SteveCamera.cpp src/SkyrimCollision.cpp src/StevePuppet.cpp src/SteveGrab.cpp src/SteveCombat.cpp src/SteveSounds.cpp src/SteveGround.cpp src/McBlockCollision.cpp src/PoseSender.cpp src/GltfAvatar.cpp src/DragonbornControls.cpp src/McWater.cpp src/GlbWriter.cpp src/DragonbornExporter.cpp src/SkyrimInterface.cpp src/McMobs.cpp src/StandInTest.cpp src/LauncherStart.cpp
)
target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_23)
target_compile_definitions(${PROJECT_NAME} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_precompile_headers(${PROJECT_NAME} PRIVATE include/PCH.h)
target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Microsoft Detours (MIT), from vcpkg: intercepts Skyrim functions for background mode.
find_path(DETOURS_INCLUDE_DIRS "detours/detours.h" REQUIRED)
find_library(DETOURS_LIBRARY detours REQUIRED)
target_include_directories(${PROJECT_NAME} PRIVATE ${DETOURS_INCLUDE_DIRS})
target_link_libraries(${PROJECT_NAME} PRIVATE ${DETOURS_LIBRARY})

# IXWebSocket (BSD-3-Clause), from vcpkg, without TLS: the bridge to the local hub (src/Bridge.cpp).
find_package(ixwebsocket CONFIG REQUIRED)
target_link_libraries(${PROJECT_NAME} PRIVATE ixwebsocket::ixwebsocket)

# Direct3D 11 and its shader compiler (Windows SDK): drawing Steve inside Skyrim's frame (src/AvatarRender.cpp).
target_link_libraries(${PROJECT_NAME} PRIVATE d3d11.lib d3dcompiler.lib)

# cgltf (MIT) and stb_image (MIT or public domain), from vcpkg, header-only: reading avatar files (glTF with PNG
# textures) for the shared avatar method (src/GltfAvatar.cpp; protocol/avatar-link.md).
find_path(CGLTF_INCLUDE_DIRS "cgltf.h" REQUIRED)
find_path(STB_INCLUDE_DIRS "stb_image.h" REQUIRED)
target_include_directories(${PROJECT_NAME} PRIVATE ${CGLTF_INCLUDE_DIRS} ${STB_INCLUDE_DIRS})

# DirectXTex (MIT), from vcpkg: decodes Skyrim's DDS textures for the live appearance file (src/GlbWriter.cpp, step 5d-6a).
find_package(directxtex CONFIG REQUIRED)
target_link_libraries(${PROJECT_NAME} PRIVATE Microsoft::DirectXTex)

# A symbol file (ReadyPlayer2.pdb) beside the plugin, so Crash Logger's reports name our functions (third_party/crashlogger.md).
# Optimisation is unchanged: /OPT:REF and /OPT:ICF keep the plugin as small as without /DEBUG.
target_compile_options(${PROJECT_NAME} PRIVATE /Zi)
target_link_options(${PROJECT_NAME} PRIVATE /DEBUG /OPT:REF /OPT:ICF)
