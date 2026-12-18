#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <filesystem>
#include <algorithm>

namespace fs = std::filesystem;

struct AppItem {
    std::string name;
    std::string desc;
    std::string cmd;
    SDL_Color color;
    float scaleAnim;
};

struct MarketItem {
    std::string title;
    std::string desc;
    std::string checkBin;
    std::string pkgName;
    std::string postCmd;
};
std::string runCmd(const std::string& cmd) {
    std::string res;
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return "";
    char buf[256];
    while (fgets(buf, sizeof(buf), pipe)) res += buf;
    pclose(pipe);
    while (!res.empty() && (res.back() == '\n' || res.back() == '\r')) res.pop_back();
    return res;
}

bool hasBinary(const std::string& bin) {
    return !runCmd("which " + bin + " 2>/dev/null").empty();
}

int readPercentFile(const std::string& path) {
    std::ifstream f(path);
    int p = 0;
    if (f.is_open()) f >> p;
    return std::clamp(p, 0, 100);
}
void drawRect(SDL_Renderer* r, int x, int y, int w, int h, SDL_Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_Rect rc = { x, y, w, h };
    SDL_RenderFillRect(r, &rc);
}

void drawBorder(SDL_Renderer* r, int x, int y, int w, int h, int t, SDL_Color c) {
    drawRect(r, x, y, w, t, c);
    drawRect(r, x, y + h - t, w, t, c);
    drawRect(r, x, y, t, h, c);
    drawRect(r, x + w - t, y, t, h, c);
}

void drawText(SDL_Renderer* r, TTF_Font* f, const std::string& t, int x, int y, SDL_Color c) {
    if (t.empty() || !f) return;
    SDL_Surface* s = TTF_RenderUTF8_Blended(f, t.c_str(), c);
    if (!s) return;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(r, s);
    SDL_Rect dst = { x, y, s->w, s->h };
    SDL_RenderCopy(r, tex, nullptr, &dst);
    SDL_FreeSurface(s);
    SDL_DestroyTexture(tex);
}

void drawTextCenter(SDL_Renderer* r, TTF_Font* f, const std::string& t, int cx, int y, SDL_Color c) {
    if (t.empty() || !f) return;
    SDL_Surface* s = TTF_RenderUTF8_Blended(f, t.c_str(), c);
    if (!s) return;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(r, s);
    SDL_Rect dst = { cx - s->w / 2, y, s->w, s->h };
    SDL_RenderCopy(r, tex, nullptr, &dst);
    SDL_FreeSurface(s);
    SDL_DestroyTexture(tex);
}
void startMarketInstall(const MarketItem& item) {
    if (fs::exists("/tmp/market_busy")) return;
    std::string script =
        "touch /tmp/market_busy && echo 5 > /tmp/app_progress && "
        "(DEBIAN_FRONTEND=noninteractive apt-get update -qq && echo 20 > /tmp/app_progress && "
        "DEBIAN_FRONTEND=noninteractive apt-get install -y -qq " + item.pkgName + " && "
        "echo 80 > /tmp/app_progress && " + item.postCmd + " && "
        "echo 100 > /tmp/app_progress; rm -f /tmp/market_busy) >/dev/null 2>&1 &";
    int r = system(script.c_str()); (void)r;
}

