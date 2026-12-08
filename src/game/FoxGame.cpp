#include "game/FoxGame.h"

#include <GLFW/glfw3.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace fox {

// -----------------------------------------------------------------------------
//  Константы игры (объявлены в FoxGame.h)
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
//  HitResult: результат коллизии круга с отрезком
// -----------------------------------------------------------------------------
namespace {
struct HitResult {
    bool  hit = false;
    V2    normal;
    float depth = 0.0f;
};

HitResult CircleVsSegment(V2 pos, float radius, const Wall& w, float wallThickness) {
    const V2 c = ClosestPointOnSeg(w.a, w.b, pos);
    const V2 d = pos - c;
    const float dist  = Len(d);
    const float limit = radius + wallThickness;
    if (dist >= limit) return {};

    V2 n;
    if (dist < 1e-5f) {
        const V2 ab = Norm(w.b - w.a);
        n = {-ab.y, ab.x};
    } else {
        n = d / dist;
    }
    return {true, n, limit - dist};
}

bool LineOfSight(V2 a, V2 b, const std::vector<Wall>& walls) {
    for (const auto& w : walls)
        if (SegSegIntersect(a, b, w.a, w.b)) return false;
    return true;
}

// Курсор над любой UI-панелью (не над холстом!) — тогда клавиатура
// принадлежит игре/вводу, а не курсору. Холст ##FoxCanvas растянут на всё
// окно, поэтому проверять hover у холста нельзя — это давало вечную паузу.
// Исключаем холст по имени, остальные окна (панели, меню) проверяем.
bool UiHovered() {
    ImGuiContext* ctx = ImGui::GetCurrentContext();
    if (!ctx) return false;
    const ImVec2 mp = ImGui::GetIO().MousePos;
    for (int i = 0; i < ctx->Windows.Size; ++i) {
        ImGuiWindow* w = ctx->Windows[i];
        if (!w || w->Hidden) continue;
        if (std::strcmp(w->Name, "##FoxCanvas") == 0) continue;  // холст
        if (mp.x >= w->Pos.x && mp.y >= w->Pos.y &&
            mp.x < w->Pos.x + w->Size.x && mp.y < w->Pos.y + w->Size.y)
            return true;
    }
    return false;
}

// Ray-trace: ближайшая стена на пути луча from → from+dir*maxDist.
// Возвращает {hit, point, t}. Используется вторым волком: если «нос»
// лисы (точка прицела на 4r впереди) за стеной — цель отражается на стену.
struct RayHit {
    bool hit = false;
    V2   point{};
    float t = 1e30f;
};

RayHit RayCastWalls(V2 from, V2 dir, float maxDist,
                    const std::vector<Wall>& walls) {
    RayHit best;
    for (const auto& w : walls) {
        const V2 ab = w.b - w.a;
        const float denom = dir.x * ab.y - dir.y * ab.x;
        if (std::fabs(denom) < 1e-9f) continue;          // параллельны
        const V2 qp = w.a - from;
        const float t = (qp.x * ab.y - qp.y * ab.x) / denom;   // вдоль луча
        const float u = (qp.x * dir.y - qp.y * dir.x) / denom; // вдоль стены
        if (t < 0.0f || t > maxDist) continue;
        if (u < 0.0f || u > 1.0f) continue;
        if (t < best.t) { best.hit = true; best.t = t; best.point = from + dir * t; }
    }
    return best;
}
} // namespace

// -----------------------------------------------------------------------------
//  OnStart
// -----------------------------------------------------------------------------
void FoxGame::OnStart() {
    m_seed = std::random_device{}();
    m_best = 0;
    m_lastTime = glfwGetTime();

    // Колбэки для кнопок UI (захватывают this)
    SetUICallbacks([this]() { NewGame(); },
                   [this]() { Restart();  });

    m_spawner = Spawner(m_seed);
    NewGame();
}

