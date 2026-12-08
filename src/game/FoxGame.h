#pragma once
// ============================================================================
//  🦊 Лисичка и Волк — 2D-игра на Dear ImGui.
//
//  Механика:
//   * поле — сетка комнат и коридоров (стены), коллизии «круг против отрезка»
//     + скольжение вдоль стены; проходы гарантированно широкие;
//   * лиса бегает (WASD / стрелки), растёт от каждого съеденного яблока;
//   * яблоки лежат на поле, счёт = число съеденных;
//   * капканы расставляются случайно, дают урон и перезаряжаются;
//   * 3 жизни, после урона — неуязвимость;
//   * за лисой гонится волк: flow-field (BFS по NavGrid от лисы), идёт по
//     кратчайшему пути;
//   * смерть → экран счёта и рекорда, кнопка «Рестарт».
//
//  Управление: WASD / стрелки — бег, P — пауза, R — рестарт, N — новое поле,
//              Space — рестарт (на экране смерти), F11 — полный экран.
// ============================================================================
#include "core/App.h"
#include "core/SafeInt.h"
#include "game/Entities.h"
#include "game/GameUI.h"
#include "game/LevelGen.h"
#include "game/Math.h"
#include "game/NavGrid.h"
#include "game/Spawner.h"

#include <random>
#include <vector>

namespace fox {

// -----------------------------------------------------------------------------
//  Константы игры
// -----------------------------------------------------------------------------
constexpr float kFoxStartRadius   = 14.0f;
constexpr float kWolfRadius       = 20.0f;
constexpr float kWallThickness    = 3.0f;
constexpr int   kScorePerMax      = 200;   // яблок для максимального размера
constexpr int   kMaxGenAttempts   = 12;    // попыток генерации уровня
constexpr float kNavCell          = 10.0f; // клетка flow-field (NavGrid) — 10px
constexpr float kNavPeriod        = 0.12f; // период пересчёта поля волка, с
constexpr float kNavClearance     = 20.0f; // полуширина прохода: волк r=20
                                           // проходит в коридоре >= 40px
constexpr int   kSecondWolfScore  = 200;   // второй волк при 200 яблоках

class FoxGame : public App {
public:
    using App::App;

    void OnStart() override;
    void OnCanvas() override;
    void OnUI() override;
    void OnMenuBar() override;

private:
    // =========================================================================
    //  Создание уровня
    // =========================================================================
    void NewGame();
    void Restart();
    void TogglePause();

    // --- волк: AI -----------------------------------------------------------
    V2 WolfSteer();
    V2 Wolf2Aim();   // точка прицела второго волка (нос лисы + отражение)

    // --- коллизии -----------------------------------------------------------
    void MoveActor(Actor& a, V2 wish, float speed, float dt);
    void ResolveWalls(Actor& a);

    // --- основной апдейт ----------------------------------------------------
    void UpdateGame(float dt);
    void EatApple();
    void Die();

    // --- камера -------------------------------------------------------------
    void UpdateCamera(float winW, float winH);
    ImVec2 ToScreen(V2 p, float winW, float winH) const;

    // --- отрисовка мира -----------------------------------------------------
    void DrawWorld(float winW, float winH);
    void DrawDebug(float winW, float winH);

    // --- данные -------------------------------------------------------------
    std::vector<Wall>  m_walls;
    std::vector<Trap>  m_traps;
    std::vector<Apple> m_apples;

    Actor m_fox, m_wolf;
    Actor m_wolf2;          // второй волк (при 200 яблоках)
    bool  m_wolf2Active = false;
    State m_state = State::Playing;

    GameSettings m_settings;
    GameUI       m_ui{m_settings};
    Spawner      m_spawner;
    NavGrid      m_nav{kNavCell};

    SafeInt m_score;            // счёт (яблоки): внутри value ^ random
    SafeInt m_best;             // рекорд: внутри value ^ random
    bool  m_newRecord = false;
    float m_lives = 3.0f;
    float m_invuln = 0.0f;

    float m_time = 0.0f;
    float m_dt   = 1.0f / 60.0f;
    double m_lastTime = 0.0;
    float m_hitFlash = 0.0f, m_eatFlash = 0.0f;
    float m_navTimer = 0.0f;

    V2    m_cam{0.0f, 0.0f};
    float m_zoom = 1.0f;

    ConnectivityGrid m_connGrid{20.0f};
    std::vector<Wall> m_levelPath;  // ломаная главной тропы (для отладки)

    unsigned m_seed = 12345u;
    std::mt19937 m_rnd{std::random_device{}()};
};

} // namespace fox