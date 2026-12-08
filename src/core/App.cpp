#include "core/App.h"
#include "core/Fonts.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>

#include <imgui_internal.h>   // BringWindowToDisplayFront
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#define GL_SILENCE_DEPRECATION
#include <GLFW/glfw3.h>       // подтягивает системный GL-заголовок (glClear, glViewport)

#ifdef __EMSCRIPTEN__
    #include <emscripten/emscripten.h>
    #include <GLFW/emscripten_glfw3.h>   // SetNextWindowCanvasSelector / MakeCanvasResizable / RequestFullscreen
    #ifndef GL_GLEXT_PROTOTYPES
        #define GL_GLEXT_PROTOTYPES      // glfw3.h (GLFW 3.4) объявляет прототипы GL-функций
    #endif
#endif

namespace fox {

static void GlfwErrorCallback(int code, const char* desc) {
    std::fprintf(stderr, "[GLFW] ошибка %d: %s\n", code, desc);
}

App::App(AppConfig cfg) : m_cfg(std::move(cfg)) {}
App::~App() { Shutdown(); }

// ===========================================================================
//  Инициализация
// ===========================================================================
bool App::Init() {
    glfwSetErrorCallback(GlfwErrorCallback);

#if defined(__linux__)
    // На Wayland приложение не может само двигать окно и ставить его позицию,
    // а мульти-вьюпорты ImGui там работают плохо. Поэтому по умолчанию — X11
    // (на Wayland-десктопах это прозрачно работает через XWayland).
    // Принудительно Wayland: запустить с переменной FOX_WAYLAND=1.
    if (!std::getenv("FOX_WAYLAND") && glfwPlatformSupported(GLFW_PLATFORM_X11))
        glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
#endif
    if (!glfwInit()) return false;

    const bool wayland = glfwGetPlatform() == GLFW_PLATFORM_WAYLAND;
    m_useOwnTitleBar = m_cfg.borderless && !wayland;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
    glfwWindowHint(GLFW_DECORATED, m_useOwnTitleBar ? GLFW_FALSE : GLFW_TRUE);
    glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, m_cfg.transparent ? GLFW_TRUE : GLFW_FALSE);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);  // учитывать масштаб 125%/150% в Windows
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);          // покажем после центрирования

#ifdef __EMSCRIPTEN__
    // Canvas = всё окно браузера. Селектор задаём ДО glfwCreateWindow,
    // чтобы порт привязал именно <canvas id="canvas"> из shell.html.
    emscripten::glfw3::SetNextWindowCanvasSelector("#canvas");
#endif

    m_window = glfwCreateWindow(m_cfg.width, m_cfg.height, m_cfg.title.c_str(), nullptr, nullptr);
    if (!m_window) { glfwTerminate(); return false; }

#ifdef __EMSCRIPTEN__
    // Хвост окна прижимается к низу; размер задаёт сам браузер (окно)
    emscripten::glfw3::MakeCanvasResizable(m_window, "window");
#endif

    glfwSetWindowUserPointer(m_window, this);
    glfwSetDropCallback(m_window, DropCallback);
#ifndef __EMSCRIPTEN__
    glfwSetWindowSizeLimits(m_window, 320, 240, GLFW_DONT_CARE, GLFW_DONT_CARE);
#endif

    // Центрируем окно на рабочей области основного монитора
    // (на вебе GLFW/Emscripten сам позиционирует canvas)
#ifndef __EMSCRIPTEN__
    if (!wayland) {
        int mx, my, mw, mh, ww, wh;
        glfwGetMonitorWorkarea(glfwGetPrimaryMonitor(), &mx, &my, &mw, &mh);
        glfwGetWindowSize(m_window, &ww, &wh);
        glfwSetWindowPos(m_window, mx + (mw - ww) / 2, my + (mh - wh) / 2);
    }