// -----------------------------------------------------------------------------
//  Кадр
// -----------------------------------------------------------------------------
void FoxGame::OnCanvas() {
    const float winW = ImGui::GetWindowWidth();
    const float winH = ImGui::GetWindowHeight();

    const double now = glfwGetTime();
    float dt = (float)(now - m_lastTime);
    m_lastTime = now;
    dt = std::clamp(dt, 0.0f, 1.0f / 20.0f);
    m_dt = dt;

    // Паузим апдейт, только если курсор над UI-панелью (HUD/панель/меню/
    // экран смерти). Холст растянут на всё окно, поэтому проверка hover
    // у холста давала вечную паузу при любом курсоре в окне.
    const bool inputFocused = UiHovered();

    if (m_state == State::Playing && dt > 0.0f && !inputFocused) {
        // Flow-field волка: пересчёт поля каждые kNavPeriod секунд.
        // Второе поле (dist2) — от точки прицела для второго волка.
        m_navTimer -= dt;
        if (m_navTimer <= 0.0f) {
            m_nav.ComputeField(m_fox.pos);
            if (m_wolf2Active) m_nav.ComputeField2(Wolf2Aim());
            m_navTimer = kNavPeriod;
        }
        UpdateGame(dt);
    }
    if (m_navTimer < 0.0f) m_navTimer = 0.0f;

    UpdateCamera(winW, winH);
    DrawWorld(winW, winH);
}

void FoxGame::OnUI() {
    if (ImGui::IsKeyPressed(ImGuiKey_P, false)) TogglePause();
    if (ImGui::IsKeyPressed(ImGuiKey_R, false)) Restart();
    if (ImGui::IsKeyPressed(ImGuiKey_N, false)) NewGame();
    // Space — рестарт на экране смерти
    if (m_state == State::Dead && ImGui::IsKeyPressed(ImGuiKey_Space, false))
        Restart();

    m_ui.DrawHUD(m_fox, m_wolf, m_score, m_best, m_lives, m_state,
                 TitleBarHeight());
    m_ui.DrawToolPanel(m_fox);
    if (m_state == State::Dead)
        m_ui.DrawDeathScreen(m_score, m_best, m_newRecord);
}

void FoxGame::OnMenuBar() {
    if (ImGui::BeginMenu("Игра")) {
        if (ImGui::MenuItem("Новое поле", "N")) NewGame();
        if (ImGui::MenuItem(m_state == State::Paused ? "Продолжить" : "Пауза", "P"))
            TogglePause();
        ImGui::Separator();
        if (ImGui::MenuItem("Рестарт", "R")) Restart();
        ImGui::EndMenu();
    }
    m_ui.DrawSettingsMenu(m_state);   // меню «Настройки»
    if (ImGui::BeginMenu("Вид")) {
        ImGui::Checkbox("Показать стены", &m_settings.showWalls);
        ImGui::Checkbox("Навигационная сетка", &m_settings.showNavGrid);
        ImGui::Checkbox("Векторы волка (flow-field)", &m_settings.showNavPath);
        ImGui::Checkbox("Отладка (радиусы, видимость)", &m_settings.debug);
        ImGui::EndMenu();
    }
}

