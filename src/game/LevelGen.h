#pragma once
// ============================================================================
//  Генерация окружения: стены, тропы, связность.
//
//  Мир: 1600×900. Сетка 25×14 клеток по 63px. Алгоритм — recursive division
//  (классическая генерация лабиринтов):
//   * камера делится стеной вдоль длинной стороны, в стене — один проём
//     шириной 2 клетки (126px — растущая лиса r=34 протискивается с запасом);
//   * рекурсивно делим половины, пока камера >= 2 клеток в обе стороны;
//   * связность по построению: каждая стена имеет ровно один проём, любая
//     подкамера достижима из соседней — замкнутых зон не остаётся;
//   * flood-fill 8-связный (clearance 20) — страховка (перестроение до 8 раз);
//   * Path() — отладочная ломаная спавн→спавн для рендера оверлеем.
// ============================================================================
#include "Math.h"

#include <algorithm>
#include <random>
#include <vector>

namespace fox {

// -----------------------------------------------------------------------------
//  Мир
// -----------------------------------------------------------------------------
constexpr float kWorldW = 1600.0f;
constexpr float kWorldH = 900.0f;

struct Wall {
    V2 a, b;
};

// -----------------------------------------------------------------------------
//  Flood-fill для проверки связности
// -----------------------------------------------------------------------------
struct ConnectivityGrid {
    int cols, rows;
    float cellSize;
    std::vector<bool> blocked;   // true = заперта стеной
    std::vector<bool> reachable; // true = достижима от start

    explicit ConnectivityGrid(float cs = 20.0f)
        : cols((int)(kWorldW / cs) + 1)
        , rows((int)(kWorldH / cs) + 1)
        , cellSize(cs)
        , blocked(cols * rows, false)
        , reachable(cols * rows, false) {}

    int Idx(int cx, int cy) const { return cy * cols + cx; }
    bool InBounds(int cx, int cy) const { return cx >= 0 && cx < cols && cy >= 0 && cy < rows; }

    V2 CellCenter(int cx, int cy) const {
        return {(float)cx * cellSize + cellSize * 0.5f,
                (float)cy * cellSize + cellSize * 0.5f};
    }

    // Помечаем запертые клетки (в пределах clearance от стен)
    void MarkBlocked(const std::vector<Wall>& walls, float clearance) {
        for (int cy = 0; cy < rows; ++cy) {
            for (int cx = 0; cx < cols; ++cx) {
                const V2 center = CellCenter(cx, cy);
                for (const auto& w : walls) {
                    if (Dist(center, ClosestPointOnSeg(w.a, w.b, center)) < clearance) {
                        blocked[Idx(cx, cy)] = true;
                        break;
                    }
                }
            }
        }
    }

    // Flood-fill от точки start (8-связность); возвращает долю достижимых
    // клеток. 8-связность нужна, потому что clearance-модель сужает проход
    // до «трубы» по оси проёма, и 4-связный обход через узкий проход не
    // проходит, хотя физически (и в 8-связной NavGrid волка) проходит.
    float FloodFill(V2 start) {
        std::fill(reachable.begin(), reachable.end(), false);
        const int sx = std::clamp((int)(start.x / cellSize), 0, cols - 1);
        const int sy = std::clamp((int)(start.y / cellSize), 0, rows - 1);

        if (!InBounds(sx, sy) || blocked[Idx(sx, sy)]) return 0.0f;

        std::vector<std::pair<int,int>> stack;
        stack.push_back({sx, sy});
        reachable[Idx(sx, sy)] = true;

        int reached = 0, totalFree = 0;
        for (int i = 0; i < cols * rows; ++i)
            if (!blocked[i]) ++totalFree;

        const int dx[] = {1, -1, 0, 0, 1, 1, -1, -1};
        const int dy[] = {0, 0, 1, -1, 1, -1, 1, -1};

        while (!stack.empty()) {
            auto [cx, cy] = stack.back();
            stack.pop_back();
            ++reached;

            for (int d = 0; d < 8; ++d) {
                const int nx = cx + dx[d], ny = cy + dy[d];
                if (!InBounds(nx, ny)) continue;
                const int ni = Idx(nx, ny);
                if (reachable[ni] || blocked[ni]) continue;
                reachable[ni] = true;
                stack.push_back({nx, ny});
            }
        }
        return totalFree > 0 ? (float)reached / totalFree : 0.0f;
    }

    bool IsReachable(V2 p) const {
        const int cx = std::clamp((int)(p.x / cellSize), 0, cols - 1);
        const int cy = std::clamp((int)(p.y / cellSize), 0, rows - 1);
        return InBounds(cx, cy) && reachable[Idx(cx, cy)];
    }
};

// -----------------------------------------------------------------------------
//  Генератор уровня
// -----------------------------------------------------------------------------
class LevelGen {
public:
    // Точка спавна лисы (начало «главной тропы»)
    V2 foxSpawn{240.0f, 240.0f};
    // Точка спавна волка (конец «главной тропы»)
    V2 wolfSpawn{1360.0f, 660.0f};

    explicit LevelGen(unsigned seed) : m_rng(seed) {}

    // Собирает уровень; возвращает стены (рамка + тропы + комнаты).
    // foxSpawn/wolfSpawn должны быть выставлены до вызова.
    std::vector<Wall> Build();

    // Тропы уровня (отрезки) — для отладочного рендера
    const std::vector<Wall>& Path() const { return m_mainPath; }

    std::mt19937& Rng() { return m_rng; }

private:
    std::mt19937 m_rng;
    std::vector<Wall> m_walls;
    std::vector<Wall> m_mainPath;   // отладочная ломаная спавн→спавн

    float Random() {
        return std::uniform_real_distribution<float>(0.0f, 1.0f)(m_rng);
    }
    int UI(int lo, int hi) {
        return std::uniform_int_distribution<int>(lo, hi)(m_rng);
    }

    static std::vector<Wall> Border();

    // Отладочная ломаная по клеткам от foxSpawn к wolfSpawn
    std::vector<V2> MainPathGen(const V2& foxSpawn, const V2& wolfSpawn);

    // Recursive division (см. LevelGen.cpp): рекурсивное деление камеры
    // стенами с проёмами.
    struct CellRect { int x0, y0, x1, y1; };  // включительно, клетки сетки
    static void DivideRec(LevelGen& gen, const CellRect& r,
                          std::vector<Wall>& out);
};

} // namespace fox
