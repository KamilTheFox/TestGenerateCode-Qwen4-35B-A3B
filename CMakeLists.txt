cmake_minimum_required(VERSION 3.16)
project(FoxAppTestCpp LANGUAGES C CXX)

# ---------------------------------------------------------------------------
 # Web (Emscripten): фикс платформенных переменных.
 #   CMake 4.5 на Windows-хосте выставляет WIN32=1 из внутреннего кода ПОСЛЕ
 #   подключения тулчейна (Emscripten.cmake делает set(WIN32), но CMake
 #   перевыставляет обратно). FreeType проверяет if(WIN32) и тянет
 #   builds/windows/ftsystem.c (windows.h) + enable_language(RC).
 #   Три слоя фикса:
 #   1. WIN32/APPLE/UNIX переопределяем сразу после project()
 #   2. CMAKE_PROJECT_INCLUDE_BEFORE — хук после project() (когда CMake уже
 #      вычислил платформенные переменные, но до FetchContent_MakeAvailable)
 #   3. FT_WITH_RESOURCE_FILE=OFF + windres на всякий случай
 # ---------------------------------------------------------------------------
if(EMSCRIPTEN)
    set(WIN32)       # не Windows, а Emscripten/WASM
    set(APPLE)
    set(UNIX 1)      # POSIX-совместимый таргет

    # Хук после project(): CMake только что вычислил WIN32=1 — сбрасываем
    set(CMAKE_PROJECT_INCLUDE_BEFORE
        "${CMAKE_CURRENT_LIST_DIR}/cmake/EmscriptenFix.cmake")
endif()

# ---------------------------------------------------------------------------
 # Настройки шаблона (можно менять через -D... при конфигурации)
 # ---------------------------------------------------------------------------
option(FOX_ENABLE_FREETYPE "FreeType: цветные эмодзи и более чёткий текст" ON)
# Веб (Emscripten): GLFW берётся из порта contrib.glfw3 (pongasoft/emscripten-glfw,
# GLFW 3.4 API), а GL-функции грузятся ГЛОБАЛЬНО (-sGLOBALIZE_LOADER), потому что
# порт вызывает glClear/glViewport/... напрямую, без загрузчика (glad LOCAL).
if(EMSCRIPTEN)
    option(FOX_GLAD_LOADER "glad: глобальный загрузчик (веб)" ON)
else()
    option(FOX_GLAD_LOADER "glad: глобальный загрузчик (веб)" OFF)
endif()
set(FOX_GLAD_LOADER_FLAG "")
if(FOX_GLAD_LOADER)
    set(FOX_GLAD_LOADER_FLAG LOADER)
endif()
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

# ---------------------------------------------------------------------------
 # Web: общие флаги компиляции/ликовки.
 #   --use-port=contrib.glfw3   — GLFW 3.4 поверх canvas/WebGL (compile + link!)
 #   -sMAX_WEBGL_VERSION=2      — разрешить WebGL2
 #   -sMIN_WEBGL_VERSION=2      — ТРЕБОВАТЬ WebGL2. Порт contrib.glfw3 создаёт
 #                                контекст через GL.createContext() без
 #                                majorVersion, поэтому без MIN_WEBGL_VERSION=2
 #                                получится WebGL1 (GLSL ES 1.00) и шейдер
 #                                ImGui "#version 300 es" не скомпилируется.
 #   -sALLOW_MEMORY_GROWTH      — памяти растёт по мере надобности
 #   --preload-file assets      — шрифты в MEMFS (системных шрифтов в браузере нет)
 #   --shell-file               — наш HTML с canvas и прогресс-баром
 #   -sEXIT_RUNTIME=0           — НЕ завершать рантайм. Браузерное приложение
 #                                живёт до закрытия вкладки; при EXIT_RUNTIME=1
 #                                отмена main loop (emscripten_cancel_main_loop)
 #                                превращается в exitJS() => runtimeExited=true
 #                                и все кадры навсегда становятся no-op.
 # ---------------------------------------------------------------------------
if(EMSCRIPTEN)
    # Emscripten.cmake ставит CMAKE_EXECUTABLE_SUFFIX=.js => суффикс .js =>
    # emcc: OFormat.JS => shell.html игнорируется (генерится голое JS).
    # Меняем на .html => OFormat.HTML => shell.html подставляется (shell + js +
    # wasm в одном .html, как exe -> .html у нативной сборки).
    set(CMAKE_EXECUTABLE_SUFFIX ".html" CACHE STRING "" FORCE)
    set(FOX_PORT_OPTS "--use-port=contrib.glfw3")
    set(FOX_LINK_OPTS
        -sMAX_WEBGL_VERSION=2
        -sMIN_WEBGL_VERSION=2
        -sALLOW_MEMORY_GROWTH=1
        -sINITIAL_MEMORY=256MB
        -sEXIT_RUNTIME=0
        -sFORCE_FILESYSTEM=1
        "-g" "-gseparate-dwarf"
        "--preload-file=${CMAKE_SOURCE_DIR}/assets@assets"
        "--shell-file=${CMAKE_SOURCE_DIR}/shell.html")
endif()

include(FetchContent)

# ---------------------------------------------------------------------------
 # GLFW (окно, ввод, мониторы)
 #   натив: FetchContent GLFW 3.4;  веб: порт contrib.glfw3 (см. FOX_PORT_OPTS)
 # ---------------------------------------------------------------------------
if(EMSCRIPTEN)
    message(STATUS "GLFW: emscripten-порт (contrib.glfw3), GLFW 3.4 API")
else()
    set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(glfw
        GIT_REPOSITORY https://github.com/glfw/glfw.git
        GIT_TAG        3.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(glfw)
endif()

# ---------------------------------------------------------------------------
 # GLAD 2 (загрузка функций OpenGL 3.3)
 # ---------------------------------------------------------------------------
# Примечание: glad_add_library v2.0.8 подмешивает GG_UNPARSED_ARGUMENTS в API
# (строка `__glad_c_library(... ${GG_UNPARSED_ARGUMENTS} API ${GG_API})`),
# поэтому REPRODUCIBLE и LOADER передаём через EXTENSIONS (парсится как
# unparsed-аргументы __glad_c_library, но в GLAD_API не попадает).
FetchContent_Declare(glad
    GIT_REPOSITORY https://github.com/Dav1dde/glad.git
    GIT_TAG        v2.0.8
    GIT_SHALLOW    TRUE
    SOURCE_SUBDIR  cmake
)
FetchContent_MakeAvailable(glad)

glad_add_library(glad_gl_core_33
    API gl:core=3.3
    EXTENSIONS REPRODUCIBLE ${FOX_GLAD_LOADER_FLAG}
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
    if(WIN32 OR EMSCRIPTEN)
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
if(EMSCRIPTEN)
    # WebGL уже предоставлен Emscripten: -lGL (добавляет порт) + lib/emscripten/libGL.a
    target_link_libraries(imgui PUBLIC GL)
elseif(WIN32)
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

# Web: флаги порта + линковка html/wasm
if(EMSCRIPTEN)
    target_compile_options(${FOX_APP_NAME} PUBLIC ${FOX_PORT_OPTS})
    target_link_options(${FOX_APP_NAME} PUBLIC
        ${FOX_PORT_OPTS}
        ${FOX_LINK_OPTS})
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