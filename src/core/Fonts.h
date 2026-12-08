#pragma once
#include <imgui.h>
#include <string>

namespace fox {

struct LoadedFonts {
    ImFont*     main = nullptr;   // основной шрифт (+ эмодзи подмешаны в него)
    std::string mainPath;         // какой файл реально загрузился
    std::string emojiPath;        // пусто — эмодзи-шрифт не найден
    bool        colorEmoji = false;
};

// Ищет шрифты в таком порядке:
//   1) assets/fonts/main.ttf и assets/fonts/emoji.ttf рядом с exe (свои шрифты);
//   2) системные шрифты Windows / Linux / macOS.
// С ImGui 1.92+ глифы грузятся по требованию — диапазоны (кириллица и т.п.)
// указывать не нужно, работает любой символ, который есть в файле шрифта.
LoadedFonts LoadFonts(float sizePixels);

std::string ExecutableDir();

} // namespace fox
