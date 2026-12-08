#include "game/GameUI.h"

#include <algorithm>
#include <cmath>

namespace fox {

// -----------------------------------------------------------------------------
//  Колбэки для кнопок UI (FoxGame регистрирует их при создании)
// -----------------------------------------------------------------------------
namespace {
std::function<void()> g_onNewGame;
std::function<void()> g_onRestart;
}

void SetUICallbacks(std::function<void()> onNewGame,
                    std::function<void()> onRestart) {
    g_onNewGame = std::move(onNewGame);
    g_onRestart = std::move(onRestart);
}

void UIRequestNewGame() { if (g_onNewGame) g_onNewGame(); }
void UIRequestRestart()  { if (g_onRestart)  g_onRestart();  }

// -----------------------------------------------------------------------------
//  Рост лисы: линейный от 14 до maxRadius за scorePerMax яблок.
//  Старый радиус 14, максимум ×2 (28) за 200 яблок.
// -----------------------------------------------------------------------------
GrowthResult GameUI::GrowForApple(float currentRadius, float maxRadius,
                                  int score, int scorePerMax) {
    const float startRadius = 14.0f;
    const float t = std::min(1.0f, (float)score / (float)scorePerMax);
    const float target = startRadius + (maxRadius - startRadius) * t;
    const float newRadius = std::min(maxRadius, std::max(currentRadius, target));
    return {newRadius, newRadius >= maxRadius - 0.01f};
}

// -----------------------------------------------------------------------------
//  HUD: сердечки, счёт, рекорд, размер лисы, пауза.
//  Позиция: слева, ниже title bar (с отступом).
// -----------------------------------------------------------------------------
void GameUI::DrawHUD(const Actor& fox, const Actor& /*wolf*/,
                     const SafeInt& score, const SafeInt& best,
                     float lives, State state, float titleBarHeight) {
    const float hudY = titleBarHeight + 40.0f;  // ниже title bar с запасом

    // Расшифровка — один раз за кадр, в локальные int. Виджеты получают
    // уже int, но значение в памяти (SafeInt) по-прежнему key ^ value.
    const int scoreI = score.Get();
    const int bestI  = best.Get();

    ImGui::SetNextWindowPos(ImVec2(14, hudY));
    ImGui::SetNextWindowBgAlpha(0.55f);
    ImGui::Begin("##HUD", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings |
                 ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav);

    // Сердечки: ❤️ полная, 💔 частичная, 🖤 пустая
    const int fullLives = (int)std::floor(lives + 0.001f);
    std::string hearts;
    for (int i = 0; i < 3; ++i) {
        if (i < fullLives)           hearts += "❤️ ";
        else if ((float)i < lives)   hearts += "💔 ";
        else                         hearts += "🖤 ";
    }
    ImGui::Text("%s", hearts.c_str());

    ImGui::Text("🍎 Яблоки: %d", scoreI);
    ImGui::Text("🏆 Рекорд: %d", bestI);
    ImGui::Text("Размер лисы: %.1fx", fox.radius / 14.0f);
    if (scoreI >= 200)
        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "🐺 Второй волк на охоте!");

    if (state == State::Paused)
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "⏸ Пауза (P)");

    ImGui::End();
}