#endif
    glfwShowWindow(m_window);
    glfwMakeContextCurrent(m_window);
    glfwSwapInterval(m_cfg.vsync ? 1 : 0);

    // --- Dear ImGui --------------------------------------------------------
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = m_cfg.iniFile;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    if (m_cfg.docking)        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    if (m_cfg.multiViewports && !wayland) io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;

    // --- Стиль: тёмная тема с лисьим оранжевым -------------------------------
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 8.0f;  style.FrameRounding = 5.0f;
    style.GrabRounding   = 5.0f;  style.TabRounding   = 5.0f;
    style.ChildRounding  = 6.0f;  style.PopupRounding = 6.0f;
    style.WindowBorderSize = 1.0f;
    ImVec4* c = style.Colors;
    const ImVec4 fox   (1.00f, 0.55f, 0.15f, 1.00f);
    const ImVec4 foxDim(0.80f, 0.40f, 0.10f, 1.00f);
    c[ImGuiCol_WindowBg]         = ImVec4(0.11f, 0.11f, 0.13f, 1.00f);
    c[ImGuiCol_MenuBarBg]        = ImVec4(0.07f, 0.07f, 0.08f, 1.00f);
    c[ImGuiCol_TitleBgActive]    = ImVec4(0.16f, 0.12f, 0.10f, 1.00f);
    c[ImGuiCol_Header]           = ImVec4(fox.x, fox.y, fox.z, 0.35f);
    c[ImGuiCol_HeaderHovered]    = ImVec4(fox.x, fox.y, fox.z, 0.60f);
    c[ImGuiCol_HeaderActive]     = foxDim;
    c[ImGuiCol_Button]           = ImVec4(fox.x, fox.y, fox.z, 0.30f);
    c[ImGuiCol_ButtonHovered]    = ImVec4(fox.x, fox.y, fox.z, 0.65f);
    c[ImGuiCol_ButtonActive]     = foxDim;
    c[ImGuiCol_FrameBgHovered]   = ImVec4(fox.x, fox.y, fox.z, 0.25f);
    c[ImGuiCol_FrameBgActive]    = ImVec4(fox.x, fox.y, fox.z, 0.40f);
    c[ImGuiCol_CheckMark]        = fox;
    c[ImGuiCol_SliderGrab]       = fox;
    c[ImGuiCol_SliderGrabActive] = foxDim;
    c[ImGuiCol_Tab]              = ImVec4(0.18f, 0.14f, 0.12f, 1.00f);
    c[ImGuiCol_TabHovered]       = ImVec4(fox.x, fox.y, fox.z, 0.65f);
    c[ImGuiCol_TabSelected]      = ImVec4(0.55f, 0.30f, 0.10f, 1.00f);
    c[ImGuiCol_DockingPreview]   = ImVec4(fox.x, fox.y, fox.z, 0.50f);
    c[ImGuiCol_ResizeGrip]       = ImVec4(fox.x, fox.y, fox.z, 0.25f);
    c[ImGuiCol_ResizeGripHovered]= ImVec4(fox.x, fox.y, fox.z, 0.60f);
    c[ImGuiCol_ResizeGripActive] = fox;
    c[ImGuiCol_SeparatorHovered] = ImVec4(fox.x, fox.y, fox.z, 0.60f);
    c[ImGuiCol_NavCursor]        = fox;

    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        style.WindowRounding = 0.0f;            // вытащенные окна — обычные окна ОС
        c[ImGuiCol_WindowBg].w = 1.0f;
    }

    // DPI: масштаб интерфейса под монитор (125% / 150% и т.д.)
    const float dpi = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor());
    style.ScaleAllSizes(dpi);
    style.FontScaleDpi = dpi;
    io.ConfigDpiScaleFonts = true;
    io.ConfigDpiScaleViewports = true;

    // --- Шрифты (кириллица + эмодзи) ----------------------------------------
    LoadedFonts fonts = LoadFonts(m_cfg.fontSize);
#ifdef __EMSCRIPTEN__
    // На вебе emscripten-бэкенд GLFW сам рендерит заголовок в <title>,
    // свой borderless-заголовок не нужен — иначе дублируется и мышь «залипает».
    m_useOwnTitleBar = false;
#endif
    std::printf("[Fox] шрифт: %s\n[Fox] эмодзи: %s%s\n", fonts.mainPath.c_str(),
                fonts.emojiPath.empty() ? "не найден" : fonts.emojiPath.c_str(),
                fonts.colorEmoji ? " (цветные)" : "");

    ImGui_ImplGlfw_InitForOpenGL(m_window, true);
