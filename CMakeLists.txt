cmake_minimum_required(VERSION 3.22)
cmake_policy(SET CMP0091 NEW)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

project(ABDPluginManager VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    foreach(_flag_var CMAKE_CXX_FLAGS CMAKE_CXX_FLAGS_DEBUG CMAKE_CXX_FLAGS_RELEASE CMAKE_CXX_FLAGS_RELWITHDEBINFO CMAKE_CXX_FLAGS_MINSIZEREL CMAKE_C_FLAGS CMAKE_C_FLAGS_DEBUG CMAKE_C_FLAGS_RELEASE CMAKE_C_FLAGS_RELWITHDEBINFO CMAKE_C_FLAGS_MINSIZEREL)
        if(DEFINED ${_flag_var})
            string(REPLACE "/MDd" "/MTd" ${_flag_var} "${${_flag_var}}")
            string(REPLACE "/MD" "/MT" ${_flag_var} "${${_flag_var}}")
        endif()
    endforeach()
endif()

include(CTest)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(ABDSHARED_DIR "${CMAKE_CURRENT_LIST_DIR}/../ABDShared")
set(CHOC_DIR "${ABDSHARED_DIR}/SDKs/choc")
set(NLOHMANN_CACHE "${CMAKE_CURRENT_LIST_DIR}/../ABDAudioLab/build/_deps/nlohmann_json-src")

if(EXISTS "${NLOHMANN_CACHE}/CMakeLists.txt")
    set(JSON_BuildTests OFF CACHE INTERNAL "")
    add_subdirectory("${NLOHMANN_CACHE}" "${CMAKE_BINARY_DIR}/_deps/nlohmann_json" EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(nlohmann_json GIT_REPOSITORY https://github.com/nlohmann/json.git GIT_TAG v3.11.3)
    FetchContent_MakeAvailable(nlohmann_json)
endif()

add_library(ABDPluginManagerCore STATIC
    Source/HttpClient.cpp
    Source/ZipExtractor.cpp
    Source/ManagerConfig.cpp
    Source/DiskScanner.cpp
    Source/ElevatedWorker.cpp
    Source/CatalogFetcher.cpp
    Source/InstallEngine.cpp
)
target_include_directories(ABDPluginManagerCore PUBLIC "${CMAKE_CURRENT_LIST_DIR}/Source")
target_compile_definitions(ABDPluginManagerCore PUBLIC NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_link_libraries(ABDPluginManagerCore PUBLIC nlohmann_json::nlohmann_json)
if(WIN32)
    target_link_libraries(ABDPluginManagerCore PUBLIC winhttp shell32 ole32 advapi32)
endif()

set(GEN_DIR "${CMAKE_BINARY_DIR}/_gen")
set(EMBED_CPP "${GEN_DIR}/EmbeddedUiResources.gen.cpp")
file(GLOB_RECURSE WEBUI_DIST_DEPS CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/WebUI/dist/*")
add_custom_command(
    OUTPUT "${EMBED_CPP}"
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_LIST_DIR}/scripts/embed_webui.py"
            "${CMAKE_CURRENT_LIST_DIR}/WebUI/dist" "${EMBED_CPP}"
    DEPENDS "${CMAKE_CURRENT_LIST_DIR}/scripts/embed_webui.py" ${WEBUI_DIST_DEPS}
    COMMENT "Embedding WebUI/dist into EmbeddedUiResources.gen.cpp"
    VERBATIM
)

if(WIN32)
    add_executable(ABDPluginManager WIN32
        Source/PluginManagerMain.cpp
        Source/ManagerBridge.cpp
        "${EMBED_CPP}"
    )
    if(WIN32 AND EXISTS "${CMAKE_CURRENT_LIST_DIR}/Assets/icons/abdpluginmanager.rc")
        target_sources(ABDPluginManager PRIVATE "${CMAKE_CURRENT_LIST_DIR}/Assets/icons/abdpluginmanager.rc")
    endif()
    target_link_libraries(ABDPluginManager PRIVATE
        ABDPluginManagerCore
        ole32 oleaut32 shell32 user32 gdi32 shlwapi
    )
else()
    add_executable(ABDPluginManager
        Source/PluginManagerMain.cpp
        Source/ManagerBridge.cpp
        "${EMBED_CPP}"
    )
    target_link_libraries(ABDPluginManager PRIVATE ABDPluginManagerCore)
    if(APPLE)
        target_link_libraries(ABDPluginManager PRIVATE "-framework Cocoa" "-framework WebKit")
    endif()
endif()

target_include_directories(ABDPluginManager PRIVATE "${CMAKE_CURRENT_LIST_DIR}/Source" "${CHOC_DIR}")

if(BUILD_TESTING)
    add_executable(ABDPluginManager_Tests Tests/PluginManagerTests.cpp)
    target_link_libraries(ABDPluginManager_Tests PRIVATE ABDPluginManagerCore)
    add_test(NAME ABDPluginManager_Tests COMMAND ABDPluginManager_Tests)
endif()
