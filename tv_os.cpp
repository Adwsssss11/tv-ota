#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <string>
#include <vector>
#include <filesystem>
#include <fstream>
#include <ctime>
#include <cstdio>
#include <cstdlib>

namespace fs = std::filesystem;

struct AppTile {
    std::string title;
    std::string sub;
    std::string cmd;
    SDL_Color baseColor;
    float animScale;
};

struct MarketApp {
    std::string name;
    std::string desc;
    std::string pkg;
    std::string checkBin;
    std::string runArgs;
};

struct SettingItem {
    std::string title;
    std::string desc;
    std::string action;
};

struct FileEntry {
    std::string name;
    fs::path path;
    bool isDir;
};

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

void drawTextCentered(SDL_Renderer* r, TTF_Font* f, const std::string& t, int centerX, int y, SDL_Color c) {
    if (t.empty() || !f) return;
    SDL_Surface* s = TTF_RenderUTF8_Blended(f, t.c_str(), c);
    if (!s) return;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(r, s);
    SDL_Rect dst = { centerX - s->w / 2, y, s->w, s->h };
    SDL_RenderCopy(r, tex, nullptr, &dst);
    SDL_FreeSurface(s);
    SDL_DestroyTexture(tex);
}

std::string execCmd(const char* cmd) {
    char buffer[256];
    std::string result = "";
    FILE* pipe = popen(cmd, "r");
    if (!pipe) return "Неизвестно";
    while (fgets(buffer, sizeof(buffer), pipe) != nullptr) result += buffer;
    pclose(pipe);
    while (!result.empty() && (result.back() == '\n' || result.back() == '\r' || result.back() == ' ')) {
        result.pop_back();
    }
    return result.empty() ? "Неизвестно" : result;
}

std::string getTime() {
    std::time_t now = std::time(nullptr);
    char buf[16];
    std::strftime(buf, sizeof(buf), "%H:%M", std::localtime(&now));
    return std::string(buf);
}

std::string getVersion() {
    std::ifstream f("/opt/tv-os/version.txt");
    std::string v = "1.4";
    if (f.is_open()) std::getline(f, v);
    return v;
}

std::string getAvailUpdate() {
    if (!fs::exists("/opt/tv-os/.update_available")) return "";
    std::ifstream f("/opt/tv-os/.update_available");
    std::string v = "";
    if (f.is_open()) std::getline(f, v);
    return v;
}

bool isInstalled(const std::string& bin) {
    std::string cmd = "which " + bin + " >/dev/null 2>&1";
    return system(cmd.c_str()) == 0;
}

bool isInstalling(const std::string& pkg) {
    return fs::exists("/tmp/installing_" + pkg);
}

void installInBackground(const std::string& pkg) {
    if (isInstalling(pkg)) return;
    std::string lock = "/tmp/installing_" + pkg;
    std::string cmd = "(touch " + lock + " && DEBIAN_FRONTEND=noninteractive apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq " + pkg + " ; rm -f " + lock + ") >/dev/null 2>&1 &";
    system(cmd.c_str());
}

std::vector<FileEntry> scanDir(const fs::path& dir, const fs::path& root) {
    std::vector<FileEntry> res;
    if (dir != root && dir.has_parent_path()) res.push_back({ "..", dir.parent_path(), true });
    if (fs::exists(dir)) {
        for (const auto& e : fs::directory_iterator(dir)) {
            res.push_back({ e.path().filename().string(), e.path(), e.is_directory() });
        }
    }
    return res;
}