// -----------------------------------------------------------------------------
//  Создание уровня с проверкой связности
// -----------------------------------------------------------------------------
void FoxGame::NewGame() {
    m_score    = 0;
    m_lives    = 3.0f;
    m_time     = 0.0f;
    m_state    = State::Playing;
    m_hitFlash = 0.0f;
    m_eatFlash = 0.0f;
    m_invuln   = 0.0f;
    m_newRecord = false;

    m_fox  = Actor{};
    m_fox.radius  = kFoxStartRadius;
    m_wolf = Actor{};
    m_wolf.radius = kWolfRadius;
    m_wolf2 = Actor{};
    m_wolf2.radius = kWolfRadius;
    m_wolf2Active = false;

    // --- Генерация уровня -----------------------------------------------------
    // LevelGen строитrecursive division: камера 25×14 клеток (по 63px)
    // делится стенами, в каждой стене — один проём 2 клетки (126px).
    // Уровень принимается, если:
    //   * flood-fill 8-связный (clearance 20) проходит по всем свободным
    //     клеткам — замкнутых зон нет;
    //   * волк достижим из клетки лисы (flow-field NavGrid 10px).
    // Проёмы 126px — растущая лиса (радиус до 28) протискивается везде.
    struct Attempt {
        std::vector<Wall> walls;
        V2 foxPos, wolfPos;
    };
    Attempt best;
    std::vector<Wall> levelPath;   // ломаная главной тропы (для отладки)
    bool    found = false;

    for (int attempt = 0; attempt < kMaxGenAttempts && !found; ++attempt) {
        LevelGen gen(m_seed + attempt * 7919u);
        // Спавны: лиса слева, волк справа, Y случайный
        std::uniform_real_distribution<float> sy(140.0f, kWorldH - 140.0f);
        gen.foxSpawn  = {220.0f, sy(gen.Rng())};
        gen.wolfSpawn = {kWorldW - 220.0f, sy(gen.Rng())};
        Attempt at;
        at.walls = gen.Build();
        levelPath = gen.Path();

        // --- Проверка уровня (NavGrid) ----------------------------------------
        NavGrid nav(kNavCell);
        nav.BuildAndCheck(at.walls, kNavClearance, gen.foxSpawn);

        // Спавны: свободные достижимые точки РЯДОМ со спавнами тропы
        at.foxPos  = gen.foxSpawn;
        at.wolfPos = gen.wolfSpawn;
        {
            ConnectivityGrid grid(kNavCell);
            grid.MarkBlocked(at.walls, kNavClearance);
            grid.FloodFill(at.foxPos);
            Spawner sp(m_seed + attempt * 7919u);
            sp.SetWorld(&at.walls, &grid, at.foxPos, at.wolfPos,
                        m_fox.radius, m_wolf.radius);
            at.foxPos  = sp.FindReachableSpotNear(gen.foxSpawn,  150.0f, m_fox.radius + 10.0f);
            at.wolfPos = sp.FindReachableSpotNear(gen.wolfSpawn, 150.0f, m_wolf.radius + 10.0f);
        }

        // Волк должен быть достижим из лисы (flow-field из лисы)
        nav.ComputeField(at.foxPos);
        if (nav.IsOpenField() && nav.DistAt(nav.CellX(at.wolfPos.x),
                                            nav.CellY(at.wolfPos.y)) >= 0) {
            best  = std::move(at);
            found = true;
        }
    }

    // Fallback: принимаем последний вариант (если 12 попыток не прошли)
    if (!found) {
        LevelGen gen(m_seed);
        std::uniform_real_distribution<float> sy(140.0f, kWorldH - 140.0f);
        gen.foxSpawn  = {220.0f, sy(gen.Rng())};
        gen.wolfSpawn = {kWorldW - 220.0f, sy(gen.Rng())};
        best.walls    = gen.Build();
        best.foxPos   = gen.foxSpawn;
        best.wolfPos  = gen.wolfSpawn;
    }

    m_walls    = std::move(best.walls);
    m_levelPath = std::move(levelPath);
    m_fox.pos  = best.foxPos;
    m_wolf.pos = best.wolfPos;

    // --- Flood-fill сетка (для спавна предметов) ------------------------------
    {
        ConnectivityGrid grid(kNavCell);
        grid.MarkBlocked(m_walls, kNavClearance);
        grid.FloodFill(m_fox.pos);
        m_connGrid = std::move(grid);
    }

    // --- Спавн предметов в достижимых зонах ---------------------------------
    m_spawner = Spawner(m_seed);
    m_spawner.SetWorld(&m_walls, &m_connGrid,
                       m_fox.pos, m_wolf.pos, m_fox.radius, m_wolf.radius);
    m_traps  = m_spawner.SpawnTraps(m_settings.trapCount);
    m_apples = m_spawner.SpawnApples(m_settings.appleCount);

    // --- Flow-field волка: первый пересчёт ----------------------------------
    m_nav.Build(m_walls, kNavClearance);
    m_nav.ComputeField(m_fox.pos);
    m_navTimer = kNavPeriod;

    m_cam = m_fox.pos;
    m_seed = m_seed * 1664525u + 1013904223u;
}