#ifdef __EMSCRIPTEN__
    // WebGL2 понимает только GLSL ES: "#version 330" (desktop GL) даёт
    // "invalid version directive", шейдер не компилируется и ImGui не рисует
    // ни одного пикселя (в консоли — failed to compile vertex shader).
    ImGui_ImplOpenGL3_Init("#version 300 es");
#else
    ImGui_ImplOpenGL3_Init("#version 330");
#endif

    if (m_cfg.startFullscreen) SetFullscreen(true);
    return true;
}

void App::Shutdown() {
    if (!m_window) return;
#ifdef __EMSCRIPTEN__
    // Порт (emscripten-glfw) не умеет glfwTerminate из while-цикла:
    // отменяем цикл и чистим GL/ImGui до DestroyWindow.
    emscripten_cancel_main_loop();
#endif
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(m_window);
    glfwTerminate();
    m_window = nullptr;
}

// ===========================================================================
//  Главный цикл
// ===========================================================================
#ifdef __EMSCRIPTEN__
// Шаг браузерного цикла (requestAnimationFrame => emscripten_set_main_loop).
// Цикл крутит сам эмулятор, а не while, поэтому шаг вынесен в friend-функцию:
// вызывает приватные Frame/Shutdown. При закрытии окна сначала cancel
// (иначе планировщик может успеть позвать шаг повторно => гонка с Shutdown).
void EmscriptenMainLoopStep(void* userData) {
    static_cast<App*>(userData)->EmscriptenRunStep();
}
#endif

int App::Run() {
    if (!Init()) {
        std::fprintf(stderr, "Не удалось создать окно / OpenGL 3.3 контекст\n");
        return 1;
    }
    OnStart();

#ifdef __EMSCRIPTEN__
    // Браузер крутит цикл сам (requestAnimationFrame), а не while:
    // эмулятор из libglfw.js не умеет блокирующий цикл.
    //
    // simulate_infinite_loop = 1 (последний аргумент) обязателен:
    //   * setMainLoop выбросит 'unwind' и main() НЕ вернётся, поэтому
    //     деструкторы (в т.ч. временного App из main.cpp) не выполнятся и не
    //     вызовут Shutdown() → emscripten_cancel_main_loop() до первого кадра;
    //   * exitJS(ret, implicit) после возврата из main не тронет рантайм
    //     (при EXIT_RUNTIME=1 он сделал бы runtimeExited = true).
    // Остановка — только через emscripten_cancel_main_loop() из EmscriptenRunStep.
    emscripten_set_main_loop_arg(EmscriptenMainLoopStep, this, 0, 1);
    return 0;   // управление вернётся сюда только из JS (emscripten_cancel_main_loop)
#else
    while (!glfwWindowShouldClose(m_window)) {
        glfwPollEvents();
        if (glfwGetWindowAttrib(m_window, GLFW_ICONIFIED)) {  // свернуто — не жжём GPU
            ImGui_ImplGlfw_Sleep(10);
            continue;
        }
        Frame();
    }

    OnShutdown();
    Shutdown();
    return 0;
#endif
}

#ifdef __EMSCRIPTEN__
void App::EmscriptenRunStep() {
    if (glfwWindowShouldClose(m_window)) {   // Ctrl+Q / конец => выход
        OnShutdown();
        emscripten_cancel_main_loop();
        Shutdown();
        return;
    }
    Frame();
}
#endif

// Один кадр: события => ImGui-панели => рендер => swap
void App::Frame() {
    glfwPollEvents();
    ImGuiIO& io = ImGui::GetIO();

#ifdef __EMSCRIPTEN__
    // Выход из браузера по Esc (fullscreenchange обрабатывает порт) —
    // синкаем m_fullscreen, иначе F11 не вернёт режим обратно.
    if (m_fullscreen && !emscripten::glfw3::IsWindowFullscreen(m_window))
        m_fullscreen = false;
#endif

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    HandleHotkeys();
    DrawTitleBar();     // верхняя полоса: меню + (если без рамки) кнопки окна

    // 1) Холст — фон всего окна. Создаётся первым => всегда позади панелей.
    if (BeginCanvas()) OnCanvas();
    EndCanvas();

    // 2) Докспейс поверх холста. Центр «прозрачный» для мыши и картинки.
    if (m_cfg.docking)
        m_dockspaceId = ImGui::DockSpaceOverViewport(0, nullptr,
                            ImGuiDockNodeFlags_PassthruCentralNode);

    // 3) Твои панели
    OnUI();

    DrawResizeGrip();

    // --- Рендер -------------------------------------------------------------
    ImGui::Render();
    int fbw, fbh;
    glfwGetFramebufferSize(m_window, &fbw, &fbh);    // реальные пиксели (HiDPI!)
    glViewport(0, 0, fbw, fbh);
    const ImVec4& cc = m_cfg.clearColor;
    const float a = m_cfg.transparent ? cc.w : 1.0f;
    glClearColor(cc.x * a, cc.y * a, cc.z * a, a);   // премультиплицированная альфа
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        GLFWwindow* backup = glfwGetCurrentContext();
        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();
        glfwMakeContextCurrent(backup);
    }
    glfwSwapBuffers(m_window);
}

