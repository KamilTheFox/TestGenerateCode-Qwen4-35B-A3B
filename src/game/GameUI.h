#pragma once
// ============================================================================
//  Генерация UI: HUD, панель инструментов, экран смерти, меню настроек.
//
//  Всё рисуется через ImGui-виджеты. Настройки игры приходят снаружи
//  (GameSettings) и меняются через слайдеры/чекбоксы.
// ============================================================================
#include "core/SafeInt.h"
#include "game/Entities.h"
#include "game/LevelGen.h"
#include "game/Math.h"
#include "game/Spawner.h"

#include <imgui.h>

#include <functional>
#include <string>
#include <vector>

namespace fox {

// -----------------------------------------------------------------------------
//  Состояния игры
// -----------------------------------------------------------------------------
enum class State { Playing, Paused, Dead };

// -----------------------------------------------------------------------------
//  Настройки, меняемые в UI (слайдеры в меню «Настройки» и на вкладке панели)
// -----------------------------------------------------------------------------
struct GameSettings {
    float foxSpeed     = 260.0f;
    float wolfSpeed    = 190.0f;
    float trapDamage   = 1.0f;
    int   trapCount    = 14;
    int   appleCount   = 8;
    float maxRadius    = 28.0f;     // максимальный радиус лисы (×2 от 14)
    float invulnTime   = 1.6f;
    bool  showWalls    = true;
    bool  showNavGrid  = false;     // отладочная навигационная сетка
    bool  showNavPath  = false;     // векторы волчьего flow-field
    bool  debug        = false;
};

// -----------------------------------------------------------------------------
//  Результат роста лисы за яблоко
// -----------------------------------------------------------------------------
struct GrowthResult {
    float newRadius;   // новый радиус
    bool  capped;      // упёрся в максимум
};

// -----------------------------------------------------------------------------
//  UI-слой: рисует всё, что не мир
// -----------------------------------------------------------------------------
class GameUI {
public:
    GameUI() = default;
    explicit GameUI(GameSettings& settings) : m_settings(settings) {}

    // --- Вызов из FoxGame ----------------------------------------------------
    // score/best — SafeInt (значение зашифровано key ^ value). UI читает
    // только через .Get() и печатает .Get(), поэтому расшифрованный int
    // не «прилипает» ни к одному ImGui-виджету: подмена в памяти
    // (DevTools/CE) не даст подогнать HUD.
    void DrawHUD(const Actor& fox, const Actor& wolf,
                 const SafeInt& score, const SafeInt& best,
                 float lives, State state, float titleBarHeight);

    void DrawToolPanel(const Actor& fox);

    void DrawDeathScreen(const SafeInt& score, const SafeInt& best,
                         bool newRecord);

    // Меню «Настройки» (вызывается из OnMenuBar)
    void DrawSettingsMenu(State state);

    // --- Утилиты роста (используются FoxGame) --------------------------------
    static GrowthResult GrowForApple(float currentRadius, float maxRadius,
                                     int score, int scorePerMax);

    // --- Колбэки кнопок (регистрация из FoxGame) -----------------------------
    friend void SetUICallbacks(std::function<void()> onNewGame,
                               std::function<void()> onRestart);

private:
    GameSettings& m_settings;
};

// Регистрация колбэков: что делать при нажатии «Новое поле» / «Рестарт»
// (передаются std::function, чтобы можно было захватывать this)
void SetUICallbacks(std::function<void()> onNewGame,
                    std::function<void()> onRestart);

// Вспомогательные вызовы из кнопок UI
void UIRequestNewGame();
void UIRequestRestart();

} // namespace fox
