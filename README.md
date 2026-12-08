# 🦊 Fox Game 2D — шаблон Dear ImGui (Windows / Linux)

Поверх шаблона собрана игра **«🦊 Лисичка и Волк»** — погоня по
лабиринтуrecursive division с flow-field-навигацией волка.

Что умеет из коробки:
- окно без системной рамки со своим заголовком (перетаскивание, двойной клик — развернуть, кнопки _ □ ✕, уголок для изменения размера);
- **F11 / Alt+Enter** — полный экран на том мониторе, где сейчас окно;
- информация о мониторе: разрешение, частота, рабочая область, масштаб ОС (`CurrentMonitor()`);
- рисование прямо в окне (`OnCanvas`), а не только в плавающих панелях;
- докинг панелей (тащи панель за заголовок к краю окна);
- кириллица и **цветные эмодзи** 🦊🔥🚀 — пиши их прямо в строках;
- HiDPI (125%/150%), drag&drop файлов в окно, раскладка панелей сохраняется в `imgui.ini`.

## 🎮 Игра «Лисичка и Волк»

- **Лиса** бегает (WASD / стрелки) и растёт от каждого съеденного яблока
  (r 14 → 28, ×2 за 200 яблок).
- **Волк** гонится за лисой по **flow-field** (BFS по навигационной сетке
  от лисы, 8-связность, пересчёт каждые 0.12с) — идёт по кратчайшему пути,
  не тычась в стены. При прямой видимости — прямой рывок.
- **Второй волк** 🐺🐺 выходит на охоту при **200 яблоках**: бежит в
  «нос» лисы (точка на 4 радиуса лисы впереди по её взгляду). Если лиса
  смотрит в стену — цель «отзеркаливается» ray-cast'ом на стену. У второго
  волка своё flow-field-поле (BFS от точки прицела). Тоже отнимает жизнь.
- **Яблоки** — счёт; **капканы** — урон и перезарядка; **3 жизни** +
  неуязвимость после урона.
