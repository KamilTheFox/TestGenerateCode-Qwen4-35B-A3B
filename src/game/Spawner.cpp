#include "game/Spawner.h"

#include <algorithm>

namespace fox {

// -----------------------------------------------------------------------------
//  PointClear: точка свободна от стен и акторов
// -----------------------------------------------------------------------------
bool Spawner::PointClear(V2 p, float clearance) const {
    if (!m_walls) return true;
    for (const auto& w : *m_walls) {
        if (Dist(p, ClosestPointOnSeg(w.a, w.b, p)) < clearance) return false;
    }
    if (Dist(p, m_foxPos)  < clearance + m_foxRadius)  return false;
    if (Dist(p, m_wolfPos) < clearance + m_wolfRadius) return false;
    return true;
}

// -----------------------------------------------------------------------------
//  FindReachableSpot: свободная точка в достижимой зоне
// -----------------------------------------------------------------------------
V2 Spawner::FindReachableSpot(float clearance, int attempts) {
    std::uniform_real_distribution<float> dx(70.0f, kWorldW - 70.0f);
    std::uniform_real_distribution<float> dy(70.0f, kWorldH - 70.0f);

    for (int i = 0; i < attempts; ++i) {
        const V2 p{dx(m_rng), dy(m_rng)};
        if (PointClear(p, clearance) && m_grid && m_grid->IsReachable(p)) {
            return p;
        }
    }
    // Fallback: просто свободная точка (без проверки достижимости)
    for (int i = 0; i < attempts; ++i) {
        const V2 p{dx(m_rng), dy(m_rng)};
        if (PointClear(p, clearance)) return p;
    }
    return {kWorldW * 0.5f, kWorldH * 0.5f};
}

// -----------------------------------------------------------------------------
//  FindReachableSpotNear: свободная достижимая точка рядом с center
// -----------------------------------------------------------------------------
V2 Spawner::FindReachableSpotNear(V2 center, float radius, float clearance,
                                  int attempts) {
    std::uniform_real_distribution<float> ang(0.0f, 6.28318f);
    std::uniform_real_distribution<float> rad(0.0f, radius);

    V2 best = center;
    float bestScore = -1.0f;
    for (int i = 0; i < attempts; ++i) {
        const float a = ang(m_rng);
        const float r = rad(m_rng);
        const V2 p{center.x + std::cos(a) * r, center.y + std::sin(a) * r};
        if (p.x < 40.0f || p.x > kWorldW - 40.0f ||
            p.y < 40.0f || p.y > kWorldH - 40.0f) continue;
        if (!PointClear(p, clearance)) continue;
        if (m_grid && !m_grid->IsReachable(p)) continue;
        // Предпочитаем точки ближе к центру спавна
        const float score = 1.0f - r / radius;
        if (score > bestScore) { bestScore = score; best = p; }
    }
    return best;
}

// -----------------------------------------------------------------------------
//  SpawnTraps
// -----------------------------------------------------------------------------
std::vector<Trap> Spawner::SpawnTraps(int count) {
    std::vector<Trap> traps;
    traps.reserve(count);
    for (int i = 0; i < count; ++i) {
        Trap t;
        t.pos = FindReachableSpot(26.0f);
        traps.push_back(t);
    }
    return traps;
}

// -----------------------------------------------------------------------------
//  SpawnApples
// -----------------------------------------------------------------------------
std::vector<Apple> Spawner::SpawnApples(int count) {
    std::vector<Apple> apples;
    apples.reserve(count);
    for (int i = 0; i < count; ++i) {
        Apple a;
        a.pos = FindReachableSpot(26.0f + m_foxRadius);
        a.alive = true;
        a.pulse = 0.0f;
        apples.push_back(a);
    }
    return apples;
}

// -----------------------------------------------------------------------------
//  SpawnApple: одно яблоко (для респавна во время игры)
// -----------------------------------------------------------------------------
Apple Spawner::SpawnApple() {
    Apple a;
    a.pos = FindReachableSpot(26.0f + m_foxRadius);
    a.alive = true;
    a.pulse = 0.0f;
    return a;
}

} // namespace fox