// ===========================================================================
//  Холст на всё окно
// ===========================================================================
bool App::BeginCanvas() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);    // WorkPos/WorkSize — без строки меню
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::SetNextWindowViewport(vp->ID);
    ImGui::SetNextWindowBgAlpha(0.0f);       // фон даёт glClear (clearColor)
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    const ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;
    const bool open = ImGui::Begin("##FoxCanvas", nullptr, flags);
    ImGui::PopStyleVar(2);
    return open;
}

void App::EndCanvas() { ImGui::End(); }

// ===========================================================================
//  Свой заголовок окна (для окна без рамки) + меню
// ===========================================================================
void App::DrawTitleBar() {
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                        ImVec2(ImGui::GetStyle().FramePadding.x, 7.0f * ImGui::GetStyle().FontScaleDpi));
    const bool open = ImGui::BeginMainMenuBar();
    ImGui::PopStyleVar();
    if (!open) return;

    m_titleBarHeight = ImGui::GetWindowHeight();

    if (m_useOwnTitleBar) {
        ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "%s", m_cfg.title.c_str());
        ImGui::Separator();
    }
    OnMenuBar();

    if (m_useOwnTitleBar && !m_fullscreen) {
        // Кнопки _ □ ✕ справа
        const float btnW = m_titleBarHeight * 1.3f;
        ImGui::SetCursorPosX(ImGui::GetWindowWidth() - btnW * 3.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
        const ImVec2 sz(btnW, m_titleBarHeight);
        const bool maxed = glfwGetWindowAttrib(m_window, GLFW_MAXIMIZED);
        if (TitleButton("##min", 0, sz)) Minimize();
        ImGui::SameLine();
        if (TitleButton("##max", maxed ? 2 : 1, sz)) ToggleMaximize();
        ImGui::SameLine();
        if (TitleButton("##close", 3, sz)) Close();
        ImGui::PopStyleVar(2);

        // Перетаскивание окна за пустое место заголовка
        const bool barHovered = ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered();
        if (barHovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            ToggleMaximize();
        } else if (barHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            m_dragging = true;
            glfwGetCursorPos(m_window, &m_dragOffX, &m_dragOffY);
        }
    }
    ImGui::EndMainMenuBar();

    if (m_dragging) {
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) || m_fullscreen) {
            m_dragging = false;
        } else {
            if (glfwGetWindowAttrib(m_window, GLFW_MAXIMIZED)) glfwRestoreWindow(m_window);
            double cx, cy; int wx, wy;
            glfwGetCursorPos(m_window, &cx, &cy);
            glfwGetWindowPos(m_window, &wx, &wy);
            glfwSetWindowPos(m_window, wx + (int)(cx - m_dragOffX), wy + (int)(cy - m_dragOffY));
        }
    }
}