void FoxGame::Restart() {
    m_score = 0;
    m_lives = 3.0f;
    m_invuln   = 0.0f;
    m_hitFlash = 0.0f;
    m_eatFlash = 0.0f;
    m_newRecord = false;
    m_state = State::Playing;

    m_fox.radius = kFoxStartRadius;
    m_fox.vel = {};
    m_wolf.radius = kWolfRadius;
    m_wolf.vel = {};
    m_wolf2.radius = kWolfRadius;
    m_wolf2.vel = {};
    m_wolf2Active = false;

    for (auto& t : m_traps) { t.armed = true; t.cool = 0.0f; t.anim = 0.0f; }
    m_apples.clear();
    m_apples = m_spawner.SpawnApples(m_settings.appleCount);

    // Лиса — в свободную точку поля, волк — подальше от лисы
    m_fox.pos = m_spawner.FindReachableSpot(m_fox.radius + 10.0f);
    {
        // Волк: ищем точку подальше от лисы среди достижимых
        V2 best = m_fox.pos;
        float bestDist = -1.0f;
        for (int i = 0; i < 60; ++i) {
            const V2 p = m_spawner.FindReachableSpot(m_wolf.radius + 10.0f);
            const float d = Dist(p, m_fox.pos);
            if (d > bestDist) { bestDist = d; best = p; }
        }
        m_wolf.pos = best;
    }
    m_cam = m_fox.pos;
}

void FoxGame::TogglePause() {
    if (m_state == State::Playing)     m_state = State::Paused;
    else if (m_state == State::Paused) m_state = State::Playing;
}

// -----------------------------------------------------------------------------
//  Камера
// -----------------------------------------------------------------------------
void FoxGame::UpdateCamera(float winW, float winH) {
    const float fit = std::min(winW / kWorldW, winH / kWorldH);
    m_zoom = std::max(fit, 0.85f);

    const float k = std::min(1.0f, 8.0f * std::max(m_dt, 1.0f / 120.0f));
    m_cam += (m_fox.pos - m_cam) * k;

    const float halfW = winW * 0.5f / m_zoom, halfH = winH * 0.5f / m_zoom;
    m_cam.x = (kWorldW * m_zoom > winW) ? std::clamp(m_cam.x, halfW, kWorldW - halfW)
                                        : kWorldW * 0.5f;
    m_cam.y = (kWorldH * m_zoom > winH) ? std::clamp(m_cam.y, halfH, kWorldH - halfH)
                                        : kWorldH * 0.5f;
}

ImVec2 FoxGame::ToScreen(V2 p, float winW, float winH) const {
    return ImVec2((p.x - m_cam.x) * m_zoom + winW * 0.5f,
                  (p.y - m_cam.y) * m_zoom + winH * 0.5f);
}

// -----------------------------------------------------------------------------
//  Движение и коллизии
// -----------------------------------------------------------------------------
void FoxGame::MoveActor(Actor& a, V2 wish, float speed, float dt) {
    const V2 dir    = Norm(wish);
    const V2 target = dir * speed;
    const float accel = 12.0f;
    a.vel += (target - a.vel) * std::min(1.0f, accel * dt);
    if (Len(wish) < 1e-3f) a.vel *= std::max(0.0f, 1.0f - 10.0f * dt);
    if (Len(a.vel) > 1.0f) a.facing = std::atan2(a.vel.y, a.vel.x);

    const int steps = std::max(1, (int)std::ceil(
                          Len(a.vel) * dt / std::max(6.0f, a.radius * 0.5f)));
    const float sdt = dt / steps;
    for (int s = 0; s < steps; ++s) {
        a.pos += a.vel * sdt;
        ResolveWalls(a);
    }
    a.pos.x = std::clamp(a.pos.x, a.radius, kWorldW - a.radius);
    a.pos.y = std::clamp(a.pos.y, a.radius, kWorldH - a.radius);
}