int main() {
    fs::path rootStorage = "/home/tvuser/storage";
    fs::create_directories(rootStorage / "Movies");
    fs::create_directories(rootStorage / "Music");
    fs::create_directories(rootStorage / "Downloads");
    fs::path currentDir = rootStorage;

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "2");
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER);
    TTF_Init();

    SDL_Window* win = SDL_CreateWindow("MyTV", 0, 0, 1280, 720, SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    const char* fontPath = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
    TTF_Font* fLogo = TTF_OpenFont(fontPath, 28);
    TTF_Font* fHead = TTF_OpenFont(fontPath, 22);
    TTF_Font* fCard = TTF_OpenFont(fontPath, 19);
    TTF_Font* fSub  = TTF_OpenFont(fontPath, 14);

    std::vector<AppTile> apps = {
        { "Маркет",      "Каталог приложений",   "MARKET", { 28, 48, 66, 255 }, 1.0f },
        { "Медиаплеер",  "VLC • Видео и ТВ",     "vlc --fullscreen &", { 32, 37, 46, 255 }, 0.0f },
        { "Браузер",     "Chromium • Веб на ТВ", "chromium --no-sandbox --start-fullscreen --window-position=0,0 &", { 32, 37, 46, 255 }, 0.0f },
        { "Файлы",       "Проводник и флешки",   "FILES", { 32, 37, 46, 255 }, 0.0f },
        { "Настройки",   "Сеть, система, ТВ",    "SETTINGS", { 32, 37, 46, 255 }, 0.0f },
        { "Питание",     "Выключить ТВ",         "poweroff", { 52, 32, 36, 255 }, 0.0f }
    };

    std::vector<MarketApp> market = {
        { "Kodi Media Center", "Медиацентр на весь экран", "kodi", "kodi", "--standalone" },
        { "SMPlayer",          "Лёгкий видеоплеер для ТВ", "smplayer", "smplayer", "-fullscreen" },
        { "VLC Media Player",  "Проигрыватель видео и IPTV", "vlc", "vlc", "--fullscreen" },
        { "Chromium",          "Полноэкранный браузер", "chromium", "chromium", "--no-sandbox --start-fullscreen" }
    };

    bool devMode = fs::exists("/opt/tv-os/.devmode");
    int devClicks = 0;

    auto buildSettings = [&]() {
        std::vector<SettingItem> s = {
            { "Сеть и Интернет", "Настройка Wi-Fi и проводного подключения", "WIFI" },
            { "Звук", "Переключить вывод аудио на HDMI", "HDMI_AUDIO" },
            { "Обновление ПО", "Проверка и установка обновлений системы", "OTA_MENU" },
            { "Об устройстве", "Характеристики оборудования и сведения о системе", "ABOUT_MENU" }
        };
        if (devMode) {
            s.push_back({ "Для разработчиков", "Отладка, терминал и системные параметры", "DEV_MENU" });
        }
        return s;
    };

    std::vector<SettingItem> devItems = {
        { "Терминал", "Открыть системную консоль (bash)", "TERM" },
        { "Перезапуск оболочки", "Принудительно перезагрузить интерфейс", "RESTART_UI" },
        { "Отключить режим разработчика", "Скрыть это меню из настроек", "DISABLE_DEV" }
    };

    auto buildHardwareInfo = [&]() {
        std::string cpu = execCmd("grep -m1 'model name' /proc/cpuinfo | cut -d':' -f2");
        std::string ram = execCmd("free -m | awk '/Mem:/ {print $3 \" МБ / \" $2 \" МБ\"}'");
        std::string disk = execCmd("df -h / | awk 'NR==2 {print $3 \" / \" $2 \" (свободно \" $4 \")\"}'");
        std::string kernel = execCmd("uname -r");
        std::string ip = execCmd("hostname -I | awk '{print $1}'");

        std::vector<std::pair<std::string, std::string>> info = {
            { "Модель устройства", "MyTV Smart Box (x86_64)" },
            { "Процессор", cpu },
            { "Оперативная память", ram },
            { "Внутренний накопитель", disk },
            { "Ядро ОС", "Linux " + kernel },
            { "IP-адрес", ip },
            { "Версия сборки", getVersion() }
        };
        return info;
    };

    std::vector<SettingItem> settingsList = buildSettings();
    std::vector<std::pair<std::string, std::string>> hwInfo = buildHardwareInfo();

    // 0: Главная, 1: Файлы, 2: Настройки, 3: Маркет, 4: Об устройстве, 5: Обновление ПО, 6: Для разработчиков
    int screen = 0;
    int sel = 0, fileIdx = 0, setIdx = 0, mktIdx = 0, hwIdx = 0, devIdx = 0;
    float listCursorY = 0.0f;
    std::vector<FileEntry> files = scanDir(currentDir, rootStorage);
    std::string statusNote = "";
    Uint32 toastTimer = 0;
    std::string toastMsg = "";

    auto showToast = [&](const std::string& msg) {
        toastMsg = msg;
        toastTimer = SDL_GetTicks() + 2500;
    };

    int otaStep = 0;
    std::string foundUpdateVer = "";
    SDL_Color cBg      = { 12, 14, 18, 255 };
    SDL_Color cCard    = { 24, 28, 35, 255 };
    SDL_Color cFocus   = { 240, 243, 248, 255 };
    SDL_Color cText    = { 238, 240, 245, 255 };
    SDL_Color cTextInv = { 16, 18, 22, 255 };
    SDL_Color cMuted   = { 128, 136, 152, 255 };
    SDL_Color cAccent  = { 56, 152, 236, 255 };
    SDL_Color cGreen   = { 46, 184, 114, 255 };
    SDL_Color cAmber   = { 235, 168, 52, 255 };

    bool running = true;
    SDL_Event e;

    while (running) {
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = false;
            if (e.type == SDL_KEYDOWN) {
                SDL_Keycode k = e.key.keysym.sym;

                bool isLeft  = (k == SDLK_LEFT);
                bool isRight = (k == SDLK_RIGHT);
                bool isUp    = (k == SDLK_UP || k == SDLK_PAGEUP);
                bool isDown  = (k == SDLK_DOWN || k == SDLK_PAGEDOWN);
                bool isOk    = (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SELECT || k == SDLK_SPACE);
                bool isBack  = (k == SDLK_ESCAPE || k == SDLK_BACKSPACE || k == SDLK_AC_BACK);
                bool isHome  = (k == SDLK_HOME || k == SDLK_AC_HOME);

                if (k == SDLK_VOLUMEUP)   { system("pactl set-sink-volume @DEFAULT_SINK@ +5%"); continue; }
                if (k == SDLK_VOLUMEDOWN) { system("pactl set-sink-volume @DEFAULT_SINK@ -5%"); continue; }
                if (k == SDLK_MUTE)       { system("pactl set-sink-mute @DEFAULT_SINK@ toggle"); continue; }
                if (k == SDLK_POWER)      { system("poweroff"); continue; }
                if (isHome)               { screen = 0; statusNote = ""; continue; }

                if (screen == 0) {
                    if (isRight && sel < (int)apps.size() - 1) sel++;
                    if (isLeft && sel > 0) sel--;
                    if (isOk) {
                        statusNote = "";
                        if (apps[sel].cmd == "MARKET") {
                            mktIdx = 0; listCursorY = 0.0f; screen = 3;
                        } else if (apps[sel].cmd == "FILES") {
                            currentDir = rootStorage;
                            files = scanDir(currentDir, rootStorage);
                            fileIdx = 0; listCursorY = 0.0f; screen = 1;
                        } else if (apps[sel].cmd == "SETTINGS") {
                            settingsList = buildSettings();
                            setIdx = 0; listCursorY = 0.0f; screen = 2;
                        } else {
                            system(apps[sel].cmd.c_str());
                        }
                    }
                }
                else if (screen == 1) {
                    if (isDown && fileIdx < (int)files.size() - 1) fileIdx++;
                    if (isUp && fileIdx > 0) fileIdx--;
                    if (isBack) {
                        if (currentDir != rootStorage) {
                            currentDir = currentDir.parent_path();
                            files = scanDir(currentDir, rootStorage);
                            fileIdx = 0; listCursorY = 0.0f;
                        } else screen = 0;
                    }
                    if (isOk && !files.empty()) {
                        if (files[fileIdx].isDir) {
                            currentDir = files[fileIdx].path;
                            files = scanDir(currentDir, rootStorage);
                            fileIdx = 0; listCursorY = 0.0f;
                        } else {
                            std::string cmd = "xdg-open \"" + files[fileIdx].path.string() + "\" &";
                            system(cmd.c_str());
                        }
                    }
                }
                else if (screen == 2) {
                    if (isDown && setIdx < (int)settingsList.size() - 1) setIdx++;
                    if (isUp && setIdx > 0) setIdx--;
                    if (isBack) { statusNote = ""; screen = 0; }
                    if (isOk) {
                        std::string act = settingsList[setIdx].action;
                        if (act == "WIFI") system("xterm -fullscreen -e nmtui");
                        else if (act == "HDMI_AUDIO") {
                            system("pactl set-card-profile 0 output:hdmi-stereo 2>/dev/null || true");
                            showToast("Аудиовыход переключён на HDMI");
                        } else if (act == "OTA_MENU") {
                            otaStep = 0;
                            foundUpdateVer = "";
                            screen = 5;
                        } else if (act == "ABOUT_MENU") {
                            hwInfo = buildHardwareInfo();
                            hwIdx = 0; listCursorY = 0.0f; devClicks = 0; screen = 4;
                        } else if (act == "DEV_MENU") {
                            devIdx = 0; listCursorY = 0.0f; screen = 6;
                        }
                    }
                }
                else if (screen == 3) {
                    if (isDown && mktIdx < (int)market.size() - 1) mktIdx++;
                    if (isUp && mktIdx > 0) mktIdx--;
                    if (isBack) { statusNote = ""; screen = 0; }
                    if (isOk) {
                        if (isInstalled(market[mktIdx].checkBin)) {
                            std::string runCmd = market[mktIdx].checkBin + " " + market[mktIdx].runArgs + " &";
                            system(runCmd.c_str());
                        } else if (!isInstalling(market[mktIdx].pkg)) {
                            installInBackground(market[mktIdx].pkg);
                        }
                    }
                }
                else if (screen == 4) {
                    if (isDown && hwIdx < (int)hwInfo.size() - 1) hwIdx++;
                    if (isUp && hwIdx > 0) hwIdx--;
                    if (isBack) {
                        settingsList = buildSettings();
                        listCursorY = setIdx * 72.0f;
                        screen = 2;
                    }
                    if (isOk && hwIdx == (int)hwInfo.size() - 1) {
                        if (!devMode) {
                            devClicks++;
                            if (devClicks >= 5) {
                                devMode = true;
                                system("touch /opt/tv-os/.devmode");
                                showToast("Вы стали разработчиком!");
                            }
                        } else {
                            showToast("Вы уже разработчик");
                        }
                    }
                }
                else if (screen == 5) {
                    if (isBack) {
                        if (otaStep == 4) running = false;
                        else {
                            listCursorY = setIdx * 72.0f;
                            screen = 2;
                        }
                    }
                    if (isOk) {
                        if (otaStep == 2) otaStep = 3;
                        else if (otaStep == 4) running = false;
                        else if (otaStep == 1) otaStep = 0;
                    }
                }
                else if (screen == 6) {
                    if (isDown && devIdx < (int)devItems.size() - 1) devIdx++;
                    if (isUp && devIdx > 0) devIdx--;
                    if (isBack) {
                        settingsList = buildSettings();
                        listCursorY = setIdx * 72.0f;
                        screen = 2;
                    }
                    if (isOk) {
                        std::string act = devItems[devIdx].action;
                        if (act == "TERM") system("xterm -fullscreen");
                        else if (act == "RESTART_UI") running = false;
                        else if (act == "DISABLE_DEV") {
                            devMode = false;
                            system("rm -f /opt/tv-os/.devmode");
                            settingsList = buildSettings();
                            setIdx = 0;
                            listCursorY = 0.0f;
                            showToast("Режим разработчика отключён");
                            screen = 2;
                        }
                    }
                }
            }
        }

        for (int i = 0; i < (int)apps.size(); i++) {
            float target = (i == sel) ? 1.0f : 0.0f;
            apps[i].animScale += (target - apps[i].animScale) * 0.22f;
        }
        int activeRow = (screen == 1) ? fileIdx : ((screen == 2) ? setIdx : ((screen == 3) ? mktIdx : ((screen == 4) ? hwIdx : devIdx)));
        int rowStep = (screen == 1 || screen == 4) ? 56 : 72;
        listCursorY += (activeRow * (float)rowStep - listCursorY) * 0.25f;

        int W, H;
        SDL_GetRendererOutputSize(ren, &W, &H);
        int marginX = W / 18;

        SDL_SetRenderDrawColor(ren, cBg.r, cBg.g, cBg.b, 255);
        SDL_RenderClear(ren);

        drawText(ren, fLogo, "MyTV", marginX, 44, cText);
        drawText(ren, fHead, getTime(), W - marginX - 68, 48, cMuted);

        std::string availUpd = getAvailUpdate();
        if (!availUpd.empty()) {
            std::string badge = "Доступно обновление " + availUpd;
            SDL_Rect notifBox = { W - marginX - 340, 42, 245, 34 };
            SDL_SetRenderDrawColor(ren, 34, 48, 68, 255);
            SDL_RenderFillRect(ren, &notifBox);
            drawText(ren, fSub, badge, notifBox.x + 14, notifBox.y + 8, cAccent);
        }

        if (screen == 0) {
            drawText(ren, fSub, "ПРИЛОЖЕНИЯ", marginX, 132, cMuted);
            int gap = 18;
            int cardW = (W - marginX * 2 - 5 * gap) / 6;
            int cardH = (int)(cardW * 0.95f);
            int baseY = 172;

            for (int i = 0; i < (int)apps.size(); i++) {
                float s = apps[i].animScale;
                int expand = (int)(s * 9.0f);
                int x = marginX + i * (cardW + gap) - expand;
                int y = baseY - expand;
                int w = cardW + expand * 2;
                int h = cardH + expand * 2;

                Uint8 r = (Uint8)(apps[i].baseColor.r + (cFocus.r - apps[i].baseColor.r) * s);
                Uint8 g = (Uint8)(apps[i].baseColor.g + (cFocus.g - apps[i].baseColor.g) * s);
                Uint8 b = (Uint8)(apps[i].baseColor.b + (cFocus.b - apps[i].baseColor.b) * s);

                SDL_Rect rect = { x, y, w, h };
                SDL_SetRenderDrawColor(ren, r, g, b, 255);
                SDL_RenderFillRect(ren, &rect);

                if (s > 0.1f) {
                    SDL_Rect bar = { x, y, w, 4 };
                    SDL_SetRenderDrawColor(ren, cAccent.r, cAccent.g, cAccent.b, 255);
                    SDL_RenderFillRect(ren, &bar);
                }

                bool isBright = (s > 0.5f);
                drawText(ren, fCard, apps[i].title, x + 16, y + h - 62, isBright ? cTextInv : cText);
                drawText(ren, fSub, apps[i].sub, x + 16, y + h - 34, isBright ? cTextInv : cMuted);
            }
            drawText(ren, fSub, "Пульт: Стрелки • OK • Назад • Домой", marginX, H - 48, cMuted);
        }
        else if (screen == 1) {
            drawText(ren, fHead, "Файловый менеджер", marginX, 118, cText);
            drawText(ren, fSub, currentDir.string(), marginX, 150, cMuted);

            int listY = 192, rowH = 48;
            if (!files.empty()) {
                SDL_Rect cursor = { marginX, listY + (int)listCursorY, W - marginX * 2, rowH };
                SDL_SetRenderDrawColor(ren, cFocus.r, cFocus.g, cFocus.b, 255);
                SDL_RenderFillRect(ren, &cursor);
            }
            for (int i = 0; i < (int)files.size() && i < 8; i++) {
                bool focused = (i == fileIdx);
                SDL_Rect row = { marginX, listY + i * 56, W - marginX * 2, rowH };
                if (!focused) {
                    SDL_SetRenderDrawColor(ren, cCard.r, cCard.g, cCard.b, 255);
                    SDL_RenderFillRect(ren, &row);
                }
                std::string label = (files[i].isDir ? "[Папка]  " : "") + files[i].name;
                drawText(ren, fCard, label, row.x + 22, row.y + 12, focused ? cTextInv : cText);
            }
            drawText(ren, fSub, "OK — открыть • Назад — выход", marginX, H - 48, cMuted);
        }
        else if (screen == 2) {
            drawText(ren, fHead, "Настройки", marginX, 118, cText);
            drawText(ren, fSub, "Параметры системы и телевизора", marginX, 150, cMuted);

            int listY = 192, rowH = 62;
            SDL_Rect cursor = { marginX, listY + (int)listCursorY, W - marginX * 2, rowH };
            SDL_SetRenderDrawColor(ren, cFocus.r, cFocus.g, cFocus.b, 255);
            SDL_RenderFillRect(ren, &cursor);

            for (int i = 0; i < (int)settingsList.size(); i++) {
                bool focused = (i == setIdx);
                SDL_Rect row = { marginX, listY + i * 72, W - marginX * 2, rowH };
                if (!focused) {
                    SDL_SetRenderDrawColor(ren, cCard.r, cCard.g, cCard.b, 255);
                    SDL_RenderFillRect(ren, &row);
                }
                drawText(ren, fCard, settingsList[i].title, row.x + 22, row.y + 10, focused ? cTextInv : cText);
                drawText(ren, fSub, settingsList[i].desc, row.x + 22, row.y + 36, focused ? cTextInv : cMuted);
            }
            drawText(ren, fSub, "OK — выбрать • Назад — выход", marginX, H - 48, cMuted);
        }
        else if (screen == 3) {
            drawText(ren, fHead, "Маркет приложений", marginX, 118, cText);
            drawText(ren, fSub, "Установка программ для телевизора в один клик", marginX, 150, cMuted);

            int listY = 192, rowH = 62;
            SDL_Rect cursor = { marginX, listY + (int)listCursorY, W - marginX * 2, rowH };
            SDL_SetRenderDrawColor(ren, cFocus.r, cFocus.g, cFocus.b, 255);
            SDL_RenderFillRect(ren, &cursor);

            for (int i = 0; i < (int)market.size(); i++) {
                bool focused = (i == mktIdx);
                bool inst = isInstalled(market[i].checkBin);
                bool installing = isInstalling(market[i].pkg);

                SDL_Rect row = { marginX, listY + i * 72, W - marginX * 2, rowH };
                if (!focused) {
                    SDL_SetRenderDrawColor(ren, cCard.r, cCard.g, cCard.b, 255);
                    SDL_RenderFillRect(ren, &row);
                }
                drawText(ren, fCard, market[i].name, row.x + 22, row.y + 10, focused ? cTextInv : cText);
                drawText(ren, fSub, market[i].desc, row.x + 22, row.y + 36, focused ? cTextInv : cMuted);

                std::string badge = installing ? "Установка..." : (inst ? "Открыть" : "Установить");
                SDL_Color badgeCol = focused ? cTextInv : (installing ? cAmber : (inst ? cGreen : cAccent));
                drawText(ren, fSub, badge, row.x + row.w - 140, row.y + 22, badgeCol);
            }
            drawText(ren, fSub, "OK — установить / открыть • Назад — выход", marginX, H - 48, cMuted);
        }
        else if (screen == 4) {
            drawText(ren, fHead, "Об устройстве", marginX, 118, cText);
            drawText(ren, fSub, "Сведения об оборудовании и системе", marginX, 150, cMuted);

            int listY = 192, rowH = 48;
            SDL_Rect cursor = { marginX, listY + (int)listCursorY, W - marginX * 2, rowH };
            SDL_SetRenderDrawColor(ren, cFocus.r, cFocus.g, cFocus.b, 255);
            SDL_RenderFillRect(ren, &cursor);

            for (int i = 0; i < (int)hwInfo.size(); i++) {
                bool focused = (i == hwIdx);
                SDL_Rect row = { marginX, listY + i * 56, W - marginX * 2, rowH };
                if (!focused) {
                    SDL_SetRenderDrawColor(ren, cCard.r, cCard.g, cCard.b, 255);
                    SDL_RenderFillRect(ren, &row);
                }
                drawText(ren, fCard, hwInfo[i].first, row.x + 22, row.y + 12, focused ? cTextInv : cText);
                drawText(ren, fSub, hwInfo[i].second, row.x + row.w / 2, row.y + 15, focused ? cTextInv : cMuted);
            }
            drawText(ren, fSub, "Назад — выход", marginX, H - 48, cMuted);
        }
        else if (screen == 5) {
            drawText(ren, fHead, "Обновление ПО", marginX, 118, cText);

            int boxW = 460, boxH = 175;
            SDL_Rect modal = { (W - boxW) / 2, (H - boxH) / 2, boxW, boxH };
            SDL_SetRenderDrawColor(ren, cCard.r, cCard.g, cCard.b, 255);
            SDL_RenderFillRect(ren, &modal);

            SDL_Rect topAccent = { modal.x, modal.y, boxW, 3 };
            SDL_SetRenderDrawColor(ren, cAccent.r, cAccent.g, cAccent.b, 255);
            SDL_RenderFillRect(ren, &topAccent);

            if (otaStep == 0) {
                drawTextCentered(ren, fCard, "Проверка обновлений...", W / 2, modal.y + 68, cText);
                drawTextCentered(ren, fSub, "Текущая версия: " + getVersion(), W / 2, H - 56, cMuted);
                SDL_RenderPresent(ren);

                system("/opt/tv-os/ota_check.sh");
                foundUpdateVer = getAvailUpdate();
                otaStep = foundUpdateVer.empty() ? 1 : 2;
                continue;
            }
            else if (otaStep == 1) {
                drawTextCentered(ren, fCard, "Установлена последняя версия", W / 2, modal.y + 68, cText);
            }
            else if (otaStep == 2) {
                drawTextCentered(ren, fCard, "Доступна версия " + foundUpdateVer, W / 2, modal.y + 38, cText);
                SDL_Rect btn = { modal.x + (boxW - 210) / 2, modal.y + 92, 210, 44 };
                SDL_SetRenderDrawColor(ren, cFocus.r, cFocus.g, cFocus.b, 255);
                SDL_RenderFillRect(ren, &btn);
                drawTextCentered(ren, fCard, "Установить", W / 2, btn.y + 10, cTextInv);
            }
            else if (otaStep == 3) {
                drawTextCentered(ren, fCard, "Загрузка обновления...", W / 2, modal.y + 68, cAccent);
                drawTextCentered(ren, fSub, "Текущая версия: " + getVersion(), W / 2, H - 56, cMuted);
                SDL_RenderPresent(ren);

                system("/opt/tv-os/ota_update.sh");
                otaStep = 4;
                continue;
            }
            else if (otaStep == 4) {
                drawTextCentered(ren, fCard, "Обновление готово к запуску", W / 2, modal.y + 38, cGreen);
                SDL_Rect btn = { modal.x + (boxW - 230) / 2, modal.y + 92, 230, 44 };
                SDL_SetRenderDrawColor(ren, cFocus.r, cFocus.g, cFocus.b, 255);
                SDL_RenderFillRect(ren, &btn);
                drawTextCentered(ren, fCard, "Перезапустить", W / 2, btn.y + 10, cTextInv);
            }

            drawTextCentered(ren, fSub, "Текущая версия: " + getVersion(), W / 2, H - 56, cMuted);
        }
        else if (screen == 6) {
            drawText(ren, fHead, "Для разработчиков", marginX, 118, cText);
            drawText(ren, fSub, "Системные инструменты и отладка", marginX, 150, cAccent);

            int listY = 192, rowH = 62;
            SDL_Rect cursor = { marginX, listY + (int)listCursorY, W - marginX * 2, rowH };
            SDL_SetRenderDrawColor(ren, cFocus.r, cFocus.g, cFocus.b, 255);
            SDL_RenderFillRect(ren, &cursor);

            for (int i = 0; i < (int)devItems.size(); i++) {
                bool focused = (i == devIdx);
                SDL_Rect row = { marginX, listY + i * 72, W - marginX * 2, rowH };
                if (!focused) {
                    SDL_SetRenderDrawColor(ren, cCard.r, cCard.g, cCard.b, 255);
                    SDL_RenderFillRect(ren, &row);
                }
                drawText(ren, fCard, devItems[i].title, row.x + 22, row.y + 10, focused ? cTextInv : cText);
                drawText(ren, fSub, devItems[i].desc, row.x + 22, row.y + 36, focused ? cTextInv : cMuted);
            }
            drawText(ren, fSub, "OK — выбрать • Назад — выход", marginX, H - 48, cMuted);
        }

        // Всплывающее Toast-уведомление внизу экрана (как в Android TV)
        if (!toastMsg.empty() && SDL_GetTicks() < toastTimer) {
            int tw = 340, th = 42;
            SDL_Rect tbox = { (W - tw) / 2, H - 95, tw, th };
            SDL_SetRenderDrawColor(ren, 34, 42, 54, 245);
            SDL_RenderFillRect(ren, &tbox);
            drawTextCentered(ren, fSub, toastMsg, W / 2, tbox.y + 12, cText);
        }

        SDL_RenderPresent(ren);
    }

    TTF_CloseFont(fLogo);
    TTF_CloseFont(fHead);
    TTF_CloseFont(fCard);
    TTF_CloseFont(fSub);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    TTF_Quit();
    SDL_Quit();
    return 0;
}
