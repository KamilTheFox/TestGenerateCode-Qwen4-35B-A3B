#include "core/Fonts.h"

#include <cstdlib>
#include <filesystem>
#include <vector>

#ifdef IMGUI_ENABLE_FREETYPE
#include <imgui_freetype.h>
#endif

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#elif defined(__APPLE__)
#  include <mach-o/dyld.h>
#endif

namespace fs = std::filesystem;

namespace fox {

std::string ExecutableDir() {
    std::error_code ec;
#if defined(_WIN32)
    wchar_t buf[MAX_PATH * 4];
    DWORD n = GetModuleFileNameW(nullptr, buf, (DWORD)(sizeof(buf) / sizeof(buf[0])));
    if (n == 0) return ".";
    return fs::path(std::wstring(buf, n)).parent_path().u8string();
#elif defined(__APPLE__)
    char buf[4096]; uint32_t size = sizeof(buf);
    if (_NSGetExecutablePath(buf, &size) != 0) return ".";
    return fs::canonical(buf, ec).parent_path().string();
#else
    fs::path p = fs::read_symlink("/proc/self/exe", ec);
    return ec ? std::string(".") : p.parent_path().string();
#endif
}

static bool FileExists(const std::string& p) {
    std::error_code ec;
    return !p.empty() && fs::is_regular_file(fs::u8path(p), ec);
}

static std::string FirstExisting(const std::vector<std::string>& candidates) {
    for (const auto& c : candidates)
        if (FileExists(c)) return c;
    return {};
}

#if defined(_WIN32)
static std::string WindowsFontsDir() {
    const char* windir = std::getenv("WINDIR");
    return std::string(windir ? windir : "C:\\Windows") + "\\Fonts\\";
}
#endif

static std::vector<std::string> MainFontCandidates(const std::string& assets) {
    std::vector<std::string> v = { assets + "/main.ttf", assets + "/main.otf" };
#if defined(_WIN32)
    const std::string w = WindowsFontsDir();
    v.insert(v.end(), { w + "segoeui.ttf", w + "arial.ttf", w + "tahoma.ttf" });
#elif defined(__APPLE__)
    v.insert(v.end(), { "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
                        "/Library/Fonts/Arial Unicode.ttf",
                        "/System/Library/Fonts/Supplemental/Arial.ttf" });
#else
    // Debian/Ubuntu/Astra, Fedora, Arch, openSUSE
    v.insert(v.end(), {
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
        "/usr/share/fonts/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/google-noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/google-noto-vf/NotoSans[wght].ttf",
        "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/DejaVuSans.ttf",
    });
#endif
    return v;
}

static std::vector<std::string> EmojiFontCandidates(const std::string& assets) {
    std::vector<std::string> v = { assets + "/emoji.ttf" };
#if defined(_WIN32)
    v.push_back(WindowsFontsDir() + "seguiemj.ttf");          // Segoe UI Emoji (COLR)
#elif defined(__APPLE__)
    v.push_back("/System/Library/Fonts/Apple Color Emoji.ttc");
#else
    // Noto Color Emoji (стандарт в Linux) хранит эмодзи PNG-картинками фиксированного
    // размера — ImGui их не масштабирует и рисует пустоту. Поэтому CMake кладёт
    // рядом с exe векторный цветной Twemoji (assets/fonts/emoji.ttf), а тут —
    // запасные варианты (монохромные контуры).
    v.insert(v.end(), {
        "/usr/share/fonts/truetype/twemoji/TwitterColorEmoji-SVGinOT.ttf",
        "/usr/share/fonts/truetype/noto/NotoEmoji-Regular.ttf",
        "/usr/share/fonts/noto/NotoEmoji-Regular.ttf",
        "/usr/share/fonts/truetype/ancient-scripts/Symbola_hint.ttf",
    });
#endif
    return v;
}

LoadedFonts LoadFonts(float size) {
    ImGuiIO& io = ImGui::GetIO();
    LoadedFonts out;
    const std::string assets = ExecutableDir() + "/assets/fonts";

    // --- 1. Основной шрифт ---------------------------------------------------
    out.mainPath = FirstExisting(MainFontCandidates(assets));
    if (!out.mainPath.empty()) {
        ImFontConfig cfg;
        cfg.OversampleH = 2;
        out.main = io.Fonts->AddFontFromFileTTF(out.mainPath.c_str(), size, &cfg);
    }
    if (!out.main) {
        // Встроенный шрифт ImGui: только латиница, но программа хотя бы запустится
        ImFontConfig cfg;
        cfg.SizePixels = size;
        out.main = io.Fonts->AddFontDefault(&cfg);
        out.mainPath = "(встроенный ProggyClean — без кириллицы!)";
    }

    // --- 2. Эмодзи: подмешиваем (MergeMode) в основной шрифт -----------------
    out.emojiPath = FirstExisting(EmojiFontCandidates(assets));
    if (!out.emojiPath.empty()) {
        ImFontConfig cfg;
        cfg.MergeMode = true;
#ifdef IMGUI_ENABLE_FREETYPE
        cfg.FontLoaderFlags |= ImGuiFreeTypeLoaderFlags_LoadColor; // цветные глифы
        out.colorEmoji = true;
#endif
        if (!io.Fonts->AddFontFromFileTTF(out.emojiPath.c_str(), size, &cfg)) {
            out.emojiPath.clear();
            out.colorEmoji = false;
        }
    }
    return out;
}

} // namespace fox