void FoxGame::ResolveWalls(Actor& a) {
    for (int iter = 0; iter < 3; ++iter) {
        bool any = false;
        for (const auto& w : m_walls) {
            const HitResult h = CircleVsSegment(a.pos, a.radius, w, kWallThickness);
            if (!h.hit) continue;
            any = true;
            a.pos += h.normal * h.depth;
            const float vn = Dot(a.vel, h.normal);
            if (vn < 0.0f) a.vel -= h.normal * vn;
        }
        if (!any) break;
    }
}

// -----------------------------------------------------------------------------
//  Волк: AI — flow-field (BFS от лисы по NavGrid), прямой рывок при видимости
// -----------------------------------------------------------------------------
V2 FoxGame::WolfSteer() {
    const V2 toFox = m_fox.pos - m_wolf.pos;
    if (LineOfSight(m_wolf.pos, m_fox.pos, m_walls))
        return Norm(toFox);

    // Flow-field: поле пересчитывается в OnCanvas раз в kNavPeriod секунд
    return m_nav.Steer(m_wolf.pos);
}

// -----------------------------------------------------------------------------
//  Точка прицела второго волка: «нос» лисы на расстоянии 4 радиусов впереди.
//  Если лиса смотрит в стену (стена ближе 4r) — цель отражается: ставим
//  точку на стене (ray-cast). Волк 2 бежит к этой точке по своему flow-field
//  (BFS от прицела), перехватывая лису впереди.
// -----------------------------------------------------------------------------
V2 FoxGame::Wolf2Aim() {
    const float reach = m_fox.radius * 4.0f;
    const V2 dir{std::cos(m_fox.facing), std::sin(m_fox.facing)};
    const V2 raw = m_fox.pos + dir * reach;

    // Ray-cast от лисы по направлению взгляда: если стена ближе reach —
    // «нос» за стеной, отражаем цель на стену.
    const RayHit rh = RayCastWalls(m_fox.pos, dir, reach, m_walls);
    if (rh.hit && rh.t < reach - 1e-3f)
        return rh.point;
    return raw;
}