// -----------------------------------------------------------------------------
//  Tool Panel: справа, вкладки «Управление» и «Статистика».
//  Настройки переехали в меню «Настройки» сверху.
// -----------------------------------------------------------------------------
void GameUI::DrawToolPanel(const Actor& fox) {
    const float panelW = 300.0f;  // расширено с 280
    const float panelX = ImGui::GetIO().DisplaySize.x - panelW - 14.0f;
    const float panelY = 24.0f + 10.0f;  // ниже title bar (опущено)

    ImGui::SetNextWindowPos(ImVec2(panelX, panelY), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(panelW, 0), ImGuiCond_FirstUseEver);
    ImGui::Begin("🔧 Инструменты", nullptr,
                 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);

    if (ImGui::BeginTabBar("##ToolTabs")) {
        // --- Вкладка: Управление ---
        if (ImGui::BeginTabItem("🎮 Управление")) {
            ImGui::TextDisabled("WASD / стрелки — бег");
            ImGui::TextDisabled("P — пауза");
            ImGui::TextDisabled("R — рестарт");
            ImGui::TextDisabled("N — новое поле");
            ImGui::TextDisabled("Space — рестарт (на экране смерти)");
            ImGui::TextDisabled("F11 — полный экран");
            ImGui::Separator();
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(20, 8));
            if (ImGui::Button("🔄 Новое поле")) UIRequestNewGame();
            ImGui::SameLine();
            if (ImGui::Button("🔁 Рестарт"))    UIRequestRestart();
            ImGui::PopStyleVar();
            ImGui::EndTabItem();
        }

        // --- Вкладка: Статистика ---
        if (ImGui::BeginTabItem("📊 Статистика")) {
            ImGui::Text("Радиус лисы: %.1f", fox.radius);
            ImGui::Text("Макс. радиус: %.1f", m_settings.maxRadius);
            ImGui::Text("Скорость лисы: %.0f", m_settings.foxSpeed);
            ImGui::Text("Скорость волка: %.0f", m_settings.wolfSpeed);
            ImGui::Text("Капканов: %d", m_settings.trapCount);
            ImGui::Text("Яблок: %d", m_settings.appleCount);
            ImGui::Separator();
            ImGui::Text("Урон капкана: %.2f ❤", m_settings.trapDamage);
            ImGui::Text("Неуязвимость: %.1f с", m_settings.invulnTime);
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}

// -----------------------------------------------------------------------------
//  Экран смерти: центрирование по viewport
// -----------------------------------------------------------------------------
void GameUI::DrawDeathScreen(const SafeInt& score, const SafeInt& best,
                             bool newRecord) {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowBgAlpha(0.85f);

    ImGui::SetNextWindowPos(ImVec2(vp->GetWorkCenter().x, vp->GetWorkCenter().y),
                            ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(0, 0), ImGuiCond_FirstUseEver);

    // Расшифровка один раз за кадр (см. DrawHUD).
    const int scoreI = score.Get();
    const int bestI  = best.Get();

    ImGui::Begin("Смерть 🦊", nullptr,
                 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.25f, 1.0f), "Лису догнал волк!");
    ImGui::Separator();
    ImGui::Text("Счёт:   🍎 %d", scoreI);
    ImGui::Text("Рекорд: 🏆 %d", bestI);
    if (newRecord && scoreI > 0)
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "✨ Новый рекорд!");
    ImGui::Spacing();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(24, 10));
    if (ImGui::Button("🔁 Рестарт (Space)")) UIRequestRestart();
    ImGui::SameLine();
    if (ImGui::Button("🔄 Новое поле"))      UIRequestNewGame();
    ImGui::PopStyleVar();
    ImGui::End();

    // Перевычисляем позицию каждый кадр для корректного центрирования
    if (ImGui::IsWindowAppearing()) {
        const ImVec2 winSize = ImGui::GetWindowSize();
        ImGui::SetNextWindowPos(
            ImVec2(vp->GetWorkCenter().x - winSize.x * 0.5f,
                   vp->GetWorkCenter().y - winSize.y * 0.5f),
            ImGuiCond_Always);
    }
}

// -----------------------------------------------------------------------------
//  Меню «Настройки» (сверху, рядом с «Игра» и «Вид»)
// -----------------------------------------------------------------------------
void GameUI::DrawSettingsMenu(State state) {
    if (ImGui::BeginMenu("Настройки")) {
        ImGui::SliderFloat("Скорость лисы",   &m_settings.foxSpeed,   120.0f, 500.0f);
        ImGui::SliderFloat("Скорость волка",  &m_settings.wolfSpeed,   60.0f, 400.0f);
        ImGui::SliderFloat("Урон капкана",    &m_settings.trapDamage,  0.25f, 3.0f, "%.2f ❤");
        ImGui::SliderInt("Капканов",          &m_settings.trapCount,   1,      60);
        ImGui::SliderInt("Яблок",             &m_settings.appleCount,  1,      40);
        ImGui::SliderFloat("Макс. размер",    &m_settings.maxRadius,   20.0f, 360.0f);
        ImGui::SliderFloat("Неуязвимость",    &m_settings.invulnTime,  0.5f,  4.0f,  "%.1f с");
        ImGui::Separator();
        ImGui::Checkbox("Показать стены", &m_settings.showWalls);
        ImGui::Checkbox("Отладка",        &m_settings.debug);
        ImGui::EndMenu();
    }
    (void)state;
}

} // namespace fox
