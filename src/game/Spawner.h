#pragma once
// ============================================================================
//  Генерация предметов: капканы и яблоки.
//
//  Ищут свободные точки в достижимой зоне (flood-fill), avoiding walls,
//  лису, волка и уже размещённые предметы.
// ============================================================================
#include "game/LevelGen.h"
#include "game/Math.h"

#include <random>
#include <vector>

namespace fox {

struct Trap {
    V2   pos;
    bool armed = true;
    float cool  = 0.0f;   // остаток перезарядки
    float anim  = 0.0f;   // анимация срабатывания
    static constexpr float kCoolTime = 6.0f;
};

struct Apple {
    V2  pos;
    bool alive = true;
    float pulse = 0.0f;   // фаза пульсации для отрисовки
    static constexpr float kRadius = 16.0f;
};

// -----------------------------------------------------------------------------
//  Спавнер предметов
// -----------------------------------------------------------------------------
class Spawner {
public:
    Spawner() = default;
    explicit Spawner(unsigned seed) : m_rng(seed) {}

    void SetWorld(const std::vector<Wall>* walls,
                  const ConnectivityGrid* grid,
                  V2 foxPos, V2 wolfPos,
                  float foxRadius, float wolfRadius) {
        m_walls  = walls;
        m_grid   = grid;
        m_foxPos = foxPos;
        m_wolfPos = wolfPos;
        m_foxRadius = foxRadius;
        m_wolfRadius = wolfRadius;
    }

    // Капканы: расставляет trapCount штук в достижимых зонах
    std::vector<Trap> SpawnTraps(int count);

    // Яблоки: расставляет appleCount штук в достижимых зонах
    std::vector<Apple> SpawnApples(int count);

    // Одно яблоко (для респавна во время игры)
    Apple SpawnApple();

    // Точка, свободная от стен и акторов, и достижимая по flood-fill
    V2 FindReachableSpot(float clearance, int attempts = 500);

    // Свободная достижимая точка в радиусе radius от center
    // (для спавна персонажей рядом с заданной точкой)
    V2 FindReachableSpotNear(V2 center, float radius, float clearance,
                             int attempts = 300);

private:
    const std::vector<Wall>*  m_walls  = nullptr;
    const ConnectivityGrid*   m_grid   = nullptr;
    V2 m_foxPos{}, m_wolfPos{};
    float m_foxRadius = 14.0f, m_wolfRadius = 20.0f;

    std::mt19937 m_rng{std::random_device{}()};

    float U() {
        return std::uniform_real_distribution<float>(0.0f, 1.0f)(m_rng);
    }

    // Точка свободна: не ближе clearance к стенам, лисе, волку
    bool PointClear(V2 p, float clearance) const;
};

} // namespace fox