// -----------------------------------------------------------------------------
//  Основной апдейт
// -----------------------------------------------------------------------------
void FoxGame::UpdateGame(float dt) {
    m_time += dt;

    V2 wish{};
    if (ImGui::IsKeyDown(ImGuiKey_A) || ImGui::IsKeyDown(ImGuiKey_LeftArrow))  wish.x -= 1.0f;
    if (ImGui::IsKeyDown(ImGuiKey_D) || ImGui::IsKeyDown(ImGuiKey_RightArrow)) wish.x += 1.0f;
    if (ImGui::IsKeyDown(ImGuiKey_W) || ImGui::IsKeyDown(ImGuiKey_UpArrow))    wish.y -= 1.0f;
    if (ImGui::IsKeyDown(ImGuiKey_S) || ImGui::IsKeyDown(ImGuiKey_DownArrow))  wish.y += 1.0f;

    MoveActor(m_fox,  wish,      m_settings.foxSpeed,  dt);
    MoveActor(m_wolf, WolfSteer(), m_settings.wolfSpeed, dt);

    // --- второй волк: спавн при kSecondWolfScore яблоках ----------------------
    if (!m_wolf2Active && m_score >= kSecondWolfScore) {
        m_wolf2Active = true;
        m_wolf2 = Actor{};
        m_wolf2.radius = kWolfRadius;
        // Спавн подальше от лисы (и от первого волка) в достижимой точке
        V2 best = m_fox.pos;
        float bestDist = -1.0f;
        for (int i = 0; i < 60; ++i) {
            const V2 p = m_spawner.FindReachableSpot(m_wolf2.radius + 10.0f);
            const float d = std::min(Dist(p, m_fox.pos), Dist(p, m_wolf.pos));
            if (d > bestDist) { bestDist = d; best = p; }
        }
        m_wolf2.pos = best;
        m_nav.ComputeField2(Wolf2Aim());   // первое поле для волка 2
    }
    if (m_wolf2Active)
        MoveActor(m_wolf2, m_nav.Steer2(m_wolf2.pos, Wolf2Aim()),
                  m_settings.wolfSpeed, dt);

    if (m_invuln   > 0.0f) m_invuln   -= dt;
    if (m_hitFlash > 0.0f) m_hitFlash -= dt;
    if (m_eatFlash > 0.0f) m_eatFlash -= dt;

    // --- капканы -------------------------------------------------------------
    for (auto& t : m_traps) {
        if (t.cool > 0.0f) {
            t.cool -= dt;
            if (t.cool <= 0.0f) t.armed = true;
        }
        if (t.anim > 0.0f) t.anim -= dt;

        if (t.armed && Dist(t.pos, m_fox.pos) < 22.0f + m_fox.radius * 0.5f) {
            t.armed = false;
            t.cool  = Trap::kCoolTime;
            t.anim  = 0.35f;
            if (m_invuln <= 0.0f) {
                m_lives  -= m_settings.trapDamage;
                m_invuln  = m_settings.invulnTime;
                m_hitFlash = 0.35f;
                m_fox.vel += Norm(m_fox.pos - t.pos) * 320.0f;
                if (m_lives <= 0.0f) { m_lives = 0.0f; Die(); return; }
            }
        }
    }

    // --- яблоки --------------------------------------------------------------
    for (auto& a : m_apples) {
        a.pulse += dt;
        if (a.alive && Dist(a.pos, m_fox.pos) < 18.0f + m_fox.radius * 0.6f) {
            a.alive = false;
            EatApple();
        }
    }
    m_apples.erase(std::remove_if(m_apples.begin(), m_apples.end(),
                                  [](const Apple& a) { return !a.alive; }),
                   m_apples.end());
    while ((int)m_apples.size() < m_settings.appleCount)
        m_apples.push_back(m_spawner.SpawnApple());

    // --- волк догнал лису ----------------------------------------------------
    if (m_invuln <= 0.0f &&
        Dist(m_wolf.pos, m_fox.pos) < m_wolf.radius + m_fox.radius * 0.8f) {
        m_lives   -= 1.0f;
        m_invuln   = m_settings.invulnTime * 1.5f;
        m_hitFlash = 0.45f;
        m_fox.vel += Norm(m_fox.pos - m_wolf.pos) * 420.0f;
        if (m_lives <= 0.0f) { m_lives = 0.0f; Die(); }
    }

    // --- второй волк догнал лису (тоже отнимает жизнь) ------------------------
    if (m_wolf2Active && m_invuln <= 0.0f &&
        Dist(m_wolf2.pos, m_fox.pos) < m_wolf2.radius + m_fox.radius * 0.8f) {
        m_lives   -= 1.0f;
        m_invuln   = m_settings.invulnTime * 1.5f;
        m_hitFlash = 0.45f;
        m_fox.vel += Norm(m_fox.pos - m_wolf2.pos) * 420.0f;
        if (m_lives <= 0.0f) { m_lives = 0.0f; Die(); }
    }
}

