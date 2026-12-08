#include "game/LevelGen.h"
#include "game/NavGrid.h"

#include <algorithm>
#include <cmath>

namespace fox {

namespace {

// Сетка клеток: 1600/63 = 25 столбцов, 900/63 = 14 строк (лабиринт ×1.5
// от старых 42px — коридоры шире, больше места под шуструю погоню)
constexpr float kClear = 63.0f;
constexpr int   kCols  = (int)(kWorldW / kClear);  // 25
constexpr int   kRows  = (int)(kWorldH / kClear);  // 14

// Проём в стене деления: 2 клетки = 126px. Растущая лиса (r до 34, диаметр 68)
// протискивается с большим запасом.
constexpr int kGapCells = 2;

// Проверка связности: flood-fill 8-связный по сетке, clearance = 20
// (клеточный центр дальше 20px от любой стены). Проход 126px при стенке
// 3px: свободная «труба» 83px в ширину — клетка 63px гарантированно
// проходит по её оси, так что уровень связен в clearance-модели.
constexpr float kLinkClear = 20.0f;

} // namespace

// -----------------------------------------------------------------------------
//  Border: рамка мира
// -----------------------------------------------------------------------------
std::vector<Wall> LevelGen::Border() {
    return {
        {{0.0f, 0.0f},         {kWorldW, 0.0f}},
        {{kWorldW, 0.0f},      {kWorldW, kWorldH}},
        {{kWorldW, kWorldH},   {0.0f, kWorldH}},
        {{0.0f, kWorldH},      {0.0f, 0.0f}},
    };
}

// -----------------------------------------------------------------------------
//  MainPathGen: ломаная по клеткам от foxSpawn к wolfSpawn (отладочная
//  визуализация — Path() → DrawNav). Строится «змейкой»: поочерёдно x-шаг,
//  y-шаг, без самопересечений; концы жёстко привязаны к точкам спавна.
// -----------------------------------------------------------------------------
std::vector<V2> LevelGen::MainPathGen(const V2& foxSpawn, const V2& wolfSpawn) {
    int cx = std::clamp((int)(foxSpawn.x / kClear), 0, kCols - 1);
    int cy = std::clamp((int)(foxSpawn.y / kClear), 0, kRows - 1);
    const int tcx = std::clamp((int)(wolfSpawn.x / kClear), 0, kCols - 1);
    const int tcy = std::clamp((int)(wolfSpawn.y / kClear), 0, kRows - 1);

    std::vector<V2> pts;
    pts.push_back(foxSpawn);
    bool horizFirst = (tcx != cx);
    int guard = 0;
    while ((cx != tcx || cy != tcy) && guard++ < 400) {
        if (horizFirst) {
            if (cx != tcx) {
                const int dir = (tcx > cx) ? 1 : -1;
                int steps = std::abs(tcx - cx);
                while (steps-- > 0) { cx += dir; pts.push_back({(float)cx * kClear, (float)cy * kClear}); }
            }
            if (cy != tcy) {
                const int dir = (tcy > cy) ? 1 : -1;
                int steps = std::abs(tcy - cy);
                while (steps-- > 0) { cy += dir; pts.push_back({(float)cx * kClear, (float)cy * kClear}); }
            }
            horizFirst = false;
        } else {
            if (cy != tcy) {
                const int dir = (tcy > cy) ? 1 : -1;
                int steps = std::abs(tcy - cy);
                while (steps-- > 0) { cy += dir; pts.push_back({(float)cx * kClear, (float)cy * kClear}); }
            }
            if (cx != tcx) {
                const int dir = (tcx > cx) ? 1 : -1;
                int steps = std::abs(tcx - cx);
                while (steps-- > 0) { cx += dir; pts.push_back({(float)cx * kClear, (float)cy * kClear}); }
            }
            horizFirst = true;
        }
    }
    pts.push_back(wolfSpawn);

    // Убираем коллинеарные точки и дубли
    std::vector<V2> out;
    for (const V2& p : pts) {
        if (!out.empty()) {
            const V2 d = p - out.back();
            if (Len(d) < 1e-3f) continue;
            if (out.size() >= 2) {
                const V2 e = out.back() - out[out.size() - 2];
                if (std::fabs(e.x * d.y - e.y * d.x) < 1e-3f) { out.back() = p; continue; }
            }
        }
        out.push_back(p);
    }
    return out;
}

// -----------------------------------------------------------------------------
//  Recursive division (классический алгоритм генерации лабиринтов):
//
//    камера (прямоугольник клеток) делится стеной вдоль длинной стороны;
//    в стене — ровно один проём шириной kGapCells клетки (84px);
//    рекурсивно делим обе половины, пока камера >= 2 клетки в обе стороны.
//
//  Свойства:
//   * связность по построению — каждая стена имеет один проём, через который
//     любая подкамера достижима из соседней; замкнутых зон не бывает;
//   * проёмы 126px — растущая лиса (r до 34) протискивается с большим запасом;
//   * длинные прямые стены вместо рваных ломаных; открытые камеры под погоню.
// -----------------------------------------------------------------------------

void LevelGen::DivideRec(LevelGen& gen, const LevelGen::CellRect& r,
                         std::vector<Wall>& out) {
    const int wCells = r.x1 - r.x0 + 1;
    const int hCells = r.y1 - r.y0 + 1;
    if (wCells < 2 || hCells < 2) return;  // камера 1×n или n×1 — не делим

    // Ось деления — по длинной стороне (случайный тай-брейк)
    bool vertical;
    if (wCells != hCells) vertical = (wCells > hCells);
    else vertical = (gen.Random() < 0.5f);

    if (vertical) {
        // Стена: вертикальная линия x = k*kClear, k ∈ [x0+1, x1]
        const int k = gen.UI(r.x0 + 1, r.x1);
        // Проём: 2 клетки по высоте. Строго внутри камеры (отступ ≥ 1 клетка
        // от верха/низа), иначе секция вырождается в точку и блокирует
        // клетку в clearance-модели. Для камеры высотой 2 клетки проём =
        // вся высота, секций нет.
        const int gyLo = r.y0 + 1;
        const int gyHi = r.y1 - kGapCells;
        if (gyLo > gyHi) {
            // Камера 2×n: проём на всю высоту — стены только по краям
            // (обрабатывается рекурсией дочерних камер).
            DivideRec(gen, {r.x0, r.y0, k - 1, r.y1}, out);
            DivideRec(gen, {k, r.y0, r.x1, r.y1}, out);
            return;
        }
        const int gy = gen.UI(gyLo, gyHi);
        const float x = (float)k * kClear;
        const float yTop    = (float)r.y0 * kClear;
        const float gapTop  = (float)gy * kClear;
        const float gapBot  = (float)(gy + kGapCells) * kClear;
        const float yBot    = (float)(r.y1 + 1) * kClear;
        if (gapTop > yTop)
            out.push_back({{x, yTop}, {x, gapTop}});    // секция сверху от проёма
        if (yBot > gapBot)
            out.push_back({{x, gapBot}, {x, yBot}});    // секция снизу от проёма
        DivideRec(gen, {r.x0, r.y0, k - 1, r.y1}, out);
        DivideRec(gen, {k, r.y0, r.x1, r.y1}, out);
    } else {
        // Стена: горизонтальная линия y = k*kClear, k ∈ [y0+1, y1]
        const int k = gen.UI(r.y0 + 1, r.y1);
        // Проём: 2 клетки по ширине — строго внутри камеры
        const int gxLo = r.x0 + 1;
        const int gxHi = r.x1 - kGapCells;
        if (gxLo > gxHi) {
            DivideRec(gen, {r.x0, r.y0, r.x1, k - 1}, out);
            DivideRec(gen, {r.x0, k, r.x1, r.y1}, out);
            return;
        }
        const int gx = gen.UI(gxLo, gxHi);
        const float y = (float)k * kClear;
        const float xLeft   = (float)r.x0 * kClear;
        const float gapLeft = (float)gx * kClear;
        const float gapRight = (float)(gx + kGapCells) * kClear;
        const float xRight  = (float)(r.x1 + 1) * kClear;
        if (gapLeft > xLeft)
            out.push_back({{xLeft, y}, {gapLeft, y}});   // секция слева от проёма
        if (xRight > gapRight)
            out.push_back({{gapRight, y}, {xRight, y}}); // секция справа от проёма
        DivideRec(gen, {r.x0, r.y0, r.x1, k - 1}, out);
        DivideRec(gen, {r.x0, k, r.x1, r.y1}, out);
    }
}

// -----------------------------------------------------------------------------
//  Build: рамка + рекурсивное деление.
//  Проверка связности (flood-fill clearance 18) — страховка: каждая стена
//  имеет ровно один проём, так что уровень всегда связен; при промахе
//  (например, проём совпал с границей поля) перестраиваем до 8 раз.
// -----------------------------------------------------------------------------
std::vector<Wall> LevelGen::Build() {
    m_walls.clear();
    m_mainPath.clear();

    // Отладочная ломаная спавн→спавн (рендерится оверлеем NavGrid)
    const std::vector<V2> mainPath = MainPathGen(foxSpawn, wolfSpawn);
    for (size_t i = 0; i + 1 < mainPath.size(); ++i)
        m_mainPath.push_back({mainPath[i], mainPath[i + 1]});

    for (int attempt = 0; attempt < 8; ++attempt) {
        std::vector<Wall> divWalls;
        divWalls.reserve(128);
        DivideRec(*this, {0, 0, kCols - 1, kRows - 1}, divWalls);

        m_walls.clear();
        m_walls.reserve(divWalls.size() + 4);
        for (auto& w : divWalls) m_walls.push_back(w);
        for (auto& w : Border())  m_walls.push_back(w);

        // Страховка: flood-fill 8-связный из свободной клетки рядом с
        // foxSpawn (clearance 20 = чуть больше полурадиуса волка + стена)
        ConnectivityGrid grid(kClear);
        grid.MarkBlocked(m_walls, kLinkClear);

        int bestCx = -1, bestCy = -1;
        float bestD = 1e30f;
        for (int cy = 0; cy < grid.rows; ++cy)
            for (int cx = 0; cx < grid.cols; ++cx) {
                if (grid.blocked[grid.Idx(cx, cy)]) continue;
                const V2 c = grid.CellCenter(cx, cy);
                const float d = Dist(c, foxSpawn);
                if (d < bestD) { bestD = d; bestCx = cx; bestCy = cy; }
            }
        if (bestCx < 0) continue;  // весь спавн в стене — перестраиваем
        const float ratio = grid.FloodFill(grid.CellCenter(bestCx, bestCy));
        if (ratio >= 0.999f) break;  // уровень принят
    }

    // Финальное ограничение — всё в границах поля
    for (auto& w : m_walls) {
        w.a.x = std::clamp(w.a.x, 0.0f, kWorldW);
        w.a.y = std::clamp(w.a.y, 0.0f, kWorldH);
        w.b.x = std::clamp(w.b.x, 0.0f, kWorldW);
        w.b.y = std::clamp(w.b.y, 0.0f, kWorldH);
    }
    return m_walls;
}

} // namespace fox