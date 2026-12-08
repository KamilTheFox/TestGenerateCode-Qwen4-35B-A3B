cmake_minimum_required(VERSION 3.16)
project(FoxAppTestCpp LANGUAGES C CXX)

# ---------------------------------------------------------------------------
# Настройки шаблона (можно менять через -D... при конфигурации)
# ---------------------------------------------------------------------------
option(FOX_ENABLE_FREETYPE "FreeType: цветные эмодзи и более чёткий текст" ON)
# Цветной векторный эмодзи-шрифт Twemoji (Mozilla, COLR, лицензия CC-BY 4.0).
# В Windows есть свой Segoe UI Emoji, в Linux системный Noto Color Emoji ImGui не тянет.
if(WIN32)
    option(FOX_BUNDLE_EMOJI_FONT "Скачать Twemoji и положить рядом с exe" OFF)
else()
    option(FOX_BUNDLE_EMOJI_FONT "Скачать Twemoji и положить рядом с exe" ON)
endif()
set(FOX_APP_NAME "FoxAppTestCpp" CACHE STRING "Имя исполняемого файла")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# Статическая линковка для Windows (MinGW / UCRT64): один .exe без DLL
if(WIN32 AND MINGW)
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static -static-libgcc -static-libstdc++")
endif()

include(FetchContent)

# ---------------------------------------------------------------------------
# GLFW (окно, ввод, мониторы)
# ---------------------------------------------------------------------------
set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG        3.4
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(glfw)

# ---------------------------------------------------------------------------
# GLAD 2 (загрузка функций OpenGL 3.3)
# ---------------------------------------------------------------------------
FetchContent_Declare(glad
    GIT_REPOSITORY https://github.com/Dav1dde/glad.git
    GIT_TAG        v2.0.8
    GIT_SHALLOW    TRUE
    SOURCE_SUBDIR  cmake
)
FetchContent_MakeAvailable(glad)

glad_add_library(glad_gl_core_33
    REPRODUCIBLE
    API gl:core=3.3
)

# ---------------------------------------------------------------------------
# FreeType (нужен для цветных эмодзи)
# ---------------------------------------------------------------------------
if(FOX_ENABLE_FREETYPE)
    set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
    set(FT_DISABLE_BROTLI   ON CACHE BOOL "" FORCE)
    set(FT_DISABLE_BZIP2    ON CACHE BOOL "" FORCE)
    set(FT_DISABLE_ZLIB     ON CACHE BOOL "" FORCE)
    # PNG нужен для Noto Color Emoji (Linux): глифы там — PNG-картинки.
    # Segoe UI Emoji (Windows) — векторный COLR, ему PNG не нужен.
    if(WIN32)
        set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
    else()
        find_package(PNG QUIET)
        if(PNG_FOUND)
            set(FT_DISABLE_PNG OFF CACHE BOOL "" FORCE)
            set(FT_REQUIRE_PNG ON  CACHE BOOL "" FORCE)
        else()
            message(WARNING "libpng не найден: Noto Color Emoji не отрисуется. Установите libpng-dev.")
            set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
        endif()
    endif()
    set(SKIP_INSTALL_ALL ON CACHE BOOL "" FORCE)
    FetchContent_Declare(freetype
        GIT_REPOSITORY https://github.com/freetype/freetype.git
        GIT_TAG        VER-2-14-3
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(freetype)
endif()

# ---------------------------------------------------------------------------
# Dear ImGui (ветка docking: докинг панелей + окна вне главного окна)
# ---------------------------------------------------------------------------
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.93.0-docking
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(imgui)

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp)
target_include_directories(imgui PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
    ${imgui_SOURCE_DIR}/misc/cpp)
# Полный Unicode (эмодзи живут за пределами U+FFFF)
target_compile_definitions(imgui PUBLIC IMGUI_USE_WCHAR32)
target_link_libraries(imgui PUBLIC glfw glad_gl_core_33)