void FoxGame::EatApple() {
    m_score   += 1;
    m_eatFlash = 0.3f;
    // Линейный рост: от 14 до maxRadius за kScorePerMax яблок
    const auto g = GameUI::GrowForApple(m_fox.radius, m_settings.maxRadius,
                                        m_score, kScorePerMax);
    m_fox.radius = g.newRadius;
    // Волк НЕ растёт от яблок — радиус фиксирован (kWolfRadius)

    // Обновляем данные спавнера (радиусы меняются)
    m_spawner.SetWorld(&m_walls, &m_connGrid,
                       m_fox.pos, m_wolf.pos, m_fox.radius, m_wolf.radius);
}

void FoxGame::Die() {
    m_state = State::Dead;
    if (m_score > m_best) { m_best = m_score; m_newRecord = true; }
    else                  { m_newRecord = false; }
}

// -----------------------------------------------------------------------------
//  Отрисовка мира
// -----------------------------------------------------------------------------
void FoxGame::DrawWorld(float winW, float winH) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float z  = m_zoom;

    const ImVec2 tl = ToScreen({0.0f, 0.0f}, winW, winH);
    const ImVec2 br = ToScreen({kWorldW, kWorldH}, winW, winH);
    dl->AddRectFilled(tl, br, IM_COL32(24, 30, 26, 255));

    const float grid = 100.0f * z;
    for (float x = tl.x; x < br.x; x += grid)
        dl->AddLine(ImVec2(x, tl.y), ImVec2(x, br.y), IM_COL32(34, 42, 36, 255), 1.0f);
    for (float y = tl.y; y < br.y; y += grid)
        dl->AddLine(ImVec2(tl.x, y), ImVec2(br.x, y), IM_COL32(34, 42, 36, 255), 1.0f);

    // Навигационная сетка (flow-field волка) — отладочный оверлей
    if (m_settings.showNavGrid || m_settings.showNavPath) {
        const auto toScreenFn = [this, winW, winH](V2 p) {
            return ToScreen(p, winW, winH);
        };
        m_nav.DrawNav(dl, m_levelPath, m_zoom, toScreenFn);
    }

    if (m_settings.showWalls) {
        for (const auto& w : m_walls) {
            const ImVec2 a = ToScreen(w.a, winW, winH), b = ToScreen(w.b, winW, winH);
            dl->AddLine(a, b, IM_COL32(70, 90, 78, 255),   7.0f * z);
            dl->AddLine(a, b, IM_COL32(126, 152, 132, 255), 3.0f * z);
        }
    }

    // капканы
    for (const auto& t : m_traps) {
        const ImVec2 p = ToScreen(t.pos, winW, winH);
        const float  r = 20.0f * z;
        if (t.armed) {
            dl->AddCircleFilled(p, r, IM_COL32(60, 60, 66, 255));
            const int teeth = 8;
            for (int i = 0; i < teeth; ++i) {
                const float a0 = (float)i / teeth * 6.28318f + m_time * 0.4f;
                const V2 d{std::cos(a0), std::sin(a0)};
                dl->AddLine(p, ImVec2(p.x + d.x * r * 1.25f, p.y + d.y * r * 1.25f),
                            IM_COL32(190, 196, 205, 255), 2.0f * z);
            }
            dl->AddCircle(p, r, IM_COL32(220, 226, 235, 255), 0, 2.0f * z);
        } else {
            dl->AddCircleFilled(p, r * 0.7f, IM_COL32(48, 48, 52, 255));
            dl->AddCircle(p, r * 0.7f, IM_COL32(110, 116, 124, 255), 0, 2.0f * z);
            const float frac = 1.0f - std::clamp(t.cool / Trap::kCoolTime, 0.0f, 1.0f);
            dl->PathClear();
            dl->PathArcTo(p, r, -1.5708f, -1.5708f + 6.28318f * frac, 20);
            dl->PathStroke(IM_COL32(240, 160, 70, 255), 0, 3.0f * z);
        }
    }

    // яблоки
    for (const auto& a : m_apples) {
        if (!a.alive) continue;
        const ImVec2 p = ToScreen(a.pos, winW, winH);
        const float pulse = 1.0f + std::sin(a.pulse * 3.0f) * 0.08f;
        const float r = 11.0f * z * pulse;
        dl->AddCircleFilled(p, r + 3.0f * z, IM_COL32(150, 40, 40, 90));
        dl->AddCircleFilled(p, r, IM_COL32(214, 58, 58, 255));
        dl->AddCircleFilled(ImVec2(p.x - r * 0.3f, p.y - r * 0.35f),
                            r * 0.3f, IM_COL32(255, 170, 170, 200));
        dl->AddLine(ImVec2(p.x, p.y - r), ImVec2(p.x + 2.0f * z, p.y - r - 6.0f * z),
                    IM_COL32(110, 74, 40, 255), 2.0f * z);
        dl->AddTriangleFilled(ImVec2(p.x + 2.0f * z, p.y - r - 5.0f * z),
                              ImVec2(p.x + 9.0f * z, p.y - r - 9.0f * z),
                              ImVec2(p.x + 4.0f * z, p.y - r - 1.0f * z),
                              IM_COL32(96, 170, 80, 255));
    }

    // акторы
    Draw::Wolf(dl, ToScreen(m_wolf.pos, winW, winH),
               m_wolf.radius * z, m_wolf.facing, z);
    if (m_wolf2Active)
        Draw::Wolf(dl, ToScreen(m_wolf2.pos, winW, winH),
                   m_wolf2.radius * z, m_wolf2.facing, z);
    const bool blink = m_invuln > 0.0f && ((int)(m_time * 12.0f) % 2 == 0);
    Draw::Fox(dl, ToScreen(m_fox.pos, winW, winH),
              m_fox.radius * z, m_fox.facing, z, blink);

    // вспышки
    if (m_hitFlash > 0.0f) {
        const float k = std::clamp(m_hitFlash / 0.35f, 0.0f, 1.0f);
        dl->AddRectFilled(ImVec2(0, 0), ImVec2(winW, winH),
                          IM_COL32(200, 40, 40, (int)(120.0f * k)));
    }
    if (m_eatFlash > 0.0f) {
        const float k = std::clamp(m_eatFlash / 0.3f, 0.0f, 1.0f);
        dl->AddRectFilled(ImVec2(0, 0), ImVec2(winW, winH),
                          IM_COL32(255, 200, 90, (int)(60.0f * k)));
    }

    if (m_settings.debug) DrawDebug(winW, winH);
}

