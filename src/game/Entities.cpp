#include "game/Entities.h"

#include <cmath>

namespace fox::Draw {

// -----------------------------------------------------------------------------
//  Лиса
// -----------------------------------------------------------------------------
void Fox(ImDrawList* dl, ImVec2 p, float r, float facing,
         float zoom, bool blink) {
    const V2 f{std::cos(facing), std::sin(facing)};
    const V2 side{-f.y, f.x};

    const ImU32 body = blink ? IM_COL32(255, 210, 160, 200)
                             : IM_COL32(232, 121, 34, 255);

    // Хвост (сзади, чуть вбок)
    const ImVec2 tail{p.x - f.x * r * 1.5f + side.x * r * 0.3f,
                      p.y - f.y * r * 1.5f + side.y * r * 0.3f};
    dl->AddCircleFilled(tail, r * 0.55f, IM_COL32(200, 100, 26, 255));
    // Белый кончик хвоста
    dl->AddCircleFilled(ImVec2(tail.x - f.x * r * 0.4f, tail.y - f.y * r * 0.4f),
                        r * 0.3f, IM_COL32(250, 245, 235, 255));

    // Тело
    dl->AddCircleFilled(p, r, body);
    dl->AddCircle(p, r, IM_COL32(120, 58, 16, 255), 0, 2.0f * zoom);

    // Уши (треугольники по бокам головы)
    for (float s = -1.0f; s <= 1.0f; s += 2.0f) {
        const ImVec2 e{p.x + f.x * r * 0.5f + side.x * r * 0.7f * s,
                       p.y + f.y * r * 0.5f + side.y * r * 0.7f * s};
        dl->AddTriangleFilled(
            ImVec2(e.x - side.x * r * 0.25f, e.y - side.y * r * 0.25f),
            ImVec2(e.x + side.x * r * 0.25f, e.y + side.y * r * 0.25f),
            ImVec2(e.x + f.x * r * 0.55f,    e.y + f.y * r * 0.55f),
            IM_COL32(180, 88, 20, 255));
    }

    // Морда (белый круг) + нос
    const ImVec2 nose{p.x + f.x * r * 0.75f, p.y + f.y * r * 0.75f};
    dl->AddCircleFilled(nose, r * 0.35f, IM_COL32(250, 245, 235, 255));
    dl->AddCircleFilled(ImVec2(nose.x + f.x * r * 0.25f, nose.y + f.y * r * 0.25f),
                        r * 0.12f, IM_COL32(40, 26, 20, 255));

    // Глаза
    for (float s = -1.0f; s <= 1.0f; s += 2.0f) {
        const ImVec2 eye{p.x + f.x * r * 0.35f + side.x * r * 0.35f * s,
                         p.y + f.y * r * 0.35f + side.y * r * 0.35f * s};
        dl->AddCircleFilled(eye, r * 0.11f, IM_COL32(35, 24, 18, 255));
    }
}

// -----------------------------------------------------------------------------
//  Волк
// -----------------------------------------------------------------------------
void Wolf(ImDrawList* dl, ImVec2 p, float r, float facing, float zoom) {
    const V2 f{std::cos(facing), std::sin(facing)};
    const V2 side{-f.y, f.x};

    // Тело
    dl->AddCircleFilled(p, r, IM_COL32(104, 110, 122, 255));
    dl->AddCircle(p, r, IM_COL32(58, 62, 72, 255), 0, 2.0f * zoom);

    // Уши
    for (float s = -1.0f; s <= 1.0f; s += 2.0f) {
        const ImVec2 e{p.x + f.x * r * 0.45f + side.x * r * 0.75f * s,
                       p.y + f.y * r * 0.45f + side.y * r * 0.75f * s};
        dl->AddTriangleFilled(
            ImVec2(e.x - side.x * r * 0.3f,  e.y - side.y * r * 0.3f),
            ImVec2(e.x + side.x * r * 0.3f,  e.y + side.y * r * 0.3f),
            ImVec2(e.x + f.x * r * 0.6f,     e.y + f.y * r * 0.6f),
            IM_COL32(78, 82, 92, 255));
    }

    // Морда + нос
    const ImVec2 nose{p.x + f.x * r * 0.8f, p.y + f.y * r * 0.8f};
    dl->AddCircleFilled(nose, r * 0.3f, IM_COL32(150, 154, 164, 255));
    dl->AddCircleFilled(ImVec2(nose.x + f.x * r * 0.3f, nose.y + f.y * r * 0.3f),
                        r * 0.12f, IM_COL32(25, 25, 30, 255));

    // Жёлтые глаза
    for (float s = -1.0f; s <= 1.0f; s += 2.0f) {
        const ImVec2 eye{p.x + f.x * r * 0.3f + side.x * r * 0.34f * s,
                         p.y + f.y * r * 0.3f + side.y * r * 0.34f * s};
        dl->AddCircleFilled(eye, r * 0.12f, IM_COL32(240, 210, 90, 255));
    }
}

} // namespace fox::Draw