// Кнопка заголовка; иконку рисуем линиями — не зависим от шрифта.
// kind: 0 свернуть, 1 развернуть, 2 восстановить, 3 закрыть
bool App::TitleButton(const char* id, int kind, ImVec2 size) {
    ImGui::SetCursorPosY(0.0f);
    const bool pressed = ImGui::InvisibleButton(id, size);
    const bool hovered = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (hovered || held) {
        const ImU32 bg = kind == 3 ? IM_COL32(200, 40, 40, held ? 200 : 255)
                                   : ImGui::GetColorU32(held ? ImGuiCol_ButtonActive : ImGuiCol_ButtonHovered);
        dl->AddRectFilled(a, b, bg);
    }
    const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
    const float r = size.y * 0.18f, t = std::max(1.0f, ImGui::GetStyle().FontScaleDpi);
    const ImU32 fg = ImGui::GetColorU32(ImGuiCol_Text);
    switch (kind) {
    case 0: dl->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x + r, c.y), fg, t); break;
    case 1: dl->AddRect(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), fg, 0, 0, t); break;
    case 2: dl->AddRect(ImVec2(c.x - r + 3, c.y - r - 1), ImVec2(c.x + r + 1, c.y + r - 3), fg, 0, 0, t);
            dl->AddRectFilled(ImVec2(c.x - r - 1, c.y - r + 2), ImVec2(c.x + r - 2, c.y + r + 1),
                              ImGui::GetColorU32(ImGuiCol_MenuBarBg));
            dl->AddRect(ImVec2(c.x - r - 1, c.y - r + 2), ImVec2(c.x + r - 2, c.y + r + 1), fg, 0, 0, t); break;
    case 3: dl->AddLine(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), fg, t);
            dl->AddLine(ImVec2(c.x - r, c.y + r), ImVec2(c.x + r, c.y - r), fg, t); break;
    }
    return pressed;
}

// Уголок для изменения размера (у окна без рамки нет системных границ)
void App::DrawResizeGrip() {
    if (!m_useOwnTitleBar || m_fullscreen || glfwGetWindowAttrib(m_window, GLFW_MAXIMIZED))
        return;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float s = 18.0f * ImGui::GetStyle().FontScaleDpi;
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x - s, vp->Pos.y + vp->Size.y - s));
    ImGui::SetNextWindowSize(ImVec2(s, s));
    ImGui::SetNextWindowViewport(vp->ID);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1, 1));
    ImGui::Begin("##FoxResizeGrip", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking |
                 ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing);
    ImGui::PopStyleVar(2);
    ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());

    ImGui::InvisibleButton("##grip", ImVec2(s, s));
    const bool hovered = ImGui::IsItemHovered(), active = ImGui::IsItemActive();
    if (ImGui::IsItemActivated()) {
        m_resizing = true;
        double cx, cy; int ww, wh;
        glfwGetCursorPos(m_window, &cx, &cy);
        glfwGetWindowSize(m_window, &ww, &wh);
        m_dragOffX = ww - cx; m_dragOffY = wh - cy;
    }
    if (m_resizing && active) {
        double cx, cy;
        glfwGetCursorPos(m_window, &cx, &cy);
        glfwSetWindowSize(m_window, (int)(cx + m_dragOffX), (int)(cy + m_dragOffY));
    } else {
        m_resizing = false;
    }
    if (hovered || active) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNWSE);

    const ImU32 col = ImGui::GetColorU32(active ? ImGuiCol_ResizeGripActive
                                       : hovered ? ImGuiCol_ResizeGripHovered
                                                 : ImGuiCol_ResizeGrip);
    const ImVec2 p = ImGui::GetWindowPos();
    ImGui::GetWindowDrawList()->AddTriangleFilled(
        ImVec2(p.x + s, p.y), ImVec2(p.x + s, p.y + s), ImVec2(p.x, p.y + s), col);
    ImGui::End();
}

void App::HandleHotkeys() {
    if (ImGui::IsKeyPressed(ImGuiKey_F11, false) ||
        (ImGui::GetIO().KeyAlt && ImGui::IsKeyPressed(ImGuiKey_Enter, false)))
        ToggleFullscreen();
}

// ===========================================================================
//  Окно, мониторы, полный экран
// ===========================================================================
GLFWmonitor* App::MonitorUnderWindow() const {
    if (GLFWmonitor* m = glfwGetWindowMonitor(m_window)) return m;  // уже fullscreen

    int wx, wy, ww, wh;
    glfwGetWindowPos(m_window, &wx, &wy);
    glfwGetWindowSize(m_window, &ww, &wh);

    int count = 0;
    GLFWmonitor** monitors = glfwGetMonitors(&count);
    GLFWmonitor* best = glfwGetPrimaryMonitor();
    long bestArea = -1;
    for (int i = 0; i < count; ++i) {
        int mx, my;
        glfwGetMonitorPos(monitors[i], &mx, &my);
        const GLFWvidmode* mode = glfwGetVideoMode(monitors[i]);
        if (!mode) continue;
        const int ox = std::max(0, std::min(wx + ww, mx + mode->width)  - std::max(wx, mx));
        const int oy = std::max(0, std::min(wy + wh, my + mode->height) - std::max(wy, my));
        if ((long)ox * oy > bestArea) { bestArea = (long)ox * oy; best = monitors[i]; }
    }
    return best;
}