void FoxGame::DrawDebug(float winW, float winH) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddCircle(ToScreen(m_fox.pos, winW, winH),  m_fox.radius  * m_zoom, IM_COL32(0, 255, 255, 200));
    dl->AddCircle(ToScreen(m_wolf.pos, winW, winH), m_wolf.radius * m_zoom, IM_COL32(255, 0, 255, 200));
    const bool los = LineOfSight(m_wolf.pos, m_fox.pos, m_walls);
    dl->AddLine(ToScreen(m_wolf.pos, winW, winH), ToScreen(m_fox.pos, winW, winH),
                los ? IM_COL32(0, 255, 0, 200) : IM_COL32(255, 0, 255, 200), 1.5f);

    if (m_wolf2Active) {
        dl->AddCircle(ToScreen(m_wolf2.pos, winW, winH), m_wolf2.radius * m_zoom,
                      IM_COL32(255, 120, 0, 220));
        // Точка прицела (нос лисы) и луч взгляда
        const V2 aim = Wolf2Aim();
        dl->AddLine(ToScreen(m_fox.pos, winW, winH), ToScreen(aim, winW, winH),
                    IM_COL32(255, 200, 90, 220), 1.5f);
        dl->AddCircleFilled(ToScreen(aim, winW, winH), 4.0f * m_zoom,
                            IM_COL32(255, 200, 90, 255));
    }
}

} // namespace fox
