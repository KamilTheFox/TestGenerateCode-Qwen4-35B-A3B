#pragma once
// ============================================================================
//  Навигационная сетка (flow field) для волка + проверки уровня.
//
//  Build(walls, clearance)   — блокируем клетки под стенами (один раз на уровень)
//  ComputeField(target)      — BFS от лисы: поле расстояний dist[]
//  Steer(from)               — направление волка: усреднение по соседям
//                              с минимальным dist (плавный flow-field).
//  IsOpenField()             — проверка: лиса (радиус R) может пройти
//                              между стенами (все свободные клетки достижимы).
//  DrawNav(...)              — отладочная навигационная сетка (настройки).
//
//  Клетка 10px → сетка 161×91 = 14651 клеток. BFS — дешёвый, пересчёт
//  каждые ~0.12 с.
// ============================================================================
#include "game/LevelGen.h"
#include "game/Math.h"

#include <imgui.h>

#include <algorithm>
#include <vector>

namespace fox {

class NavGrid {
public:
    explicit NavGrid(float cellSize = 10.0f)
        : cols((int)(kWorldW / cellSize) + 1)
        , rows((int)(kWorldH / cellSize) + 1)
        , cellSize(cellSize)
        , blocked(cols * rows, false)
        , dist(cols * rows, -1)
        , dist2(cols * rows, -1) {}

