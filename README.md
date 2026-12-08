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
src/core/Fonts.*      ← поиск шрифтов по системе
src/game/Math.h       ← 2D-векторы, отрезки, коллизии
src/game/LevelGen.*   ← генерация уровня: recursive division, flood-fill связности
src/game/NavGrid.h    ← flow-field навигация волка (2 поля), проверки уровня
src/game/Spawner.*    ← генерация предметов: капканы, яблоки, спавн точек
src/game/Entities.*   ← генерация персонажей: Actor, отрисовка лисы и волка
src/game/GameUI.*     ← генерация UI: HUD, панель инструментов, экран смерти, настройки
src/game/FoxGame.*    ← вся игровая логика: цикл, коллизии, AI волков, камера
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
