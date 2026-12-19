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
    std::string installCmd;
};

struct WifiNet {
    bool active;
    std::string ssid;
    std::string signal;
    std::string sec;
};

struct BtDev {
    std::string mac;
    std::string name;
    bool connected;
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
std::vector<WifiNet> scanWifi() {
    std::vector<WifiNet> list;
    std::string out = runCmd("nmcli -t -f ACTIVE,SSID,SIGNAL,SECURITY dev wifi list --rescan yes 2>/dev/null");
    std::istringstream ss(out);
    std::string line;
    while (std::getline(ss, line)) {
        if (line.empty()) continue;
        std::vector<std::string> parts;
        std::stringstream ls(line);
        std::string item;
        while (std::getline(ls, item, ':')) parts.push_back(item);
        if (parts.size() >= 3 && !parts[1].empty()) {
            list.push_back({ parts[0] == "yes", parts[1], parts[2] + "%", parts.size() >= 4 ? parts[3] : "OPEN" });
        }
    }
    return list;
}

std::vector<BtDev> scanBluetooth() {
    std::vector<BtDev> list;
    if (!fs::exists("/sys/class/bluetooth") || fs::is_empty("/sys/class/bluetooth")) {
        return list;
    }
    int r = system("timeout 2 bluetoothctl power on >/dev/null 2>&1 || true"); (void)r;
    std::string out = runCmd("timeout 2 bluetoothctl devices 2>/dev/null");
    std::istringstream ss(out);
    std::string line;
    while (std::getline(ss, line)) {
        if (line.rfind("Device ", 0) == 0 && line.size() > 25) {
            std::string mac = line.substr(7, 17);
            std::string name = line.substr(25);
            bool conn = !runCmd("timeout 1 bluetoothctl info " + mac + " 2>/dev/null | grep 'Connected: yes'").empty();
            list.push_back({ mac, name, conn });
        }
    }
    return list;
}


void mountAllUsb() {
    int r = system("mkdir -p /media && for dev in /dev/sd[b-z][1-9]* /dev/nvme[1-9]n1p*; do [ -b \"$dev\" ] && mnt=\"/media/usb_$(basename $dev)\" && mkdir -p \"$mnt\" && mountpoint -q \"$mnt\" || mount \"$dev\" \"$mnt\" 2>/dev/null || true; done");
    (void)r;
}

void startMarketInstall(int idx, const MarketItem& item) {
    if (fs::exists("/tmp/market_busy")) return;
    std::string script =
        "touch /tmp/market_busy && echo " + std::to_string(idx) + " > /tmp/market_idx && echo 10 > /tmp/app_progress && "
        "(sed -i 's/bookworm main$/bookworm main contrib non-free non-free-firmware/g' /etc/apt/sources.list 2>/dev/null || true; "
        "DEBIAN_FRONTEND=noninteractive apt-get update -qq && echo 35 > /tmp/app_progress && "
        + item.installCmd + " && echo 100 > /tmp/app_progress; "
        "rm -f /tmp/market_busy /tmp/market_idx) >/tmp/market_install.log 2>&1 &";
    int r = system(script.c_str()); (void)r;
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

std::string getCpuTemp() {
    std::string t = runCmd("cat /sys/class/thermal/thermal_zone0/temp 2>/dev/null");
    if (t.empty()) return "N/A";
    int val = std::atoi(t.c_str());
    if (val > 1000) val /= 1000;
    return std::to_string(val) + " C";
}
int main() {
    int q = system("rmmod pcspkr 2>/dev/null || true; plymouth quit 2>/dev/null || true"); (void)q;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "2");
    SDL_Init(SDL_INIT_VIDEO);
    TTF_Init();

    SDL_Window* win = SDL_CreateWindow("MyTV OS 2.0", 0, 0, 1280, 720, SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);

    TTF_Font* fTitle = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 32);
    TTF_Font* fSub   = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 20);
    TTF_Font* fSmall = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 16);
    TTF_Font* fMono  = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", 16);

    std::vector<AppItem> apps = {
        { "Браузер", "Chromium в ТВ-режиме для пульта", "chromium --no-sandbox --kiosk --force-device-scale-factor=1.5 --enable-spatial-navigation --user-agent=\"Mozilla/5.0 (X11; Linux x86_64; SmartTV) AppleWebKit/537.36 Chrome/120.0.0.0 Safari/537.36\" https://google.com &", { 28, 92, 168, 255 }, 1.0f },
        { "Поиск Google", "Быстрый ввод с экранной клавиатуры", "OPEN_OSK", { 0, 122, 204, 255 }, 0.0f },
        { "Медиаплеер", "Фильмы, музыка и IPTV (VLC)", "vlc --fullscreen &", { 196, 86, 24, 255 }, 0.0f },
        { "Проводник", "Флешки, файлы, запуск .exe и .apk", "OPEN_FILES", { 34, 139, 87, 255 }, 0.0f },
        { "Маркет", "Установка программ и сред запуска", "OPEN_MARKET", { 112, 62, 178, 255 }, 0.0f },
        { "Настройки", "Wi-Fi, Bluetooth, система, OTA и терминал", "OPEN_SETTINGS", { 65, 75, 92, 255 }, 0.0f }
    };

    std::vector<MarketItem> market = {
        { "Поддержка Windows (.exe)", "Среда Wine с автонастройкой", "wine", "dpkg --add-architecture i386 && apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq wine wine64 && echo 85 > /tmp/app_progress && wineboot --init" },
        { "Поддержка Android (.apk)", "Контейнер Waydroid для ТВ-приложений", "waydroid", "DEBIAN_FRONTEND=noninteractive apt-get install -y -qq ca-certificates curl && curl -fsSL https://waydro.id | bash && echo 70 > /tmp/app_progress && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq waydroid && echo 90 > /tmp/app_progress && waydroid init -f" },
        { "Kodi Media Center", "Домашний кинотеатр, плагины и IPTV", "kodi", "DEBIAN_FRONTEND=noninteractive apt-get install -y -qq kodi" },
        { "SMPlayer", "Лёгкий и быстрый видеоплеер", "smplayer", "DEBIAN_FRONTEND=noninteractive apt-get install -y -qq smplayer" },
        { "Служба ADB (USB-отладка)", "Подключение по ADB для разработчиков", "adb", "DEBIAN_FRONTEND=noninteractive apt-get install -y -qq adb && adb start-server" }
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

    // Экраны: 0-Главная, 1-Маркет, 2-Настройки, 3-Проводник, 4-Wi-Fi, 5-Bluetooth, 6-Монитор, 7-О системе, 8-Меню разработчика, 9-Терминал
    int screen = 0, appIdx = 0, subIdx = 0;
    float camX = 0.0f;

    bool oskOpen = false, oskRus = false;
    int oskR = 1, oskC = 0, oskPurpose = 0;
    std::string oskText, selectedSsid, toastMsg;
    Uint32 toastUntil = 0;

    auto showToast = [&](const std::string& msg) {
        toastMsg = msg;
        toastUntil = SDL_GetTicks() + 3000;
    };

    std::vector<WifiNet> wifiList;
    std::vector<BtDev> btList;
    std::string curDir = "/home/tvuser/storage";
    std::vector<std::string> dirEntries;

    auto refreshDir = [&]() {
        mountAllUsb();
        dirEntries.clear();
        if (curDir != "/") dirEntries.push_back(".. (Назад)");
        if (curDir == "/home/tvuser/storage" && fs::exists("/media")) {
            dirEntries.push_back("[USB-накопители (/media)]");
        }
        if (fs::exists(curDir)) {
            for (const auto& entry : fs::directory_iterator(curDir)) {
                dirEntries.push_back(entry.path().filename().string());
            }
        }
        subIdx = 0;
    };

    std::vector<std::string> termLines = {
        "MyTV OS 2.0 • Встроенный системный терминал",
        "Нажмите подтверждение для ввода команды с экранной клавиатуры"
    };
    bool running = true;
    SDL_Event e;
    Uint32 lastTick = SDL_GetTicks();
    int aboutClicks = 0;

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
                        } else oskOpen = false;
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
                            } else if (oskPurpose == 1 && !selectedSsid.empty()) {
                                showToast("Подключение к " + selectedSsid + "...");
                                std::string cmd = "(nmcli dev wifi connect \"" + selectedSsid + "\" password \"" + oskText + "\" >/dev/null 2>&1) &";
                                int r = system(cmd.c_str()); (void)r;
                            } else if (oskPurpose == 2 && !oskText.empty()) {
                                if (oskText == "clear") {
                                    termLines.clear();
                                } else {
                                    termLines.push_back("tvuser@mytv:~$ " + oskText);
                                    std::string out = runCmd(oskText + " 2>&1");
                                    std::istringstream ss(out);
                                    std::string ln;
                                    while (std::getline(ss, ln)) termLines.push_back(ln);
                                    if (termLines.size() > 14) termLines.erase(termLines.begin(), termLines.begin() + (termLines.size() - 14));
                                }
                            }
                            oskText.clear();
                        } else oskText += key;
                    }
                    continue;
                }
                if (screen == 0) {
                    if (k == SDLK_LEFT && appIdx > 0) appIdx--;
                    if (k == SDLK_RIGHT && appIdx < (int)apps.size() - 1) appIdx++;
                    if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
                        std::string c = apps[appIdx].cmd;
                        if (c == "OPEN_OSK") { oskOpen = true; oskPurpose = 0; oskText.clear(); oskR = 1; oskC = 0; }
                        else if (c == "OPEN_MARKET") { screen = 1; subIdx = 0; }
                        else if (c == "OPEN_SETTINGS") { screen = 2; subIdx = 0; }
                        else if (c == "OPEN_FILES") { screen = 3; refreshDir(); }
                        else { int r = system(c.c_str()); (void)r; }
                    }
                } else {
                    if (k == SDLK_ESCAPE || k == SDLK_BACKSPACE) {
                        if (screen >= 4 && screen <= 8) { screen = 2; subIdx = 0; }
                        else if (screen == 9) { screen = 8; subIdx = 0; }
                        else { screen = 0; }
                    } else if (screen == 1) {
                        if (k == SDLK_UP && subIdx > 0) subIdx--;
                        if (k == SDLK_DOWN && subIdx < (int)market.size() - 1) subIdx++;
                        if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && !hasBinary(market[subIdx].checkBin)) {
                            if (fs::exists("/tmp/market_busy")) showToast("Дождитесь окончания текущей установки");
                            else {
                                startMarketInstall(subIdx, market[subIdx]);
                                showToast("Запущена установка: " + market[subIdx].title);
                            }
                        }
                    } else if (screen == 2) {
                        bool devOn = fs::exists("/opt/tv-os/.devmode");
                        int maxOpt = devOn ? 9 : 8;
                        if (k == SDLK_UP && subIdx > 0) subIdx--;
                        if (k == SDLK_DOWN && subIdx < maxOpt) subIdx++;
                        if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
                            if (subIdx == 0) { screen = 4; subIdx = 0; wifiList = scanWifi(); }
                            else if (subIdx == 1) {
                                if (!fs::exists("/sys/class/bluetooth") || fs::is_empty("/sys/class/bluetooth")) {
                                    showToast("Bluetooth-адаптер не обнаружен на этом устройстве");
                                } else {
                                    screen = 5; subIdx = 0; btList = scanBluetooth();
                                }
                            } else if (subIdx == 2) {
                                if (fs::exists("/opt/tv-os/.nightlight")) { int r = system("rm -f /opt/tv-os/.nightlight"); (void)r; showToast("Ночной свет выключен"); }
                                else { int r = system("touch /opt/tv-os/.nightlight"); (void)r; showToast("Ночной свет включён"); }
                            } else if (subIdx == 3) {
                                int r = system("pactl set-card-profile 0 output:hdmi-stereo 2>/dev/null || true"); (void)r;
                                showToast("Звук переключён на выход HDMI");
                            } else if (subIdx == 4) {
                                int r = system("sync && echo 3 > /proc/sys/vm/drop_caches 2>/dev/null || true"); (void)r;
                                showToast("Оперативная память очищена");
                            } else if (subIdx == 5) { screen = 6; }
                            else if (subIdx == 6) {
                                int r = system("/opt/tv-os/ota_update.sh"); (void)r;
                                showToast("Запущено обновление системы OTA");
                            } else if (subIdx == 7) { screen = 7; aboutClicks = 0; }
                            else if (subIdx == 8 && devOn) { screen = 8; subIdx = 0; }
                            else if (subIdx == maxOpt) { int r = system("poweroff"); (void)r; }
                        }
                    } else if (screen == 3) {
                        if (k == SDLK_UP && subIdx > 0) subIdx--;
                        if (k == SDLK_DOWN && subIdx < (int)dirEntries.size() - 1) subIdx++;
                        if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && !dirEntries.empty()) {
                            std::string sel = dirEntries[subIdx];
                            if (sel == ".. (Назад)") { curDir = fs::path(curDir).parent_path().string(); if (curDir.empty()) curDir = "/"; refreshDir(); }
                            else if (sel == "[USB-накопители (/media)]") { curDir = "/media"; refreshDir(); }
                            else {
                                fs::path p = fs::path(curDir) / sel;
                                if (fs::is_directory(p)) { curDir = p.string(); refreshDir(); }
                                else {
                                    std::string ext = p.extension().string();
                                    if (ext == ".exe") {
                                        if (!hasBinary("wine")) showToast("Сначала установите Wine в Маркете");
                                        else { int r = system(("wine \"" + p.string() + "\" &").c_str()); (void)r; showToast("Запуск Windows-приложения..."); }
                                    } else if (ext == ".apk") {
                                        if (!hasBinary("waydroid")) showToast("Сначала установите Waydroid в Маркете");
                                        else { int r = system(("(waydroid app install \"" + p.string() + "\" && waydroid show-full-ui) &").c_str()); (void)r; showToast("Установка и запуск Android APK..."); }
                                    } else { int r = system(("xdg-open \"" + p.string() + "\" &").c_str()); (void)r; }
                                }
                            }
                        }
                    } else if (screen == 4) {
                        if (k == SDLK_UP && subIdx > 0) subIdx--;
                        if (k == SDLK_DOWN && subIdx < (int)wifiList.size() - 1) subIdx++;
                        if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && !wifiList.empty()) {
                            selectedSsid = wifiList[subIdx].ssid;
                            oskOpen = true; oskPurpose = 1; oskText.clear(); oskR = 1; oskC = 0;
                        }
                    } else if (screen == 5) {
                        if (k == SDLK_UP && subIdx > 0) subIdx--;
                        if (k == SDLK_DOWN && subIdx < (int)btList.size() - 1) subIdx++;
                        if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && !btList.empty()) {
                            std::string mac = btList[subIdx].mac;
                            if (btList[subIdx].connected) { int r = system(("bluetoothctl disconnect " + mac + " >/dev/null 2>&1 &").c_str()); (void)r; showToast("Устройство отключено"); }
                            else { int r = system(("(bluetoothctl pair " + mac + " && bluetoothctl trust " + mac + " && bluetoothctl connect " + mac + ") >/dev/null 2>&1 &").c_str()); (void)r; showToast("Подключение Bluetooth..."); }
                        }
                    } else if (screen == 7 && (k == SDLK_RETURN || k == SDLK_KP_ENTER)) {
                        aboutClicks++;
                        if (aboutClicks >= 5) { int r = system("touch /opt/tv-os/.devmode"); (void)r; showToast("Режим разработчика активирован!"); }
                    } else if (screen == 8) {
                        if (k == SDLK_UP && subIdx > 0) subIdx--;
                        if (k == SDLK_DOWN && subIdx < 3) subIdx++;
                        if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
                            if (subIdx == 0) screen = 9;
                            else if (subIdx == 1) {
                                if (fs::exists("/opt/tv-os/.adb_debug")) { int r = system("rm -f /opt/tv-os/.adb_debug && adb kill-server 2>/dev/null || true"); (void)r; showToast("Отладка USB (ADB) отключена"); }
                                else { int r = system("touch /opt/tv-os/.adb_debug && adb start-server 2>/dev/null || true"); (void)r; showToast("Отладка USB (ADB) включена"); }
                            } else if (subIdx == 2) { running = false; }
                            else if (subIdx == 3) { int r = system("rm -f /opt/tv-os/.devmode"); (void)r; screen = 2; subIdx = 0; showToast("Режим разработчика отключён"); }
                        }
                    } else if (screen == 9 && (k == SDLK_RETURN || k == SDLK_KP_ENTER)) {
                        oskOpen = true; oskPurpose = 2; oskText.clear(); oskR = 1; oskC = 0;
                    }
                }
            }
        }
        // Плавная линейно-экспоненциальная доводка без пружины
        float targetX = appIdx * 320.0f;
        camX += (targetX - camX) * std::min(1.0f, dt * 11.0f);
        if (std::abs(targetX - camX) < 0.3f) camX = targetX;

        for (int i = 0; i < (int)apps.size(); ++i) {
            float targetS = (i == appIdx && screen == 0) ? 1.0f : 0.0f;
            apps[i].scaleAnim += (targetS - apps[i].scaleAnim) * std::min(1.0f, dt * 12.0f);
        }

        int W, H;
        SDL_GetRendererOutputSize(ren, &W, &H);
        drawRect(ren, 0, 0, W, H, { 11, 15, 24, 255 });

        std::string ver = runCmd("cat /opt/tv-os/version.txt 2>/dev/null");
        if (ver.empty()) ver = "2.0";
        std::string wifiSsid = runCmd("nmcli -t -f ACTIVE,SSID dev wifi 2>/dev/null | grep '^yes:' | cut -d':' -f2");
        std::string statusTop = (wifiSsid.empty() ? "Сеть: LAN/Нет" : "Wi-Fi: " + wifiSsid) + "  •  " + runCmd("date +%H:%M");
        drawText(ren, fSub, "MyTV OS " + ver, 48, 26, { 240, 245, 255, 255 });
        drawText(ren, fSmall, statusTop, W - 360, 30, { 175, 192, 220, 255 });

        if (screen == 0) {
            int baseStartX = W / 2 - 140, baseY = H / 2 - 120;
            for (int i = 0; i < (int)apps.size(); ++i) {
                float s = apps[i].scaleAnim;
                int cardW = 280 + (int)(26 * s), cardH = 220 + (int)(22 * s);
                int cx = baseStartX + i * 320 - (int)camX - (int)(13 * s);
                int cy = baseY - (int)(16 * s);
                SDL_Color bg = apps[i].color;
                bg.r = std::min(255, bg.r + (int)(22 * s));
                bg.g = std::min(255, bg.g + (int)(22 * s));
                bg.b = std::min(255, bg.b + (int)(22 * s));
                drawRect(ren, cx, cy, cardW, cardH, bg);
                if (s > 0.05f) drawBorder(ren, cx - 3, cy - 3, cardW + 6, cardH + 6, 3, { 255, 255, 255, (Uint8)(235 * s) });
                drawText(ren, fSub, apps[i].name, cx + 22, cy + cardH - 76, { 255, 255, 255, 255 });
                drawText(ren, fSmall, apps[i].desc, cx + 22, cy + cardH - 44, { 220, 232, 248, 255 });
            }
            drawText(ren, fSmall, "Перелистывание: влево и вправо • Открыть раздел: выбор", 48, H - 44, { 130, 145, 170, 255 });
        } else if (screen == 1) {
            drawText(ren, fTitle, "Маркет приложений", 48, 74, { 255, 255, 255, 255 });
            bool busy = fs::exists("/tmp/market_busy");
            int activeInstallIdx = busy ? std::atoi(runCmd("cat /tmp/market_idx 2>/dev/null").c_str()) : -1;
            int appPct = busy ? readPercentFile("/tmp/app_progress") : 0;

            for (int i = 0; i < (int)market.size(); ++i) {
                int y = 136 + i * 96;
                bool sel = (i == subIdx);
                drawRect(ren, 48, y, W - 96, 82, sel ? SDL_Color{ 36, 48, 74, 255 } : SDL_Color{ 22, 29, 44, 255 });
                if (sel) drawBorder(ren, 48, y, W - 96, 82, 2, { 90, 175, 255, 255 });
                drawText(ren, fSub, market[i].title, 72, y + 12, { 255, 255, 255, 255 });
                drawText(ren, fSmall, market[i].desc, 72, y + 44, { 170, 185, 210, 255 });

                if (hasBinary(market[i].checkBin)) {
                    drawText(ren, fSub, "Установлено", W - 230, y + 26, { 80, 220, 130, 255 });
                } else if (busy && i == activeInstallIdx) {
                    drawRect(ren, W - 310, y + 26, 220, 28, { 15, 20, 32, 255 });
                    drawRect(ren, W - 310, y + 26, (220 * appPct) / 100, 28, { 0, 140, 255, 255 });
                    drawTextCenter(ren, fSmall, std::to_string(appPct) + "%", W - 200, y + 30, { 255, 255, 255, 255 });
                } else {
                    drawText(ren, fSub, "Установить", W - 220, y + 26, { 110, 190, 255, 255 });
                }
            }
            drawText(ren, fSmall, "Выбор: вверх и вниз • Установить: подтвердить • Назад: выход", 48, H - 44, { 130, 145, 170, 255 });
        }
        else if (screen == 2) {
            drawText(ren, fTitle, "Настройки системы", 48, 74, { 255, 255, 255, 255 });
            int otaPct = readPercentFile("/tmp/ota_progress");
            std::string avail = runCmd("cat /opt/tv-os/.update_available 2>/dev/null");
            std::vector<std::string> opts = {
                "Сеть Wi-Fi (" + (wifiSsid.empty() ? "Не подключено" : wifiSsid) + ")",
                "Устройства Bluetooth",
                std::string("Ночной свет: ") + (fs::exists("/opt/tv-os/.nightlight") ? "Включён" : "Выключен"),
                "Вывод звука на HDMI",
                "Очистить оперативную память",
                "Состояние системы (CPU / RAM / Температура)",
                avail.empty() ? "Обновление системы OTA (актуальная версия)" : "Установить обновление " + avail + " (" + std::to_string(otaPct) + "%)",
                "О системе MyTV OS"
            };
            if (fs::exists("/opt/tv-os/.devmode")) opts.push_back("Меню разработчика и терминал");
            opts.push_back("Выключить питание");

            int maxShow = 7, start = std::max(0, subIdx - maxShow + 1);
            for (int i = start; i < std::min((int)opts.size(), start + maxShow); ++i) {
                int y = 136 + (i - start) * 66;
                bool sel = (i == subIdx);
                drawRect(ren, 48, y, W - 96, 54, sel ? SDL_Color{ 36, 48, 74, 255 } : SDL_Color{ 22, 29, 44, 255 });
                if (sel) drawBorder(ren, 48, y, W - 96, 54, 2, { 90, 175, 255, 255 });
                drawText(ren, fSub, opts[i], 72, y + 14, { 245, 248, 255, 255 });
            }
            drawText(ren, fSmall, "Выбор: вверх и вниз • Открыть: подтвердить • Назад: выход", 48, H - 44, { 130, 145, 170, 255 });
        } else if (screen == 3) {
            drawText(ren, fTitle, "Проводник: " + curDir, 48, 74, { 255, 255, 255, 255 });
            int maxShow = 8, start = std::max(0, subIdx - maxShow + 1);
            for (int i = start; i < std::min((int)dirEntries.size(), start + maxShow); ++i) {
                int y = 136 + (i - start) * 58;
                drawRect(ren, 48, y, W - 96, 48, (i == subIdx) ? SDL_Color{ 36, 48, 74, 255 } : SDL_Color{ 22, 29, 44, 255 });
                drawText(ren, fSub, dirEntries[i], 72, y + 11, { 240, 245, 255, 255 });
            }
            drawText(ren, fSmall, "Навигация: вверх и вниз • Открыть файл или папку: подтвердить • Назад: выход", 48, H - 44, { 130, 145, 170, 255 });
        } else if (screen == 4) {
            drawText(ren, fTitle, "Беспроводные сети Wi-Fi", 48, 74, { 255, 255, 255, 255 });
            for (int i = 0; i < std::min((int)wifiList.size(), 7); ++i) {
                int y = 136 + i * 64;
                drawRect(ren, 48, y, W - 96, 52, (i == subIdx) ? SDL_Color{ 36, 48, 74, 255 } : SDL_Color{ 22, 29, 44, 255 });
                drawText(ren, fSub, wifiList[i].ssid + (wifiList[i].active ? "  (Подключено)" : ""), 72, y + 13, { 255, 255, 255, 255 });
                drawText(ren, fSmall, wifiList[i].signal + " • " + wifiList[i].sec, W - 260, y + 16, { 160, 180, 210, 255 });
            }
            drawText(ren, fSmall, "Выбор сети: вверх и вниз • Ввести пароль: подтвердить • Назад: выход", 48, H - 44, { 130, 145, 170, 255 });
        } else if (screen == 5) {
            drawText(ren, fTitle, "Устройства Bluetooth", 48, 74, { 255, 255, 255, 255 });
            for (int i = 0; i < std::min((int)btList.size(), 7); ++i) {
                int y = 136 + i * 64;
                drawRect(ren, 48, y, W - 96, 52, (i == subIdx) ? SDL_Color{ 36, 48, 74, 255 } : SDL_Color{ 22, 29, 44, 255 });
                drawText(ren, fSub, btList[i].name, 72, y + 13, { 255, 255, 255, 255 });
                drawText(ren, fSmall, btList[i].connected ? "Подключено" : "Нажмите для подключения", W - 300, y + 16, { 130, 210, 160, 255 });
            }
            drawText(ren, fSmall, "Выбор устройства: вверх и вниз • Подключить или отключить: подтвердить • Назад: выход", 48, H - 44, { 130, 145, 170, 255 });
        } else if (screen == 6) {
            drawText(ren, fTitle, "Монитор состояния системы", 48, 74, { 255, 255, 255, 255 });
            std::string cpu = runCmd("grep -m1 'model name' /proc/cpuinfo | cut -d':' -f2");
            std::string ram = runCmd("free -m | awk '/Mem:/ {print $3 \" МБ из \" $2 \" МБ\"}'");
            std::string disk = runCmd("df -h / | awk 'NR==2 {print $3 \" из \" $2 \" (свободно \" $4 \")\"}'");
            std::string ip = runCmd("hostname -I | awk '{print $1}'");
            drawText(ren, fSub, "Процессор:" + cpu, 64, 155, { 230, 240, 255, 255 });
            drawText(ren, fSub, "Температура CPU: " + getCpuTemp(), 64, 205, { 255, 190, 110, 255 });
            drawText(ren, fSub, "Оперативная память: " + ram, 64, 255, { 130, 220, 255, 255 });
            drawText(ren, fSub, "Встроенный накопитель: " + disk, 64, 305, { 140, 240, 170, 255 });
            drawText(ren, fSub, "Локальный IP-адрес: " + (ip.empty() ? "Не назначен" : ip), 64, 355, { 200, 210, 230, 255 });
            drawText(ren, fSmall, "Вернуться в настройки: выход", 48, H - 44, { 130, 145, 170, 255 });
        }
        else if (screen == 7) {
            drawText(ren, fTitle, "О системе", 48, 74, { 255, 255, 255, 255 });
            drawText(ren, fSub, "Платформа: MyTV Smart Box OS (x86_64)", 64, 155, { 240, 245, 255, 255 });
            drawText(ren, fSub, "Версия прошивки: " + ver, 64, 205, { 110, 195, 255, 255 });
            drawText(ren, fSub, "Ядро Linux: " + runCmd("uname -r"), 64, 255, { 180, 195, 220, 255 });
            drawText(ren, fSmall, "Нажмите подтверждение 5 раз для активации меню разработчика", 64, 330, { 140, 155, 180, 255 });
            drawText(ren, fSmall, "Вернуться в настройки: выход", 48, H - 44, { 130, 145, 170, 255 });
        } else if (screen == 8) {
            drawText(ren, fTitle, "Меню разработчика", 48, 74, { 255, 255, 255, 255 });
            std::vector<std::string> dOpts = {
                "Открыть встроенный системный терминал",
                std::string("Отладка по USB (ADB): ") + (fs::exists("/opt/tv-os/.adb_debug") ? "Включена" : "Выключена"),
                "Перезагрузить графическую оболочку",
                "Отключить режим разработчика"
            };
            for (int i = 0; i < (int)dOpts.size(); ++i) {
                int y = 140 + i * 74;
                drawRect(ren, 48, y, W - 96, 58, (i == subIdx) ? SDL_Color{ 36, 48, 74, 255 } : SDL_Color{ 22, 29, 44, 255 });
                drawText(ren, fSub, dOpts[i], 72, y + 16, { 245, 248, 255, 255 });
            }
            drawText(ren, fSmall, "Выбор: вверх и вниз • Выполнить: подтвердить • Назад: выход", 48, H - 44, { 130, 145, 170, 255 });
        } else if (screen == 9) {
            drawText(ren, fTitle, "Системный терминал", 48, 74, { 255, 255, 255, 255 });
            drawRect(ren, 48, 130, W - 96, H - 205, { 16, 20, 28, 255 });
            drawBorder(ren, 48, 130, W - 96, H - 205, 1, { 60, 75, 100, 255 });
            for (int i = 0; i < (int)termLines.size(); ++i) drawText(ren, fMono, termLines[i], 68, 146 + i * 28, { 130, 240, 160, 255 });
            drawText(ren, fSmall, "Ввести команду: подтвердить • Назад: выход", 48, H - 44, { 130, 145, 170, 255 });
        }

        if (fs::exists("/opt/tv-os/.nightlight")) {
            drawRect(ren, 0, 0, W, H, { 255, 145, 45, 34 });
        }

        if (now < toastUntil && !toastMsg.empty()) {
            drawRect(ren, W / 2 - 260, H - 105, 520, 44, { 24, 34, 54, 240 });
            drawBorder(ren, W / 2 - 260, H - 105, 520, 44, 1, { 90, 175, 255, 255 });
            drawTextCenter(ren, fSmall, toastMsg, W / 2, H - 92, { 255, 255, 255, 255 });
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