    // Блокировка клеток под стенами (clearance — полуширина прохода)
    void Build(const std::vector<Wall>& walls, float clearance) {
        std::fill(blocked.begin(), blocked.end(), false);
        std::fill(dist.begin(), dist.end(), -1);
        std::fill(dist2.begin(), dist2.end(), -1);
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

    // BFS от цели (позиции лисы): dist[] = расстояние в клетках
    void ComputeField(V2 target) {
        m_target   = target;
        m_hasField = true;
        ComputeFieldInto(target, dist);
    }

    // Второе поле: BFS от точки прицела (для второго волка)
    void ComputeField2(V2 target) {
        ComputeFieldInto(target, dist2);
    }

private:
    // Ядро BFS: поле расстояний от target (8-связность), пишет в out[]
    void ComputeFieldInto(V2 target, std::vector<int>& out) {
        std::fill(out.begin(), out.end(), -1);

        int sx = CellX(target.x), sy = CellY(target.y);
        sx = std::clamp(sx, 0, cols - 1);
        sy = std::clamp(sy, 0, rows - 1);

        // Если клетка цели заблокирована — ищем ближайшую свободную
        if (blocked[Idx(sx, sy)]) {
            int bestCx = -1, bestCy = -1;
            float bestD = 1e30f;
            for (int cy = 0; cy < rows; ++cy) {
                for (int cx = 0; cx < cols; ++cx) {
                    if (blocked[Idx(cx, cy)]) continue;
                    const float d = Dist(CellCenter(cx, cy), target);
                    if (d < bestD) { bestD = d; bestCx = cx; bestCy = cy; }
                }
            }
            if (bestCx < 0) return; // всё заблокировано
            sx = bestCx; sy = bestCy;
        }

        // BFS (8-связность)
        std::vector<int> queue;
        queue.reserve(cols * rows);
        out[Idx(sx, sy)] = 0;
        queue.push_back(Idx(sx, sy));

        static const int dx[8] = {1, -1, 0, 0, 1, 1, -1, -1};
        static const int dy[8] = {0, 0, 1, -1, 1, -1, 1, -1};

        for (size_t head = 0; head < queue.size(); ++head) {
            const int cur = queue[head];
            const int cx = cur % cols, cy = cur / cols;
            for (int d = 0; d < 8; ++d) {
                const int nx = cx + dx[d], ny = cy + dy[d];
                if (nx < 0 || nx >= cols || ny < 0 || ny >= rows) continue;
                const int ni = Idx(nx, ny);
                if (blocked[ni] || out[ni] >= 0) continue;
                out[ni] = out[cur] + 1;
                queue.push_back(ni);
            }
        }
    }

public:

    // Направление движения волка из точки from к цели (кратчайший путь).
    // Берём ВСЕХ соседей с минимальным dist и усредняем их направления —
    // при мелкой сетке (10px) один сосед даёт рваное движение, среднее по
    // «пучку» соседей — плавный поток. Если клетка волка blocked или без
    // поля — ищем ближайшую свободную клетку с полем и идём от неё.
    V2 Steer(V2 from) const {
        return SteerField(from, dist, m_target);
    }

    // Ст steer по второму полю (для второго волка, цель — точка прицела)
    V2 Steer2(V2 from, V2 target) const {
        return SteerField(from, dist2, target);
    }

private:
    // Ядро steer: поле field[], цель target. Возвращает нормализованное
    // направление от from к цели по кратчайшему пути в поле.
    V2 SteerField(V2 from, const std::vector<int>& field, V2 target) const {
        const V2 toTarget = target - from;
        if (Len(toTarget) < 1e-3f) return {0.0f, 0.0f};

        int cx = std::clamp(CellX(from.x), 0, cols - 1);
        int cy = std::clamp(CellY(from.y), 0, rows - 1);
        int cur = Idx(cx, cy);

        // Клетка волка без поля (blocked или unreachable) — ищем ближайшую
        // свободную клетку с полем, оттуда и steer'им (иначе волк тычется
        // прямо в стену).
        if (field[cur] < 0) {
            float bestD = 1e30f;
            bool  found = false;
            int   bcx = -1, bcy = -1;
            for (int ry = -6; ry <= 6; ++ry) {
                for (int rx = -6; rx <= 6; ++rx) {
                    const int nx = cx + rx, ny = cy + ry;
                    if (nx < 0 || nx >= cols || ny < 0 || ny >= rows) continue;
                    const int ni = Idx(nx, ny);
                    if (blocked[ni] || field[ni] < 0) continue;
                    const float d = (float)(rx * rx + ry * ry);
                    if (d < bestD) { bestD = d; bcx = nx; bcy = ny; found = true; }
                }
            }
            if (!found) return Norm(toTarget);  // совсем тупик — прямо к цели
            cur = Idx(bcx, bcy);
            cx = bcx; cy = bcy;
        }

        // Усредняем направления всех соседей с минимальным dist
        int    bestD = field[cur];
        V2     sum{};
        int    count = 0;
        static const int dx[8] = {1, -1, 0, 0, 1, 1, -1, -1};
        static const int dy[8] = {0, 0, 1, -1, 1, -1, 1, -1};

        for (int d = 0; d < 8; ++d) {
            const int nx = cx + dx[d], ny = cy + dy[d];
            if (nx < 0 || nx >= cols || ny < 0 || ny >= rows) continue;
            const int ni = Idx(nx, ny);
            if (field[ni] < 0) continue;
            if (field[ni] < bestD) { bestD = field[ni]; count = 0; sum = {}; }
            if (field[ni] == bestD) {
                sum += CellCenter(nx, ny) - CellCenter(cx, cy);
                ++count;
            }
        }
        if (count == 0) return Norm(toTarget);

        // Плавность: лёгкий уклон к цели, чтобы в открытой камере волк
        // не ходил «лесенкой» по клеткам
        return Norm(Norm(sum) + Norm(toTarget) * 0.35f);
    }

public:

    // ---------------------------------------------------------------------
    //  Проверка уровня: «открытое поле» — все свободные клетки достижимы
    //  из клетки лисы. Стартует BFS из свободной клетки рядом с foxSpawn
    //  (на случай, если точка спавна оказалась в толще стены).
    // ---------------------------------------------------------------------
    float BuildAndCheck(const std::vector<Wall>& walls, float clearance,
                        V2 foxSpawn) {
        Build(walls, clearance);
        int bestCx = -1, bestCy = -1;
        float bestD = 1e30f;
        for (int cy = 0; cy < rows; ++cy) {
            for (int cx = 0; cx < cols; ++cx) {
                if (blocked[Idx(cx, cy)]) continue;
                const V2 c = CellCenter(cx, cy);
                const float d = Dist(c, foxSpawn);
                if (d < bestD) { bestD = d; bestCx = cx; bestCy = cy; }
            }
        }
        if (bestCx < 0) return 0.0f;
        ComputeField(CellCenter(bestCx, bestCy));
        return IsOpenField() ? 1.0f : 0.0f;
    }

    // Все свободные клетки достижимы (flood-fill 8-связности прошёл везде)
    bool IsOpenField() const {
        for (int i = 0; i < cols * rows; ++i)
            if (!blocked[i] && dist[i] < 0) return false;
        return true;
    }

    int  FreeCellCount() const {
        int n = 0;
        for (int i = 0; i < cols * rows; ++i) if (!blocked[i]) ++n;
        return n;
    }

// -----------------------------------------------------------------------------
//  Отладочная навигационная сетка: свободные клетки + векторы волчьего
//  поля (куда бежать по кратчайшему пути). Вызывается из FoxGame.
//  toScreen — лямбда, переводящая мировые координаты в экранные.
//  path — ломаная тропы (пунктир).
// -----------------------------------------------------------------------------
template <typename Fn>
void DrawNav(ImDrawList* dl, const std::vector<Wall>& path,
             float zoom, Fn toScreen) const {
    const auto toS = [&](V2 p) -> ImVec2 { return toScreen(p); };
        // При мелкой сетке (10px) рисуем не все клетки, а каждую N-ю,
        // иначе 14651 rect'ов в кадре — дорого. Stride подбираем так,
        // чтобы шаг рисования был >= 20px.
        const int stride = std::max(1, (int)(20.0f / cellSize));
        // Клетки
        for (int cy = 0; cy < rows; cy += stride) {
            for (int cx = 0; cx < cols; cx += stride) {
                const V2 c = CellCenter(cx, cy);
                const ImVec2 p = toS(c);
                const float s = cellSize * stride * zoom;
                if (blocked[Idx(cx, cy)])
                    dl->AddRectFilled(ImVec2(p.x - s * 0.5f, p.y - s * 0.5f),
                                      ImVec2(p.x + s * 0.5f, p.y + s * 0.5f),
                                      IM_COL32(120, 40, 40, 45));
                else
                    dl->AddRect(ImVec2(p.x - s * 0.5f, p.y - s * 0.5f),
                                ImVec2(p.x + s * 0.5f, p.y + s * 0.5f),
                                IM_COL32(80, 120, 90, 70));
            }
        }
        // Векторы волчьего поля: из клетки в сторону DECREASING dist
        for (int cy = 0; cy < rows; cy += stride) {
            for (int cx = 0; cx < cols; cx += stride) {
                const int cur = Idx(cx, cy);
                if (blocked[cur] || dist[cur] < 0) continue;
                int    bestD = dist[cur];
                V2     sum{};
                int    count = 0;
                static const int dx[8] = {1, -1, 0, 0, 1, 1, -1, -1};
                static const int dy[8] = {0, 0, 1, -1, 1, -1, 1, -1};
                for (int d = 0; d < 8; ++d) {
                    const int nx = cx + dx[d], ny = cy + dy[d];
                    if (nx < 0 || nx >= cols || ny < 0 || ny >= rows) continue;
                    const int ni = Idx(nx, ny);
                    if (blocked[ni] || dist[ni] < 0) continue;
                    if (dist[ni] < bestD) { bestD = dist[ni]; count = 0; sum = {}; }
                    if (dist[ni] == bestD) {
                        sum += CellCenter(nx, ny) - CellCenter(cx, cy);
                        ++count;
                    }
                }
                if (count == 0) continue;
                const V2 from = CellCenter(cx, cy);
                const ImVec2 p0 = toS(from);
                const ImVec2 p1 = toS(from + Norm(sum) * cellSize * stride * 0.5f);
                dl->AddLine(p0, p1, IM_COL32(150, 200, 255, 160), 1.5f);
                dl->AddCircleFilled(p1, 2.0f * zoom, IM_COL32(150, 200, 255, 200));
            }
        }
        // Сетка тропы (пунктир)
        if (!path.empty()) {
            for (const auto& w : path) {
                const ImVec2 a = toS(w.a);
                const ImVec2 b = toS(w.b);
                const float len = Len(w.b - w.a);
                const int   segs = std::max(1, (int)(len / 16.0f));
                for (int s = 0; s < segs; ++s) {
                    const float t0 = (float)s / segs;
                    const float t1 = (float)(s + 0.55f) / segs;
                    dl->AddLine(ImVec2(a.x + (b.x - a.x) * t0, a.y + (b.y - a.y) * t0),
                                ImVec2(a.x + (b.x - a.x) * t1, a.y + (b.y - a.y) * t1),
                                IM_COL32(240, 200, 90, 150), 1.5f);
                }
            }
        }
    }

    int  CellX(float x) const { return (int)(x / cellSize); }
    int  CellY(float y) const { return (int)(y / cellSize); }
    V2   CellCenter(int cx, int cy) const {
        return {(float)cx * cellSize + cellSize * 0.5f,
                (float)cy * cellSize + cellSize * 0.5f};
    }

    // Публичный доступ (генератор уровня проверяет блокировку/расстояния)
    bool  IsBlocked(int cx, int cy) const { return blocked[Idx(cx, cy)]; }
    int   Idx(int cx, int cy) const { return cy * cols + cx; }
    int   DistAt(int cx, int cy) const { return dist[Idx(cx, cy)]; }
    bool  AnyReachable() const { return m_hasField; }

    int  cols, rows;
    float cellSize;
    V2   m_target{};          // цель поля (позиция лисы)
    bool m_hasField = false;  // ComputeField запускался

private:
    std::vector<bool> blocked;
    std::vector<int>  dist;       // BFS-расстояние от цели (лис), -1 = недостижимо
    std::vector<int>  dist2;      // BFS-расстояние от точки прицела (волк 2)
};

} // namespace fox