if(FOX_ENABLE_FREETYPE)
    target_sources(imgui PRIVATE ${imgui_SOURCE_DIR}/misc/freetype/imgui_freetype.cpp)
    target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR}/misc/freetype)
    target_compile_definitions(imgui PUBLIC IMGUI_ENABLE_FREETYPE)
    target_link_libraries(imgui PUBLIC freetype)
endif()

# OpenGL
if(WIN32)
    target_link_libraries(imgui PUBLIC opengl32 gdi32 imm32)
elseif(APPLE)
    target_link_libraries(imgui PUBLIC "-framework OpenGL")
else()
    set(OpenGL_GL_PREFERENCE GLVND)
    find_package(OpenGL REQUIRED)
    target_link_libraries(imgui PUBLIC OpenGL::GL ${CMAKE_DL_LIBS})
endif()

# ---------------------------------------------------------------------------
# Приложение
# ---------------------------------------------------------------------------
add_executable(${FOX_APP_NAME}
    src/main.cpp
    src/core/App.cpp
    src/core/Fonts.cpp
    src/game/FoxGame.cpp
    src/game/LevelGen.cpp
    src/game/Spawner.cpp
    src/game/Entities.cpp
    src/game/GameUI.cpp)
target_include_directories(${FOX_APP_NAME} PRIVATE src)
target_link_libraries(${FOX_APP_NAME} PRIVATE imgui)

if(MSVC)
    target_compile_options(${FOX_APP_NAME} PRIVATE /utf-8 /W4)
else()
    target_compile_options(${FOX_APP_NAME} PRIVATE -Wall -Wextra)
endif()

# Папка assets/ (свои шрифты, картинки) копируется рядом с exe
if(EXISTS ${CMAKE_SOURCE_DIR}/assets)
    add_custom_command(TARGET ${FOX_APP_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:${FOX_APP_NAME}>/assets)
endif()

# Эмодзи-шрифт: качается один раз при конфигурации, кладётся в assets/fonts/emoji.ttf
if(FOX_BUNDLE_EMOJI_FONT AND NOT EXISTS ${CMAKE_SOURCE_DIR}/assets/fonts/emoji.ttf)
    set(FOX_EMOJI_TTF ${CMAKE_BINARY_DIR}/fox_fonts/emoji.ttf)
    if(NOT EXISTS ${FOX_EMOJI_TTF})
        message(STATUS "Скачиваю Twemoji.Mozilla.ttf ...")
        file(DOWNLOAD
            https://github.com/mozilla/twemoji-colr/releases/download/v0.7.0/Twemoji.Mozilla.ttf
            ${FOX_EMOJI_TTF}.part STATUS dl_status TLS_VERIFY ON)
        list(GET dl_status 0 dl_code)
        if(dl_code EQUAL 0)
            file(RENAME ${FOX_EMOJI_TTF}.part ${FOX_EMOJI_TTF})
        else()
            file(REMOVE ${FOX_EMOJI_TTF}.part)
            message(WARNING "Не удалось скачать эмодзи-шрифт: ${dl_status}. "
                            "Положите любой .ttf с эмодзи в assets/fonts/emoji.ttf")
        endif()
    endif()
    if(EXISTS ${FOX_EMOJI_TTF})
        add_custom_command(TARGET ${FOX_APP_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:${FOX_APP_NAME}>/assets/fonts
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${FOX_EMOJI_TTF}
                    $<TARGET_FILE_DIR:${FOX_APP_NAME}>/assets/fonts/emoji.ttf)
    endif()
endif()

# Скрыть консоль в Windows Release (работает и для MSVC, и для MinGW)
if(MINGW)
    target_link_options(${FOX_APP_NAME} PRIVATE $<$<CONFIG:Release>:-mwindows>)
elseif(MSVC)
    # Оставляем обычный main() вместо WinMain
    target_link_options(${FOX_APP_NAME} PRIVATE
        $<$<CONFIG:Release>:/SUBSYSTEM:WINDOWS>
        $<$<CONFIG:Release>:/ENTRY:mainCRTStartup>)
endif()
