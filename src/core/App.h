#pragma once
// ============================================================================
//  Fox ImGui Template — ядро приложения.
//  Этот файл обычно трогать не нужно: свою программу пиши в src/main.cpp,
//  унаследовавшись от fox::App и переопределив OnUI().
// ============================================================================
#include <imgui.h>
#include <string>

struct GLFWwindow;
struct GLFWmonitor;

namespace fox {

struct AppConfig {
    std::string title       = "Fox App";
    int   width             = 1280;
    int   height            = 720;
    bool  borderless        = true;   // без системной рамки, рисуем свой заголовок
    bool  transparent       = false;  // прозрачный холст (сквозь окно видно рабочий стол)
    bool  docking           = true;   // перетаскивание и стыковка панелей
    bool  multiViewports    = false;  // панели можно вытаскивать за пределы окна
    bool  vsync             = true;
    bool  startFullscreen   = false;
    float fontSize          = 18.0f;
    ImVec4 clearColor       = ImVec4(0.08f, 0.08f, 0.10f, 1.0f); // фон холста
    const char* iniFile     = "imgui.ini"; // nullptr — не сохранять раскладку панелей
};

// Информация о мониторе, на котором сейчас окно
struct MonitorInfo {
    std::string name;
    int   width = 0, height = 0;     // разрешение (видеорежим), пиксели
    int   refreshRate = 0;           // Гц
    int   workX = 0, workY = 0, workW = 0, workH = 0; // рабочая область без панели задач
    float scaleX = 1.0f, scaleY = 1.0f;               // масштаб ОС (125% = 1.25)
};

class App {
public:
    explicit App(AppConfig cfg = {});
    virtual ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    int Run();          // главный цикл, возвращает код выхода

    // --- Управление окном -------------------------------------------------
    void SetFullscreen(bool on);
    void ToggleFullscreen() { SetFullscreen(!m_fullscreen); }
    bool IsFullscreen() const { return m_fullscreen; }
    void ToggleMaximize();
    void Minimize();
    void Close();
    void SetTitle(const std::string& title);

    MonitorInfo CurrentMonitor() const;       // монитор под окном
    ImVec2 WindowSize() const;                // логический размер окна
    ImVec2 FramebufferSize() const;           // реальные пиксели холста
    GLFWwindow* Window() const { return m_window; }
    const AppConfig& Config() const { return m_cfg; }

protected:
    // --- Переопределяй в своей программе ---------------------------------
    virtual void OnStart() {}      // один раз: окно и ImGui уже созданы
    virtual void OnCanvas() {}     // каждый кадр: рисование ПРЯМО В ОКНЕ (фон, на весь размер)
    virtual void OnUI() {}         // каждый кадр: панели ImGui::Begin/End (двигаются, докаются)
    virtual void OnMenuBar() {}    // пункты меню в верхней полосе (ImGui::BeginMenu)
    virtual void OnShutdown() {}
    virtual void OnFileDrop(const char* /*path*/) {} // в окно перетащили файл

    float TitleBarHeight() const { return m_titleBarHeight; }

private:
    bool BeginCanvas();
    void EndCanvas();
    void Frame();        // один кадр (события => ImGui => рендер)
    bool TitleButton(const char* id, int kind, ImVec2 size);
    bool Init();
    void Shutdown();
    void DrawTitleBar();
    void DrawResizeGrip();
    void HandleHotkeys();
    GLFWmonitor* MonitorUnderWindow() const;

    static void DropCallback(GLFWwindow* w, int count, const char** paths);

    // --- Веб (Emscripten) ----------------------------------------------------
    // Цикл крутит браузер через emscripten_set_main_loop, а не while, поэтому
    // step-функция живёт вне класса и вызывает приватные Frame/Shutdown.
    friend void EmscriptenMainLoopStep(void* userData);

#ifdef __EMSCRIPTEN__
    void EmscriptenRunStep();    // один шаг браузерного цикла
#endif

    AppConfig   m_cfg;
    GLFWwindow* m_window = nullptr;
    bool  m_fullscreen = false;
    bool  m_useOwnTitleBar = false;
    int   m_savedX = 0, m_savedY = 0, m_savedW = 0, m_savedH = 0;
    float m_titleBarHeight = 0.0f;
    ImGuiID m_dockspaceId = 0;

    // перетаскивание окна за свой заголовок
    bool   m_dragging = false;
    double m_dragOffX = 0, m_dragOffY = 0;
    // изменение размера за уголок
    bool   m_resizing = false;
};

} // namespace fox