int main() {
    int q = system("rmmod pcspkr 2>/dev/null || true; plymouth quit 2>/dev/null || true"); (void)q;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "2");
    SDL_Init(SDL_INIT_VIDEO);
    TTF_Init();

    SDL_Window* win = SDL_CreateWindow("MyTV OS 2.0", 0, 0, 1280, 720, SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);

    TTF_Font* fTitle = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 34);
    TTF_Font* fSub   = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 20);
    TTF_Font* fSmall = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 16);
    TTF_Font* fMono  = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", 16);
    std::vector<AppItem> apps = {
        { "Браузер", "Интернет в ТВ-режиме", "chromium --no-sandbox --kiosk --force-device-scale-factor=1.5 --enable-spatial-navigation --user-agent=\"Mozilla/5.0 (X11; Linux x86_64; SmartTV) AppleWebKit/537.36 Chrome/120.0.0.0 Safari/537.36\" https://google.com &", { 28, 92, 168, 255 }, 1.0f },
        { "Поиск", "Быстрый запрос в Google", "OPEN_OSK", { 0, 122, 204, 255 }, 0.0f },
        { "Медиаплеер", "Видео и музыка (VLC)", "vlc --fullscreen &", { 196, 86, 24, 255 }, 0.0f },
        { "Проводник", "Файлы, флешки, .exe и .apk", "OPEN_FILES", { 34, 139, 87, 255 }, 0.0f },
        { "Маркет", "Установка программ и сред", "OPEN_MARKET", { 112, 62, 178, 255 }, 0.0f },
        { "Настройки", "Сеть, экран, система и OTA", "OPEN_SETTINGS", { 65, 75, 92, 255 }, 0.0f }
    };

    std::vector<MarketItem> market = {
        { "Поддержка Windows (.exe)", "Среда Wine с автонастройкой", "wine", "wine wine64", "wineboot --init" },
        { "Поддержка Android (.apk)", "Контейнер Waydroid для ТВ", "waydroid", "waydroid", "waydroid init -f" },
        { "Kodi Media Center", "Домашний кинотеатр и IPTV", "kodi", "kodi", "true" },
        { "SMPlayer", "Лёгкий видеоплеер", "smplayer", "smplayer", "true" }
    };

    std::vector<std::vector<std::string>> oskEn = {
        { "1","2","3","4","5","6","7","8","9","0" },
        { "q","w","e","r","t","y","u","i","o","p" },
        { "a","s","d","f","g","h","j","k","l","-" },
        { "z","x","c","v","b","n","m",".","/","_" },
        { "RU","ПРОБЕЛ","СТЕРЕТЬ","ГОТОВО" }
    };
    std::vector<std::vector<std::string>> oskRu = {
        { "1","2","3","4","5","6","7","8","9","0" },
        { "й","ц","у","к","е","н","г","ш","щ","з" },
        { "ф","ы","в","а","п","р","о","л","д","ж" },
        { "я","ч","с","м","и","т","ь","б","ю","." },
        { "EN","ПРОБЕЛ","СТЕРЕТЬ","ГОТОВО" }
    };
    int screen = 0, appIdx = 0, subIdx = 0;
    float camX = 0.0f, velX = 0.0f;

    bool oskOpen = false, oskRus = false;
    int oskR = 1, oskC = 0, oskPurpose = 0;
    std::string oskText;

    std::string curDir = "/home/tvuser/storage";
    std::vector<std::string> dirEntries;
    auto refreshDir = [&]() {
        dirEntries.clear();
        if (curDir != "/") dirEntries.push_back(".. (Назад)");
        if (fs::exists(curDir)) {
            for (const auto& entry : fs::directory_iterator(curDir)) {
                dirEntries.push_back(entry.path().filename().string());
            }
        }
        subIdx = 0;
    };

    std::vector<std::string> termLines = { "MyTV OS 2.0 • Системный терминал", "Откройте экранную клавиатуру для ввода команды" };
    bool running = true;
    SDL_Event e;
    Uint32 lastTick = SDL_GetTicks();

    while (running) {
        Uint32 now = SDL_GetTicks();
        float dt = std::min((now - lastTick) / 1000.0f, 0.05f);
        lastTick = now;

        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = false;
            if (e.type == SDL_KEYDOWN) {
                SDL_Keycode k = e.key.keysym.sym;
                if (oskOpen) {
                    auto& grid = oskRus ? oskRu : oskEn;
                    if (k == SDLK_UP) {
                        oskR = (oskR - 1 + (int)grid.size()) % (int)grid.size();
                        if (oskC >= (int)grid[oskR].size()) oskC = (int)grid[oskR].size() - 1;
                    } else if (k == SDLK_DOWN) {
                        oskR = (oskR + 1) % (int)grid.size();
                        if (oskC >= (int)grid[oskR].size()) oskC = (int)grid[oskR].size() - 1;
                    } else if (k == SDLK_LEFT) {
                        oskC = (oskC - 1 + (int)grid[oskR].size()) % (int)grid[oskR].size();
                    } else if (k == SDLK_RIGHT) {
                        oskC = (oskC + 1) % (int)grid[oskR].size();
                    } else if (k == SDLK_ESCAPE || k == SDLK_BACKSPACE) {
                        if (!oskText.empty()) {
                            while (!oskText.empty() && (oskText.back() & 0xC0) == 0x80) oskText.pop_back();
                            if (!oskText.empty()) oskText.pop_back();
                        } else {
                            oskOpen = false;
                        }
                    } else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
                        std::string key = grid[oskR][oskC];
                        if (key == "RU" || key == "EN") oskRus = !oskRus;
                        else if (key == "ПРОБЕЛ") oskText += " ";
                        else if (key == "СТЕРЕТЬ") {
                            if (!oskText.empty()) {
                                while (!oskText.empty() && (oskText.back() & 0xC0) == 0x80) oskText.pop_back();
                                if (!oskText.empty()) oskText.pop_back();
                            }
                        } else if (key == "ГОТОВО") {
                            oskOpen = false;
                            if (oskPurpose == 0 && !oskText.empty()) {
                                std::string cmd = "chromium --no-sandbox --kiosk --force-device-scale-factor=1.5 --enable-spatial-navigation \"https://google.com" + oskText + "\" &";
                                int r = system(cmd.c_str()); (void)r;
                            } else if (oskPurpose == 1 && !oskText.empty()) {
                                termLines.push_back("$ " + oskText);
                                std::string out = runCmd(oskText + " 2>&1");
                                if (!out.empty()) termLines.push_back(out);
                                if (termLines.size() > 14) termLines.erase(termLines.begin(), termLines.begin() + (termLines.size() - 14));
                            }
                            oskText.clear();
                        } else oskText += key;
                    }
                    continue;
                }
                if (screen == 0) {
                    if (k == SDLK_LEFT && appIdx > 0) { appIdx--; velX -= 180.0f; }
                    if (k == SDLK_RIGHT && appIdx < (int)apps.size() - 1) { appIdx++; velX += 180.0f; }
                    if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
                        std::string c = apps[appIdx].cmd;
                        if (c == "OPEN_OSK") { oskOpen = true; oskPurpose = 0; oskText.clear(); oskR = 1; oskC = 0; }
                        else if (c == "OPEN_MARKET") { screen = 1; subIdx = 0; }
                        else if (c == "OPEN_SETTINGS") { screen = 2; subIdx = 0; }
                        else if (c == "OPEN_FILES") { screen = 3; refreshDir(); }
                        else { int r = system(c.c_str()); (void)r; }
                    }
                } else {
                    if (k == SDLK_ESCAPE || k == SDLK_BACKSPACE) screen = 0;
                    else if (screen == 1) {
                        if (k == SDLK_UP && subIdx > 0) subIdx--;
                        if (k == SDLK_DOWN && subIdx < (int)market.size() - 1) subIdx++;
                        if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && !hasBinary(market[subIdx].checkBin)) startMarketInstall(market[subIdx]);
                    } else if (screen == 2) {
                        if (k == SDLK_UP && subIdx > 0) subIdx--;
                        if (k == SDLK_DOWN && subIdx < 3) subIdx++;
                        if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
                            if (subIdx == 0) { int r = system("/opt/tv-os/ota_update.sh"); (void)r; }
                            else if (subIdx == 1) screen = 4;
                            else if (subIdx == 2) { int r = system("sync && echo 3 > /proc/sys/vm/drop_caches 2>/dev/null || true"); (void)r; }
                            else if (subIdx == 3) { int r = system("poweroff"); (void)r; }
                        }
                    } else if (screen == 3) {
                        if (k == SDLK_UP && subIdx > 0) subIdx--;
                        if (k == SDLK_DOWN && subIdx < (int)dirEntries.size() - 1) subIdx++;
                        if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && !dirEntries.empty()) {
                            std::string sel = dirEntries[subIdx];
                            if (sel == ".. (Назад)") { curDir = fs::path(curDir).parent_path().string(); if (curDir.empty()) curDir = "/"; refreshDir(); }
                            else {
                                fs::path p = fs::path(curDir) / sel;
                                if (fs::is_directory(p)) { curDir = p.string(); refreshDir(); }
                                else {
                                    std::string ext = p.extension().string();
                                    if (ext == ".exe") { int r = system(("wine \"" + p.string() + "\" &").c_str()); (void)r; }
                                    else if (ext == ".apk") { int r = system(("(waydroid app install \"" + p.string() + "\" && waydroid show-full-ui) &").c_str()); (void)r; }
                                    else { int r = system(("xdg-open \"" + p.string() + "\" &").c_str()); (void)r; }
                                }
                            }
                        }
                    } else if (screen == 4 && (k == SDLK_RETURN || k == SDLK_KP_ENTER)) {
                        oskOpen = true; oskPurpose = 1; oskText.clear(); oskR = 1; oskC = 0;
                    }
                }
            }
        }

        float targetX = appIdx * 320.0f;
        float diff = targetX - camX;
        velX = velX * std::pow(0.0015f, dt) + diff * 18.0f * dt;
        camX += velX * dt * 6.5f;
        if (std::abs(diff) < 0.4f && std::abs(velX) < 1.0f) { camX = targetX; velX = 0.0f; }

        for (int i = 0; i < (int)apps.size(); ++i) {
            float targetS = (i == appIdx && screen == 0) ? 1.0f : 0.0f;
            apps[i].scaleAnim += (targetS - apps[i].scaleAnim) * std::min(1.0f, dt * 14.0f);
        }
        int W, H;
        SDL_GetRendererOutputSize(ren, &W, &H);
        drawRect(ren, 0, 0, W, H, { 11, 15, 24, 255 });

        std::string ver = runCmd("cat /opt/tv-os/version.txt 2>/dev/null");
        if (ver.empty()) ver = "2.0";
        drawText(ren, fSub, "MyTV OS " + ver, 48, 28, { 240, 245, 255, 255 });
        drawText(ren, fSub, runCmd("date +%H:%M"), W - 110, 28, { 180, 195, 220, 255 });

        if (screen == 0) {
            int baseStartX = W / 2 - 140, baseY = H / 2 - 120;
            for (int i = 0; i < (int)apps.size(); ++i) {
                float s = apps[i].scaleAnim;
                int cardW = 280 + (int)(26 * s), cardH = 220 + (int)(22 * s);
                int cx = baseStartX + i * 320 - (int)camX - (int)(13 * s);
                int cy = baseY - (int)(18 * s);
                SDL_Color bg = apps[i].color;
                bg.r = std::min(255, bg.r + (int)(22 * s));
                bg.g = std::min(255, bg.g + (int)(22 * s));
                bg.b = std::min(255, bg.b + (int)(22 * s));
                drawRect(ren, cx, cy, cardW, cardH, bg);
                if (s > 0.05f) drawBorder(ren, cx - 3, cy - 3, cardW + 6, cardH + 6, 3, { 255, 255, 255, (Uint8)(230 * s) });
                drawText(ren, fSub, apps[i].name, cx + 22, cy + cardH - 76, { 255, 255, 255, 255 });
                drawText(ren, fSmall, apps[i].desc, cx + 22, cy + cardH - 44, { 220, 232, 248, 255 });
            }
            drawText(ren, fSmall, "Навигация: влево и вправо • Открыть: выбор", 48, H - 46, { 130, 145, 170, 255 });
        } else if (screen == 1) {
            drawText(ren, fTitle, "Маркет приложений", 48, 78, { 255, 255, 255, 255 });
            bool busy = fs::exists("/tmp/market_busy");
            int appPct = busy ? readPercentFile("/tmp/app_progress") : 0;
            for (int i = 0; i < (int)market.size(); ++i) {
                int y = 145 + i * 112;
                bool sel = (i == subIdx);
                drawRect(ren, 48, y, W - 96, 94, sel ? SDL_Color{ 36, 48, 74, 255 } : SDL_Color{ 22, 29, 44, 255 });
                if (sel) drawBorder(ren, 48, y, W - 96, 94, 2, { 90, 175, 255, 255 });
                drawText(ren, fSub, market[i].title, 72, y + 16, { 255, 255, 255, 255 });
                drawText(ren, fSmall, market[i].desc, 72, y + 50, { 170, 185, 210, 255 });
                if (hasBinary(market[i].checkBin)) drawText(ren, fSub, "Установлено", W - 240, y + 32, { 80, 220, 130, 255 });
                else if (busy && sel) {
                    drawRect(ren, W - 310, y + 32, 220, 28, { 15, 20, 32, 255 });
                    drawRect(ren, W - 310, y + 32, (220 * appPct) / 100, 28, { 0, 140, 255, 255 });
                    drawTextCenter(ren, fSmall, std::to_string(appPct) + "%", W - 200, y + 36, { 255, 255, 255, 255 });
                } else drawText(ren, fSub, "Установить", W - 230, y + 32, { 110, 190, 255, 255 });
            }
            drawText(ren, fSmall, "Выбор: вверх и вниз • Установить: подтвердить • Назад: выход", 48, H - 46, { 130, 145, 170, 255 });
        } else if (screen == 2) {
            drawText(ren, fTitle, "Настройки системы", 48, 78, { 255, 255, 255, 255 });
            int otaPct = readPercentFile("/tmp/ota_progress");
            std::string avail = runCmd("cat /opt/tv-os/.update_available 2>/dev/null");
            std::vector<std::string> opts = {
                avail.empty() ? "Проверить и установить обновление OTA" : "Доступно обновление до " + avail + " (" + std::to_string(otaPct) + "%)",
                "Открыть системный терминал",
                "Очистить оперативную память",
                "Выключить устройство"
            };
            for (int i = 0; i < (int)opts.size(); ++i) {
                int y = 145 + i * 86;
                bool sel = (i == subIdx);
                drawRect(ren, 48, y, W - 96, 68, sel ? SDL_Color{ 36, 48, 74, 255 } : SDL_Color{ 22, 29, 44, 255 });
                if (sel) drawBorder(ren, 48, y, W - 96, 68, 2, { 90, 175, 255, 255 });
                drawText(ren, fSub, opts[i], 72, y + 20, { 245, 248, 255, 255 });
            }
            drawText(ren, fSmall, "Выбор: вверх и вниз • Выполнить: подтвердить • Назад: выход", 48, H - 46, { 130, 145, 170, 255 });
        } else if (screen == 3) {
            drawText(ren, fTitle, "Проводник: " + curDir, 48, 78, { 255, 255, 255, 255 });
            int maxShow = 8, start = std::max(0, subIdx - maxShow + 1);
            for (int i = start; i < std::min((int)dirEntries.size(), start + maxShow); ++i) {
                int y = 145 + (i - start) * 58;
                drawRect(ren, 48, y, W - 96, 48, (i == subIdx) ? SDL_Color{ 36, 48, 74, 255 } : SDL_Color{ 22, 29, 44, 255 });
                drawText(ren, fSub, dirEntries[i], 72, y + 11, { 240, 245, 255, 255 });
            }
            drawText(ren, fSmall, "Навигация: вверх и вниз • Открыть: подтвердить • Назад: выход", 48, H - 46, { 130, 145, 170, 255 });
        } else if (screen == 4) {
            drawText(ren, fTitle, "Системный терминал", 48, 78, { 255, 255, 255, 255 });
            drawRect(ren, 48, 135, W - 96, H - 210, { 16, 20, 28, 255 });
            drawBorder(ren, 48, 135, W - 96, H - 210, 1, { 60, 75, 100, 255 });
            for (int i = 0; i < (int)termLines.size(); ++i) drawText(ren, fMono, termLines[i], 68, 152 + i * 28, { 130, 240, 160, 255 });
            drawText(ren, fSmall, "Открыть клавиатуру: подтвердить • Вернуться в меню: выход", 48, H - 46, { 130, 145, 170, 255 });
        }

        if (oskOpen) {
            drawRect(ren, 0, 0, W, H, { 5, 8, 14, 215 });
            int kw = 860, kh = 430, kx = (W - kw) / 2, ky = (H - kh) / 2;
            drawRect(ren, kx, ky, kw, kh, { 24, 31, 46, 255 });
            drawBorder(ren, kx, ky, kw, kh, 2, { 80, 160, 255, 255 });
            drawRect(ren, kx + 25, ky + 22, kw - 50, 52, { 14, 18, 28, 255 });
            drawText(ren, fSub, oskText.empty() ? "Введите текст..." : oskText + "|", kx + 40, ky + 34,
                     oskText.empty() ? SDL_Color{ 110, 125, 150, 255 } : SDL_Color{ 255, 255, 255, 255 });

            auto& grid = oskRus ? oskRu : oskEn;
            for (int r = 0; r < (int)grid.size(); ++r) {
                int cols = (int)grid[r].size(), gap = 8;
                int btnW = (kw - 50 - gap * (cols - 1)) / cols, btnH = 54;
                int by = ky + 95 + r * (btnH + 10);
                for (int c = 0; c < cols; ++c) {
                    int bx = kx + 25 + c * (btnW + gap);
                    bool active = (r == oskR && c == oskC);
                    drawRect(ren, bx, by, btnW, btnH, active ? SDL_Color{ 0, 128, 235, 255 } : SDL_Color{ 38, 48, 70, 255 });
                    if (active) drawBorder(ren, bx, by, btnW, btnH, 2, { 255, 255, 255, 255 });
                    drawTextCenter(ren, fSub, grid[r][c], bx + btnW / 2, by + 14, { 255, 255, 255, 255 });
                }
            }
        }

        SDL_RenderPresent(ren);
    }
    return 0;
}