MonitorInfo App::CurrentMonitor() const {
    MonitorInfo info;
    GLFWmonitor* m = MonitorUnderWindow();
    if (!m) return info;
    if (const char* n = glfwGetMonitorName(m)) info.name = n;
    if (const GLFWvidmode* mode = glfwGetVideoMode(m)) {
        info.width = mode->width; info.height = mode->height;
        info.refreshRate = mode->refreshRate;
    }
    glfwGetMonitorWorkarea(m, &info.workX, &info.workY, &info.workW, &info.workH);
    glfwGetMonitorContentScale(m, &info.scaleX, &info.scaleY);
    return info;
}

void App::SetFullscreen(bool on) {
    if (on == m_fullscreen) return;
#ifdef __EMSCRIPTEN__
    if (on) {
        // Браузерное Fullscreen API: только из пользовательского события
        // (клик/клавиша — F11/Alt+Enter сюда попадают). Порт сам синхронизирует
        // окно и canvas и ставит флаг внутри GLFW.
        emscripten::glfw3::RequestFullscreen(m_window, false, true);
        m_fullscreen = true;   // enter-событие async — фиксируем сразу
    } else {
        // Выход по Esc браузер делает сам (событиеfullscreenchange синкает
        // внутренний флаг GLFW), поэтому проверяем по IsWindowFullscreen,
        // а не по m_fullscreen:
        //   флаг уже сброшен  => пользователь вышел через Esc
        //   флаг ещё стоит    => выходим программно через JS
        if (emscripten::glfw3::IsWindowFullscreen(m_window))
            EM_ASM({ document.exitFullscreen(); });
        m_fullscreen = false;
    }
#else
    if (on) {
        glfwGetWindowPos(m_window, &m_savedX, &m_savedY);
        glfwGetWindowSize(m_window, &m_savedW, &m_savedH);
        GLFWmonitor* mon = MonitorUnderWindow();
        const GLFWvidmode* mode = glfwGetVideoMode(mon);
        // Текущий видеорежим монитора => разрешение не меняется,
        // окно просто растягивается на весь экран (быстрый Alt+Tab).
        glfwSetWindowMonitor(m_window, mon, 0, 0, mode->width, mode->height, mode->refreshRate);
    } else {
        glfwSetWindowMonitor(m_window, nullptr, m_savedX, m_savedY, m_savedW, m_savedH, 0);
    }
    glfwSwapInterval(m_cfg.vsync ? 1 : 0);   // некоторые драйверы сбрасывают vsync
    m_fullscreen = on;
#endif
}

void App::ToggleMaximize() {
    if (m_fullscreen) return;
    if (glfwGetWindowAttrib(m_window, GLFW_MAXIMIZED)) glfwRestoreWindow(m_window);
    else                                                glfwMaximizeWindow(m_window);
}

void App::Minimize() { glfwIconifyWindow(m_window); }
void App::Close()    { glfwSetWindowShouldClose(m_window, GLFW_TRUE); }

void App::SetTitle(const std::string& title) {
    m_cfg.title = title;
    // На вебе glfwSetWindowTitle пишет и в document.title (порт emscripten-glfw)
    glfwSetWindowTitle(m_window, title.c_str());
}

ImVec2 App::WindowSize() const {
    int w, h; glfwGetWindowSize(m_window, &w, &h);
    return ImVec2((float)w, (float)h);
}

ImVec2 App::FramebufferSize() const {
    int w, h; glfwGetFramebufferSize(m_window, &w, &h);
    return ImVec2((float)w, (float)h);
}

void App::DropCallback(GLFWwindow* w, int count, const char** paths) {
    auto* self = static_cast<App*>(glfwGetWindowUserPointer(w));
    for (int i = 0; i < count; ++i) self->OnFileDrop(paths[i]);
}

} // namespace fox
