# =============================================================================
#  EmscriptenFix.cmake — хук, подключаемый через CMAKE_PROJECT_INCLUDE_BEFORE.
#
#  Вызывается CMake сразу ПОСЛЕ project(), когда уже вычислены платформенные
#  переменные (WIN32, UNIX, APPLE) но ДО первого FetchContent_MakeAvailable.
#
#  CMake 4.5 на Windows-хосте ставит WIN32=1 из внутреннего кода (платформенный
#  файл хоста), перекрывая set(WIN32) из Emscripten.cmake. FreeType 2.14
#  проверяет if(WIN32) и тянет builds/windows/ftsystem.c (windows.h) +
#  enable_language(RC) — Emscripten-компилятор windows.h не имеет.
#
#  Этот файл:
#   1. Сбрасывает WIN32/APPLE => freetype берёт POSIX-ветки
#      (src/base/ftsystem.c, src/base/ftdebug.c — без windows.h)
#   2. Ставит FT_WITH_RESOURCE_FILE=OFF (ftver.rc не компилируется)
#   3. Находит windres в PATH / MSYS2 (подстраховка на случай RC-зависимостей)
# =============================================================================

set(WIN32)
set(APPLE)
set(UNIX 1)

# FreeType: ресурсный файл не нужен (ftver.rc — версия DLL, под WASM бессмысленна)
set(FT_WITH_RESOURCE_FILE OFF CACHE BOOL "" FORCE)

# Windres: если CMake всё же решит звать enable_language(RC), пусть найдёт
foreach(FOX_RC_CANDIDATE
        "C:/msys64/ucrt64/bin/windres.exe"
        "C:/msys64/mingw64/bin/windres.exe")
    if(EXISTS "${FOX_RC_CANDIDATE}")
        set(CMAKE_RC_COMPILER "${FOX_RC_CANDIDATE}" CACHE FILEPATH "" FORCE)
        break()
    endif()
endforeach()