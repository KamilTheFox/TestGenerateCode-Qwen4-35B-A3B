#pragma once
// ============================================================================
//  Математика игры: 2D-векторы и отрезки.
//  Все функции — free-функции в namespace fox, никаких зависимостей.
// ============================================================================
#include <algorithm>
#include <cmath>

namespace fox {

struct V2 {
    float x = 0.0f, y = 0.0f;
};

inline V2 operator+(V2 a, V2 b) { return {a.x + b.x, a.y + b.y}; }
inline V2 operator-(V2 a, V2 b) { return {a.x - b.x, a.y - b.y}; }
inline V2 operator*(V2 a, float s) { return {a.x * s, a.y * s}; }
inline V2 operator/(V2 a, float s) { return {a.x / s, a.y / s}; }

inline V2& operator+=(V2& a, const V2& b) { a.x += b.x; a.y += b.y; return a; }
inline V2& operator-=(V2& a, const V2& b) { a.x -= b.x; a.y -= b.y; return a; }
inline V2& operator*=(V2& a, float s)     { a.x *= s;   a.y *= s;   return a; }

inline float Dot(V2 a, V2 b) { return a.x * b.x + a.y * b.y; }
inline float Len(V2 a) { return std::sqrt(a.x * a.x + a.y * a.y); }
inline float Dist(V2 a, V2 b) { return Len(a - b); }

inline V2 Norm(V2 a) {
    const float l = Len(a);
    return l > 1e-6f ? a / l : V2{0.0f, 0.0f};
}

// Пересечение двух отрезков
inline bool SegSegIntersect(V2 p1, V2 p2, V2 p3, V2 p4) {
    const V2 r = p2 - p1, s = p4 - p3;
    const float denom = r.x * s.y - r.y * s.x;
    const V2 qp = p3 - p1;
    if (std::fabs(denom) < 1e-9f) {
        if (std::fabs(qp.x * r.y - qp.y * r.x) > 1e-6f) return false;
        const float rr = Dot(r, r);
        if (rr < 1e-9f) return false;
        const float t = Dot(qp, r) / rr;
        return t >= 0.0f && t <= 1.0f;
    }
    const float u = (qp.x * r.y - qp.y * r.x) / denom;
    const float t = (qp.x * s.y - qp.y * s.x) / denom;
    return u >= 0.0f && u <= 1.0f && t >= 0.0f && t <= 1.0f;
}

// Ближайшая точка отрезка AB к точке P
inline V2 ClosestPointOnSeg(V2 a, V2 b, V2 p) {
    const V2 ab = b - a;
    const float len2 = Dot(ab, ab);
    if (len2 < 1e-9f) return a;
    float t = Dot(p - a, ab) / len2;
    t = std::clamp(t, 0.0f, 1.0f);
    return a + ab * t;
}

} // namespace fox