- **Защита счёта и рекорда от Cheat Engine** — `m_score` и `m_best` живут
  не как `int`, а как `SafeInt` (`src/core/SafeInt.h`): в памяти лежит
  `value ^ случайный ключ`, наружу тип ведёт себя как обычный `int`.
  Прочитать значение через «exact value»-сканирование (CE / DevTools Memory)
  нельзя — нужен ещё и случайный ключ. Рекорд — только в памяти процесса
  (реестра/localStorage нет), поэтому он и защищён. Подробно — в
  [HISTORY.md, раздел 9](HISTORY.md#9-примитивная-защита-от-cheat-engine-safeint).
- **Уровень** генерируется алгоритмом **recursive division**: камера 25×14
  клеток (по 63px) делится стенами вдоль длинной стороны, в каждой стене —
  ровно один проём 2 клетки (**126px**) — растущая лиса и волк протискиваются.
  Связность по построению + страховка flood-fill'ом (8-связный, clearance 20).

Управление: **WASD/стрелки** — бег, **P** — пауза, **R** — рестарт,
**N** — новое поле, **Space** — рестарт (на экране смерти), **F11** — полный экран.
Отладочные оверлеи (меню «Вид»): стены, навигационная сетка, векторы
flow-field, радиусы/видимость.

Подробная история разработки — в [HISTORY.md](HISTORY.md).

## Структура

```
src/main.cpp          ← точка входа: AppConfig + FoxGame
src/core/App.*        ← окно, цикл, полный экран, заголовок, тема (обычно не трогать)
src/core/SafeInt.h    ← «безопасный» int: значение ^ случайный ключ (защита от CE)
src/core/Fonts.*      ← поиск шрифтов по системе
src/game/Math.h       ← 2D-векторы, отрезки, коллизии
src/game/LevelGen.*   ← генерация уровня: recursive division, flood-fill связности
src/game/NavGrid.h    ← flow-field навигация волка (2 поля), проверки уровня
src/game/Spawner.*    ← генерация предметов: капканы, яблоки, спавн точек
src/game/Entities.*   ← генерация персонажей: Actor, отрисовка лисы и волка
src/game/GameUI.*     ← генерация UI: HUD, панель инструментов, экран смерти, настройки
src/game/FoxGame.*    ← вся игровая логика: цикл, коллизии, AI волков, камера, счёт (SafeInt)
assets/               ← (необязательно) свои шрифты/картинки, копируются рядом с exe
```

Минимальная программа:

```cpp
class MyApp : public fox::App {
    using fox::App::App;
    void OnCanvas() override { ImGui::Text("Рисую прямо в окне 🦊"); }
    void OnUI() override {
        ImGui::Begin("Панель");
        if (ImGui::Button("Полный экран")) ToggleFullscreen();
        ImGui::End();
    }
};
int main() { fox::AppConfig cfg; cfg.title = "Моя прога"; return MyApp(cfg).Run(); }
```

Справочник всех виджетов: меню **Вид → ImGui Demo** (код в `imgui_demo.cpp`).

## Сборка

### Windows (MSYS2 UCRT64)
```bash
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja git
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```
Получается один статический `.exe` без DLL и без консоли (в Debug консоль остаётся для `printf`).
Visual Studio тоже работает: «Открыть папку» → CMake подхватится сам.

### Web (Emscripten / WASM)

Одна кодовая база на **Windows + Linux + Web**: GLFW берётся из emscripten-порта
`contrib.glfw3` (pongasoft, GLFW 3.4 API), GL-функции — glad (OpenGL 3.3 → WebGL2),
шрифты (Tahoma + Twemoji) и ассеты упаковываются в MEMFS (`--preload-file assets@assets`).

```bash
# один раз: emsdk 3.1.70+ и активация
emsdk install latest
emsdk activate latest
# Windows: .ps1-скрипты режет execution policy — используем .bat
cmd /c D:\Builds\emsdk\emsdk.bat

cmake -S . -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_TOOLCHAIN_FILE=D:/Builds/emsdk/upstream/emscripten/cmake/Modules/Platform/Emscripten.cmake
cmake --build build-web
# запуск:
python -m http.server -d build-web 8080
#   → http://localhost:8080/FoxAppTestCpp.html
```

Генерится `FoxAppTestCpp.html` (shell + js + wasm + preload-данные). Открывать
**через http** (fetch `.wasm`/`.data`), не `file://`. Управление — как в нативе:
WASD/стрелки, P, R, N, F11 (полный экран через браузерный Fullscreen API; canvas
резайзится под «окно» — `MakeCanvasResizable(m_window, "window")`).

Что важно в `CMakeLists.txt` (всё под `if(EMSCRIPTEN)`):

- **`set(WIN32)`/`set(UNIX 1)` + `CMAKE_PROJECT_INCLUDE_BEFORE` → `cmake/EmscriptenFix.cmake`** —
  CMake 4.5 на Windows-хосте ставит `WIN32=1` из внутреннего кода ПОСЛЕ тулчейна;
  FreeType проверяет `if(WIN32)` и тянет `builds/windows/ftsystem.c` (windows.h) +
  `enable_language(RC)`. Хук после `project()` сбрасывает `WIN32`/`APPLE` и ставит
  `FT_WITH_RESOURCE_FILE=OFF` → freetype берёт POSIX-ветки (`src/base/ftsystem.c`).
- **glad `EXTENSIONS REPRODUCIBLE LOADER`** — баг v2.0.8: unparsed-аргументы
  `glad_add_library` подмешиваются в `--api`; `LOADER` (и REPRODUCIBLE) передаём
  через `EXTENSIONS` (парсятся как unparsed, но в `GLAD_API` не попадают).
- **`CMAKE_EXECUTABLE_SUFFIX=.html`** — Emscripten.cmake ставит `.js`; суффикс `.js`
  даёт emcc `OFormat.JS` и shell.html **игнорируется** (генерится голое JS).
  С `.html` — `OFormat.HTML`: shell + js + wasm в одном файле (как exe → .html).
  `--shell-file`/`--output_emscripten` парсятся только при `OFormat.HTML`.
- **Порт GLFW**: `--use-port=contrib.glfw3` в compile И link opts; `SetNextWindowCanvasSelector("#canvas")`
  до `glfwCreateWindow`, `MakeCanvasResizable(m_window, "window")` после; свой
  заголовок отключается (`m_useOwnTitleBar=false`). Полноэкранный режим —
  `emscripten::glfw3::RequestFullscreen(window, false, true)` + `IsWindowFullscreen()`
  для синка Esc (`Frame()`), выход через `EM_ASM({ document.exitFullscreen(); })`.
- **main loop** — `emscripten_set_main_loop_arg(..., 0, /*simulate_infinite_loop=*/1)`:
  `main()` не возвращается, поэтому деструкторы не вызывают `Shutdown()` →
  `emscripten_cancel_main_loop()` до первого кадра. `Frame()` вынесен из `Run()`,
  close-order: `OnShutdown()` → `emscripten_cancel_main_loop()` → `Shutdown()`.
- **`-sEXIT_RUNTIME=0`** — браузерное приложение живёт до закрытия вкладки; при
  `EXIT_RUNTIME=1` отмена цикла превращается в `exitJS` → `runtimeExited = true`,
  и кадры навсегда становятся no-op.
- **`-sMIN_WEBGL_VERSION=2` + `#version 300 es`** — порт `contrib.glfw3` создаёт
  контекст без `majorVersion`, и с одним `-sMAX_WEBGL_VERSION=2` получается
  WebGL1; шейдер ImGui с `#version 330`/`300 es` там не компилируется, и экран
  остаётся пустым.
- **FreeType**: `FT_DISABLE_PNG ON`, `FT_DISABLE_HARFBUZZ/BROTLI/BZIP2/ZLIB ON`.
- **`-sMAIN_MODULE=1` не нужен**: он включает SIDE_MODULE-механику → `-fPIC`/`-pie`
  и `wasm-ld` ругается на relocation'ы non-PIC объектов.

### Linux (Debian / Ubuntu / Astra)
```bash
sudo apt install build-essential cmake git libgl-dev libpng-dev \
     libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev \
     libwayland-dev libxkbcommon-dev wayland-protocols
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/FoxAppTestCpp
```
Fedora: `sudo dnf install gcc-c++ cmake git mesa-libGL-devel libpng-devel libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel wayland-devel libxkbcommon-devel`

Запускать можно из любой папки — шрифты ищутся относительно exe.

## Настройки (`fox::AppConfig` в `main()`)

| Поле | По умолчанию | Что делает |
|---|---|---|
| `borderless` | `true` | свой заголовок вместо системного |
| `transparent` | `false` | прозрачный холст; прозрачность — `clearColor.w` |
| `docking` | `true` | стыковка панелей |
| `multiViewports` | `false` | панели можно вытаскивать за пределы окна |
| `startFullscreen` | `false` | стартовать в полном экране |
| `fontSize` | `18` | размер шрифта |
| `clearColor` | тёмный | цвет фона холста |

## Шрифты и эмодзи

Порядок поиска: `assets/fonts/main.ttf` / `emoji.ttf` рядом с exe → системные
(Windows: Segoe UI + Segoe UI Emoji; Linux: Noto Sans / DejaVu Sans).

В Linux стандартный Noto Color Emoji хранит эмодзи PNG-картинками фиксированного
размера, ImGui их не рисует. Поэтому CMake один раз скачивает векторный цветной
**Twemoji** (Mozilla, [CC-BY 4.0](https://github.com/mozilla/twemoji-colr)) и кладёт его в `assets/fonts/emoji.ttf`
рядом с exe. Отключить: `-DFOX_BUNDLE_EMOJI_FONT=OFF`.

Если символ есть и в основном шрифте, и в эмодзи-шрифте (например ❤ или ⚠),
берётся из основного — монохромный. Нужен цветной — бери эмодзи без «текстового» двойника (🧡).

## Подводные камни

- **Wayland** не даёт приложению двигать своё окно, поэтому шаблон по умолчанию запускается через X11 (XWayland).
  Нативный Wayland: `FOX_WAYLAND=1 ./FoxAppTestCpp` — тогда рамка будет системной.
- Рисуя через `ImDrawList`, бери **экранные** координаты: `ImGui::GetCursorScreenPos()` / `GetWindowPos()`,
  а не `GetCursorPos()` (та — относительно окна). После ручной отрисовки вызывай `ImGui::Dummy(size)`,
  чтобы зарезервировать место.
- Нужен OpenGL 3.3. На старых виртуалках без GPU: `LIBGL_ALWAYS_SOFTWARE=1`.

## 🤖 Чем сделано

Проект (шаблон + игра «Лисичка и Волк») разрабатывался в связке:

- **Модель:** Qwen4 35B (A3B MoE), контекстное окно **128k токенов**.
- **Среда:** OpenCode в дефолтных настройках — **без дополнительных скиллов,
  MCP-серверов и тулзов**, только базовый набор OpenCode (чтение/запись
  файлов, grep/glob, shell, webfetch).
- **Сборка:** CMake + Ninja, C++17, `-Wall -Wextra`, статический `.exe`
  (MSYS2 UCRT64 g++).
- Вся хронология разработки — от голого шаблона до flow-field-лабиринта
  со второго волком — зафиксирована в [HISTORY.md](HISTORY.md).
- **Веб-порт:** всё до пустого экрана сделал Qwen4 35B, но причину он ~4 часа
  искал по неверному следу (`EXIT_RUNTIME`). Настоящую причину — деструктор
  временного `App`, desktop-GLSL и WebGL1 вместо WebGL2 — нашёл
  **DeepSeek V4.1 Flash** (подробности: [HISTORY.md, раздел 8](HISTORY.md#8-webwasm-пустой-canvas-и-кто-нашёл-причину)).

  Протестить веб версию можно тут:
  https://foxhardsoftness.ru/games
