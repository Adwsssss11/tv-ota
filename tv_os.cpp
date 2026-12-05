#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <string>
#include <vector>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <ctime>
#include <cstdio>
#include <cstdlib>

namespace fs = std::filesystem;

struct AppTile { std::string title, sub, cmd; SDL_Color baseColor; float animScale; };
struct MarketApp { std::string name, desc, pkg, checkBin, runArgs; };
struct SettingItem { std::string title, desc, action; };
struct FileEntry { std::string name, sizeInfo; fs::path path; bool isDir, isStorageRoot; };
struct WifiNet { std::string ssid, signal, security; bool active; };
struct BtDevice { std::string mac, name; bool connected; };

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
    if (!pipe) return "";
    while (fgets(buffer, sizeof(buffer), pipe) != nullptr) result += buffer;
    pclose(pipe);
    while (!result.empty() && (result.back() == '\n' || result.back() == '\r' || result.back() == ' ')) {
        result.pop_back();
    }
    return result;
}

std::string getTime() {
    std::time_t now = std::time(nullptr);
    char buf[16];
    std::strftime(buf, sizeof(buf), "%H:%M", std::localtime(&now));
    return std::string(buf);
}

std::string getVersion() {
    std::ifstream f("/opt/tv-os/version.txt");
    std::string v = "1.8";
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
    return system(("which " + bin + " >/dev/null 2>&1").c_str()) == 0;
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

bool hasBluetoothHardware() {
    return system("ls /sys/class/bluetooth/hci* >/dev/null 2>&1") == 0;
}

std::vector<WifiNet> scanWifiNetworks() {
    std::vector<WifiNet> list;
    std::string out = execCmd("nmcli -t -f ACTIVE,SSID,SIGNAL,SECURITY dev wifi list --rescan yes 2>/dev/null");
    std::istringstream iss(out);
    std::string line;
    while (std::getline(iss, line)) {
        if (line.empty()) continue;
        std::vector<std::string> parts;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, ':')) parts.push_back(item);
        if (parts.size() >= 3 && !parts[1].empty()) {
            bool act = (parts[0] == "yes");
            std::string sec = (parts.size() >= 4 && !parts[3].empty()) ? parts[3] : "Открытая";
            list.push_back({ parts[1], parts[2] + "%", sec, act });
        }
    }
    return list;
}

std::vector<BtDevice> scanBluetoothDevices() {
    std::vector<BtDevice> list;
    if (!hasBluetoothHardware()) return list;
    system("bluetoothctl power on >/dev/null 2>&1 && timeout 3 bluetoothctl scan on >/dev/null 2>&1 || true");
    std::string out = execCmd("bluetoothctl devices 2>/dev/null");
    std::istringstream iss(out);
    std::string line;
    while (std::getline(iss, line)) {
        if (line.rfind("Device ", 0) == 0 && line.size() > 25) {
            std::string mac = line.substr(7, 17);
            std::string name = line.substr(25);
            std::string info = execCmd(("bluetoothctl info " + mac + " 2>/dev/null | grep 'Connected: yes'").c_str());
            list.push_back({ mac, name, !info.empty() });
        }
    }
    return list;
}

std::string getDiskSpaceInfo(const std::string& path) {
    return execCmd(("df -h \"" + path + "\" 2>/dev/null | awk 'NR==2 {print \"Свободно \" $4 \" из \" $2}'").c_str());
}

void mountUsbDrives() {
    system("mkdir -p /media && for dev in /dev/sd[b-z][1-9]* /dev/nvme[1-9]n1p*; do [ -b \"$dev\" ] && mnt=\"/media/usb_$(basename $dev)\" && mkdir -p \"$mnt\" && mountpoint -q \"$mnt\" || mount \"$dev\" \"$mnt\" 2>/dev/null || true; done");
}

std::vector<FileEntry> getStorageRoots(const fs::path& internalRoot) {
    mountUsbDrives();
    std::vector<FileEntry> roots;
    roots.push_back({ "Внутренняя память (MyTV)", getDiskSpaceInfo(internalRoot.string()), internalRoot, true, true });
    roots.push_back({ "Локальный диск (C: /)", getDiskSpaceInfo("/"), "/", true, true });
    if (fs::exists("/media")) {
        for (const auto& e : fs::directory_iterator("/media")) {
            if (e.is_directory() && system(("mountpoint -q \"" + e.path().string() + "\"").c_str()) == 0) {
                roots.push_back({ "USB-накопитель (" + e.path().filename().string() + ")", getDiskSpaceInfo(e.path().string()), e.path(), true, true });
            }
        }
    }
    return roots;
}

std::vector<FileEntry> scanDir(const fs::path& dir, const fs::path& activeRoot) {
    std::vector<FileEntry> res;
    if (dir == activeRoot) res.push_back({ ".. (Назад к дискам)", "", "", true, true });
    else if (dir.has_parent_path()) res.push_back({ "..", "", dir.parent_path(), true, false });
    if (fs::exists(dir)) {
        for (const auto& e : fs::directory_iterator(dir)) {
            res.push_back({ e.path().filename().string(), e.is_directory() ? "Папка" : "Файл", e.path(), e.is_directory(), false });
        }
    }
    return res;
}
int main() {
    fs::path internalStorage = "/home/tvuser/storage";
    fs::create_directories(internalStorage / "Movies");
    fs::create_directories(internalStorage / "Music");
    fs::create_directories(internalStorage / "Downloads");

    fs::path activeStorageRoot = "", currentDir = "";
    bool atDrivesList = true;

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
        { "Файлы",       "Диски и USB-флешки",   "FILES", { 32, 37, 46, 255 }, 0.0f },
        { "Настройки",   "Wi-Fi, Bluetooth, ТВ", "SETTINGS", { 32, 37, 46, 255 }, 0.0f },
        { "Питание",     "Выключить ТВ",         "poweroff", { 52, 32, 36, 255 }, 0.0f }
    };

    std::vector<MarketApp> market = {
        { "Wine (Запуск .exe)",    "Слой совместимости для Windows-программ", "wine", "wine", "explorer" },
        { "Waydroid (Запуск .apk)", "Среда для Android-приложений на ТВ", "waydroid", "waydroid", "show-full-ui" },
        { "Kodi Media Center",     "Медиацентр на весь экран", "kodi", "kodi", "--standalone" },
        { "SMPlayer",              "Лёгкий видеоплеер для ТВ", "smplayer", "smplayer", "-fullscreen" },
        { "VLC Media Player",      "Проигрыватель видео и IPTV", "vlc", "vlc", "--fullscreen" }
    };

    bool devMode = fs::exists("/opt/tv-os/.devmode");
    bool usbDebug = fs::exists("/opt/tv-os/.adb_debug");
    int devClicks = 0, sleepMinutes = 0;
    Uint32 sleepDeadline = 0;

    auto buildSettings = [&]() {
        bool btOk = hasBluetoothHardware();
        std::string sleepDesc = (sleepMinutes == 0) ? "Отключён" : ("Выключение через " + std::to_string(sleepMinutes) + " мин.");
        std::vector<SettingItem> s = {
            { "Сеть и Wi-Fi", "Графический выбор сети и ввод пароля с пульта", "WIFI_GUI" },
            { "Bluetooth", btOk ? "Поиск и сопряжение беспроводных устройств" : "Адаптер Bluetooth не обнаружен на устройстве", "BT_GUI" },
            { "Экранная клавиатура", "Открыть клавиатуру пульта (поиск в браузере)", "OPEN_OSK" },
            { "Звук", "Переключить вывод аудио на HDMI", "HDMI_AUDIO" },
            { "Таймер сна", sleepDesc + " (нажмите OK для смены)", "SLEEP_TIMER" },
            { "Очистка памяти", "Освободить оперативную память и очистить кэш", "CLEAN_RAM" },
            { "Обновление ПО", "Проверка и установка обновлений системы", "OTA_MENU" },
            { "Об устройстве", "Характеристики оборудования и сведения о системе", "ABOUT_MENU" }
        };
        if (devMode) s.push_back({ "Для разработчиков", "Отладка, терминал и системные параметры", "DEV_MENU" });
        return s;
    };

    auto buildDevItems = [&]() {
        return std::vector<SettingItem>{
            { "Отладка по USB (ADB)", usbDebug ? "Включено • Разрешена отладка с ПК" : "Отключено • Нажмите OK для включения", "USB_DEBUG" },
            { "Терминал", "Открыть системную консоль (bash)", "TERM" },
            { "Перезапуск оболочки", "Принудительно перезагрузить интерфейс", "RESTART_UI" },
            { "Отключить режим разработчика", "Скрыть это меню из настроек", "DISABLE_DEV" }
        };
    };

    auto buildHardwareInfo = [&]() {
        std::string cpu = execCmd("grep -m1 'model name' /proc/cpuinfo | cut -d':' -f2");
        std::string ram = execCmd("free -m | awk '/Mem:/ {print $3 \" МБ / \" $2 \" МБ\"}'");
        std::string disk = execCmd("df -h / | awk 'NR==2 {print $3 \" / \" $2 \" (свободно \" $4 \")\"}'");
        std::string ip = execCmd("hostname -I | awk '{print $1}'");
        return std::vector<std::pair<std::string, std::string>>{
            { "Модель устройства", "MyTV Smart Box (x86_64)" },
            { "Процессор", cpu.empty() ? "Неизвестно" : cpu },
            { "Оперативная память", ram.empty() ? "Неизвестно" : ram },
            { "Внутренний накопитель", disk.empty() ? "Неизвестно" : disk },
            { "Ядро ОС", "Linux " + execCmd("uname -r") },
            { "IP-адрес", ip.empty() ? "Не подключено" : ip },
            { "Версия сборки", getVersion() }
        };
    };

    std::vector<SettingItem> settingsList = buildSettings();
    std::vector<SettingItem> devItems = buildDevItems();
    std::vector<std::pair<std::string, std::string>> hwInfo = buildHardwareInfo();

    int screen = 0, sel = 0, fileIdx = 0, setIdx = 0, mktIdx = 0, hwIdx = 0, devIdx = 0, wifiIdx = 0, btIdx = 0;
    float listCursorY = 0.0f;
    std::vector<FileEntry> files = getStorageRoots(internalStorage);
    std::vector<WifiNet> wifiList;
    std::vector<BtDevice> btList;

    bool oskActive = false;
    int oskMode = 0;
    std::string oskTitle = "", oskBuffer = "", targetSsid = "";
    int oskRow = 0, oskCol = 0;
    std::vector<std::vector<std::string>> oskKeys = {
        { "1", "2", "3", "4", "5", "6", "7", "8", "9", "0" },
        { "q", "w", "e", "r", "t", "y", "u", "i", "o", "p" },
        { "a", "s", "d", "f", "g", "h", "j", "k", "l", "-" },
        { "z", "x", "c", "v", "b", "n", "m", "_", ".", "@" },
        { "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P" },
        { "A", "S", "D", "F", "G", "H", "J", "K", "L", "!" },
        { "Z", "X", "C", "V", "B", "N", "M", "Пробел", "Стереть", "Готово", "Отмена" }
    };

    Uint32 toastTimer = 0;
    std::string toastMsg = "";
    auto showToast = [&](const std::string& msg) { toastMsg = msg; toastTimer = SDL_GetTicks() + 2600; };
    int otaStep = 0, otaBtnIdx = 0;
    std::string foundUpdateVer = "";
    SDL_Color cBg = { 12, 14, 18, 255 }, cCard = { 24, 28, 35, 255 }, cFocus = { 240, 243, 248, 255 };
    SDL_Color cText = { 238, 240, 245, 255 }, cTextInv = { 16, 18, 22, 255 }, cMuted = { 128, 136, 152, 255 };
    SDL_Color cAccent = { 56, 152, 236, 255 }, cGreen = { 46, 184, 114, 255 }, cAmber = { 235, 168, 52, 255 };

    bool running = true;
    SDL_Event e;

    while (running) {
        if (sleepMinutes > 0 && SDL_GetTicks() >= sleepDeadline) system("poweroff");

        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = false;
            if (e.type == SDL_KEYDOWN) {
                SDL_Keycode k = e.key.keysym.sym;
                bool isLeft = (k == SDLK_LEFT), isRight = (k == SDLK_RIGHT);
                bool isUp = (k == SDLK_UP || k == SDLK_PAGEUP), isDown = (k == SDLK_DOWN || k == SDLK_PAGEDOWN);
                bool isOk = (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SELECT || k == SDLK_SPACE);
                bool isBack = (k == SDLK_ESCAPE || k == SDLK_BACKSPACE || k == SDLK_AC_BACK);
                bool isHome = (k == SDLK_HOME || k == SDLK_AC_HOME);

                if (k == SDLK_VOLUMEUP)   { system("pactl set-sink-volume @DEFAULT_SINK@ +5%"); continue; }
                if (k == SDLK_VOLUMEDOWN) { system("pactl set-sink-volume @DEFAULT_SINK@ -5%"); continue; }
                if (k == SDLK_MUTE)       { system("pactl set-sink-mute @DEFAULT_SINK@ toggle"); continue; }
                if (k == SDLK_POWER)      { system("poweroff"); continue; }
                if (isHome)               { oskActive = false; screen = 0; continue; }

                if (oskActive) {
                    if (isRight && oskCol < (int)oskKeys[oskRow].size() - 1) oskCol++;
                    if (isLeft && oskCol > 0) oskCol--;
                    if (isDown && oskRow < (int)oskKeys.size() - 1) { oskRow++; if (oskCol >= (int)oskKeys[oskRow].size()) oskCol = (int)oskKeys[oskRow].size() - 1; }
                    if (isUp && oskRow > 0) { oskRow--; if (oskCol >= (int)oskKeys[oskRow].size()) oskCol = (int)oskKeys[oskRow].size() - 1; }
                    if (isBack) { if (!oskBuffer.empty()) oskBuffer.pop_back(); else oskActive = false; }
                    if (isOk) {
                        std::string key = oskKeys[oskRow][oskCol];
                        if (key == "Стереть") { if (!oskBuffer.empty()) oskBuffer.pop_back(); }
                        else if (key == "Пробел") { oskBuffer += " "; }
                        else if (key == "Отмена") { oskActive = false; }
                        else if (key == "Готово") {
                            oskActive = false;
                            if (oskMode == 0) {
                                showToast("Подключение к " + targetSsid + "...");
                                int res = system(("nmcli dev wifi connect \"" + targetSsid + "\" password \"" + oskBuffer + "\" >/dev/null 2>&1").c_str());
                                showToast(res == 0 ? ("Подключено к " + targetSsid) : "Неверный пароль");
                                wifiList = scanWifiNetworks();
                            } else if (!oskBuffer.empty()) {
                                system(("chromium --no-sandbox --start-fullscreen \"https://google.com" + oskBuffer + "\" &").c_str());
                            }
                        } else oskBuffer += key;
                    }
                    continue;
                }

                if (screen == 0) {
                    if (isRight && sel < (int)apps.size() - 1) sel++;
                    if (isLeft && sel > 0) sel--;
                    if (isOk) {
                        if (apps[sel].cmd == "MARKET") { mktIdx = 0; listCursorY = 0.0f; screen = 3; }
                        else if (apps[sel].cmd == "FILES") { atDrivesList = true; files = getStorageRoots(internalStorage); fileIdx = 0; listCursorY = 0.0f; screen = 1; }
                        else if (apps[sel].cmd == "SETTINGS") { settingsList = buildSettings(); setIdx = 0; listCursorY = 0.0f; screen = 2; }
                        else system(apps[sel].cmd.c_str());
                    }
                }
                else if (screen == 1) {
                    if (isDown && fileIdx < (int)files.size() - 1) fileIdx++;
                    if (isUp && fileIdx > 0) fileIdx--;
                    if (isBack) {
                        if (atDrivesList) screen = 0;
                        else if (currentDir == activeStorageRoot) { atDrivesList = true; files = getStorageRoots(internalStorage); fileIdx = 0; listCursorY = 0.0f; }
                        else { currentDir = currentDir.parent_path(); files = scanDir(currentDir, activeStorageRoot); fileIdx = 0; listCursorY = 0.0f; }
                    }
                    if (isOk && !files.empty()) {
                        if (atDrivesList) { activeStorageRoot = files[fileIdx].path; currentDir = activeStorageRoot; atDrivesList = false; files = scanDir(currentDir, activeStorageRoot); fileIdx = 0; listCursorY = 0.0f; }
                        else if (files[fileIdx].isStorageRoot) { atDrivesList = true; files = getStorageRoots(internalStorage); fileIdx = 0; listCursorY = 0.0f; }
                        else if (files[fileIdx].isDir) { currentDir = files[fileIdx].path; files = scanDir(currentDir, activeStorageRoot); fileIdx = 0; listCursorY = 0.0f; }
                        else {
                            std::string ext = files[fileIdx].path.extension().string();
                            std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
                            std::string fpath = files[fileIdx].path.string();
                            if (ext == ".exe") {
                                if (isInstalled("wine")) { showToast("Запуск Windows-программы..."); system(("wine \"" + fpath + "\" &").c_str()); }
                                else showToast("Установите Wine из Маркета для запуска .exe");
                            } else if (ext == ".apk") {
                                if (isInstalled("waydroid")) { showToast("Установка и запуск Android-приложения..."); system(("(waydroid app install \"" + fpath + "\" && waydroid show-full-ui) &").c_str()); }
                                else showToast("Установите Waydroid из Маркета для запуска .apk");
                            } else system(("xdg-open \"" + fpath + "\" &").c_str());
                        }
                    }
                }
                else if (screen == 2) {
                    if (isDown && setIdx < (int)settingsList.size() - 1) setIdx++;
                    if (isUp && setIdx > 0) setIdx--;
                    if (isBack) screen = 0;
                    if (isOk) {
                        std::string act = settingsList[setIdx].action;
                        if (act == "WIFI_GUI") {
                            showToast("Поиск Wi-Fi сетей..."); SDL_RenderPresent(ren);
                            wifiList = scanWifiNetworks(); wifiIdx = 0; listCursorY = 0.0f; screen = 7;
                        } else if (act == "BT_GUI") {
                            if (!hasBluetoothHardware()) showToast("Адаптер Bluetooth не найден на устройстве");
                            else { showToast("Поиск Bluetooth-устройств..."); SDL_RenderPresent(ren); btList = scanBluetoothDevices(); btIdx = 0; listCursorY = 0.0f; screen = 8; }
                        } else if (act == "OPEN_OSK") {
                            oskMode = 1; oskTitle = "Поиск в браузере (введите запрос):"; oskBuffer = ""; oskRow = 0; oskCol = 0; oskActive = true;
                        } else if (act == "HDMI_AUDIO") {
                            system("pactl set-card-profile 0 output:hdmi-stereo 2>/dev/null || true");
                            showToast("Аудиовыход переключён на HDMI");
                        } else if (act == "SLEEP_TIMER") {
                            sleepMinutes = (sleepMinutes == 0) ? 15 : ((sleepMinutes == 15) ? 30 : ((sleepMinutes == 30) ? 60 : 0));
                            sleepDeadline = SDL_GetTicks() + (Uint32)(sleepMinutes * 60 * 1000);
                            settingsList = buildSettings();
                            showToast(sleepMinutes == 0 ? "Таймер сна отключён" : "Таймер сна: " + std::to_string(sleepMinutes) + " мин.");
                        } else if (act == "CLEAN_RAM") {
                            system("sync && echo 3 > /proc/sys/vm/drop_caches 2>/dev/null || true");
                            showToast("Кэш очищен, память освобождена");
                        } else if (act == "OTA_MENU") { otaStep = 0; otaBtnIdx = 0; foundUpdateVer = ""; screen = 5; }
                        else if (act == "ABOUT_MENU") { hwInfo = buildHardwareInfo(); hwIdx = 0; listCursorY = 0.0f; devClicks = 0; screen = 4; }
                        else if (act == "DEV_MENU") { devItems = buildDevItems(); devIdx = 0; listCursorY = 0.0f; screen = 6; }
                    }
                }
                else if (screen == 3) {
                    if (isDown && mktIdx < (int)market.size() - 1) mktIdx++;
                    if (isUp && mktIdx > 0) mktIdx--;
                    if (isBack) screen = 0;
                    if (isOk) {
                        if (isInstalled(market[mktIdx].checkBin)) system((market[mktIdx].checkBin + " " + market[mktIdx].runArgs + " &").c_str());
                        else if (!isInstalling(market[mktIdx].pkg)) installInBackground(market[mktIdx].pkg);
                    }
                }
                else if (screen == 4) {
                    if (isDown && hwIdx < (int)hwInfo.size() - 1) hwIdx++;
                    if (isUp && hwIdx > 0) hwIdx--;
                    if (isBack) { settingsList = buildSettings(); listCursorY = setIdx * 64.0f; screen = 2; }
                    if (isOk && hwIdx == (int)hwInfo.size() - 1) {
                        if (!devMode && ++devClicks >= 5) { devMode = true; system("touch /opt/tv-os/.devmode"); showToast("Вы стали разработчиком!"); }
                        else if (devMode) showToast("Вы уже разработчик");
                    }
                }
                else if (screen == 5) {
                    if (isBack) { if (otaStep == 4) running = false; else { listCursorY = setIdx * 64.0f; screen = 2; } }
                    if (otaStep == 2) { if (isLeft) otaBtnIdx = 0; if (isRight) otaBtnIdx = 1; }
                    if (isOk) {
                        if (otaStep == 2) { if (otaBtnIdx == 0) otaStep = 3; else { listCursorY = setIdx * 64.0f; screen = 2; } }
                        else if (otaStep == 4) running = false;
                        else if (otaStep == 1) otaStep = 0;
                    }
                }
                else if (screen == 6) {
                    if (isDown && devIdx < (int)devItems.size() - 1) devIdx++;
                    if (isUp && devIdx > 0) devIdx--;
                    if (isBack) { settingsList = buildSettings(); listCursorY = setIdx * 64.0f; screen = 2; }
                    if (isOk) {
                        std::string act = devItems[devIdx].action;
                        if (act == "USB_DEBUG") {
                            usbDebug = !usbDebug;
                            system(usbDebug ? "touch /opt/tv-os/.adb_debug && adb start-server 2>/dev/null || true" : "rm -f /opt/tv-os/.adb_debug && adb kill-server 2>/dev/null || true");
                            showToast(usbDebug ? "Отладка по USB (ADB) включена" : "Отладка по USB (ADB) отключена");
                            devItems = buildDevItems();
                        } else if (act == "TERM") system("xterm -fullscreen");
                        else if (act == "RESTART_UI") running = false;
                        else if (act == "DISABLE_DEV") {
                            devMode = false; system("rm -f /opt/tv-os/.devmode"); settingsList = buildSettings();
                            setIdx = 0; listCursorY = 0.0f; showToast("Режим разработчика отключён"); screen = 2;
                        }
                    }
                }
                else if (screen == 7) {
                    if (isDown && wifiIdx < (int)wifiList.size() - 1) wifiIdx++;
                    if (isUp && wifiIdx > 0) wifiIdx--;
                    if (isBack) { listCursorY = setIdx * 64.0f; screen = 2; }
                    if (isOk && !wifiList.empty()) {
                        targetSsid = wifiList[wifiIdx].ssid;
                        if (wifiList[wifiIdx].security == "Открытая") {
                            showToast("Подключение к " + targetSsid + "...");
                            system(("nmcli dev wifi connect \"" + targetSsid + "\" >/dev/null 2>&1").c_str());
                            wifiList = scanWifiNetworks();
                        } else {
                            oskMode = 0; oskTitle = "Пароль для сети: " + targetSsid; oskBuffer = ""; oskRow = 0; oskCol = 0; oskActive = true;
                        }
                    }
                }
                else if (screen == 8) {
                    if (isDown && btIdx < (int)btList.size() - 1) btIdx++;
                    if (isUp && btIdx > 0) btIdx--;
                    if (isBack) { listCursorY = setIdx * 64.0f; screen = 2; }
                    if (isOk && !btList.empty()) {
                        std::string mac = btList[btIdx].mac;
                        if (btList[btIdx].connected) {
                            system(("bluetoothctl disconnect " + mac + " >/dev/null 2>&1").c_str());
                            showToast("Устройство отключено");
                        } else {
                            showToast("Сопряжение с " + btList[btIdx].name + "...");
                            system(("bluetoothctl pair " + mac + " >/dev/null 2>&1 && bluetoothctl trust " + mac + " >/dev/null 2>&1 && bluetoothctl connect " + mac + " >/dev/null 2>&1").c_str());
                        }
                        btList = scanBluetoothDevices();
                    }
                }
            }
        for (int i = 0; i < (int)apps.size(); i++) apps[i].animScale += (((i == sel) ? 1.0f : 0.0f) - apps[i].animScale) * 0.22f;
        int activeRow = (screen == 1) ? fileIdx : ((screen == 2) ? setIdx : ((screen == 3) ? mktIdx : ((screen == 4) ? hwIdx : ((screen == 6) ? devIdx : ((screen == 7) ? wifiIdx : btIdx)))));
        int rowStep = (screen == 1 || screen == 4) ? 56 : 64;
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
            SDL_Rect notifBox = { W - marginX - 340, 42, 245, 34 };
            SDL_SetRenderDrawColor(ren, 34, 48, 68, 255);
            SDL_RenderFillRect(ren, &notifBox);
            drawText(ren, fSub, "Доступно обновление " + availUpd, notifBox.x + 14, notifBox.y + 8, cAccent);
        }

        if (screen == 0) {
            drawText(ren, fSub, "ПРИЛОЖЕНИЯ", marginX, 132, cMuted);
            int gap = 18, cardW = (W - marginX * 2 - 5 * gap) / 6, cardH = (int)(cardW * 0.95f), baseY = 172;
            for (int i = 0; i < (int)apps.size(); i++) {
                float s = apps[i].animScale;
                int expand = (int)(s * 9.0f), x = marginX + i * (cardW + gap) - expand, y = baseY - expand, w = cardW + expand * 2, h = cardH + expand * 2;
                SDL_Rect rect = { x, y, w, h };
                SDL_SetRenderDrawColor(ren, (Uint8)(apps[i].baseColor.r + (cFocus.r - apps[i].baseColor.r) * s), (Uint8)(apps[i].baseColor.g + (cFocus.g - apps[i].baseColor.g) * s), (Uint8)(apps[i].baseColor.b + (cFocus.b - apps[i].baseColor.b) * s), 255);
                SDL_RenderFillRect(ren, &rect);
                if (s > 0.1f) { SDL_Rect bar = { x, y, w, 4 }; SDL_SetRenderDrawColor(ren, cAccent.r, cAccent.g, cAccent.b, 255); SDL_RenderFillRect(ren, &bar); }
                bool isBright = (s > 0.5f);
                drawText(ren, fCard, apps[i].title, x + 16, y + h - 62, isBright ? cTextInv : cText);
                drawText(ren, fSub, apps[i].sub, x + 16, y + h - 34, isBright ? cTextInv : cMuted);
            }
            drawText(ren, fSub, "Пульт: Стрелки • OK • Назад • Домой", marginX, H - 48, cMuted);
        }
        else if (screen == 1) {
            drawText(ren, fHead, atDrivesList ? "Этот компьютер" : "Файловый менеджер", marginX, 118, cText);
            drawText(ren, fSub, atDrivesList ? "Устройства и диски (поддержка .exe и .apk)" : currentDir.string(), marginX, 150, cMuted);
            int listY = 192, rowH = 48;
            if (!files.empty()) { SDL_Rect cursor = { marginX, listY + (int)listCursorY, W - marginX * 2, rowH }; SDL_SetRenderDrawColor(ren, cFocus.r, cFocus.g, cFocus.b, 255); SDL_RenderFillRect(ren, &cursor); }
            for (int i = 0; i < (int)files.size() && i < 8; i++) {
                bool foc = (i == fileIdx);
                SDL_Rect row = { marginX, listY + i * 56, W - marginX * 2, rowH };
                if (!foc) { SDL_SetRenderDrawColor(ren, cCard.r, cCard.g, cCard.b, 255); SDL_RenderFillRect(ren, &row); }
                std::string prefix = (!atDrivesList && files[i].isDir && !files[i].isStorageRoot && files[i].name != "..") ? "[Папка]  " : "";
                drawText(ren, fCard, prefix + files[i].name, row.x + 22, row.y + 12, foc ? cTextInv : cText);
                if (!files[i].sizeInfo.empty()) drawText(ren, fSub, files[i].sizeInfo, row.x + row.w - 230, row.y + 15, foc ? cTextInv : cMuted);
            }
            drawText(ren, fSub, "OK — открыть / запустить • Назад — выход", marginX, H - 48, cMuted);
        }
        else if (screen == 2) {
            drawText(ren, fHead, "Настройки", marginX, 118, cText);
            drawText(ren, fSub, "Параметры системы и телевизора", marginX, 150, cMuted);
            int listY = 184, rowH = 54;
            SDL_Rect cursor = { marginX, listY + (int)listCursorY, W - marginX * 2, rowH };
            SDL_SetRenderDrawColor(ren, cFocus.r, cFocus.g, cFocus.b, 255);
            SDL_RenderFillRect(ren, &cursor);
            for (int i = 0; i < (int)settingsList.size(); i++) {
                bool foc = (i == setIdx);
                SDL_Rect row = { marginX, listY + i * 64, W - marginX * 2, rowH };
                if (!foc) { SDL_SetRenderDrawColor(ren, cCard.r, cCard.g, cCard.b, 255); SDL_RenderFillRect(ren, &row); }
                drawText(ren, fCard, settingsList[i].title, row.x + 22, row.y + 7, foc ? cTextInv : cText);
                drawText(ren, fSub, settingsList[i].desc, row.x + 22, row.y + 31, foc ? cTextInv : cMuted);
            }
            drawText(ren, fSub, "OK — выбрать • Назад — выход", marginX, H - 48, cMuted);
        }
        else if (screen == 3) {
            drawText(ren, fHead, "Маркет приложений", marginX, 118, cText);
            drawText(ren, fSub, "Установка программ и сред запуска для телевизора", marginX, 150, cMuted);
            int listY = 184, rowH = 54;
            SDL_Rect cursor = { marginX, listY + (int)listCursorY, W - marginX * 2, rowH };
            SDL_SetRenderDrawColor(ren, cFocus.r, cFocus.g, cFocus.b, 255);
            SDL_RenderFillRect(ren, &cursor);
            for (int i = 0; i < (int)market.size(); i++) {
                bool foc = (i == mktIdx), inst = isInstalled(market[i].checkBin), installing = isInstalling(market[i].pkg);
                SDL_Rect row = { marginX, listY + i * 64, W - marginX * 2, rowH };
                if (!foc) { SDL_SetRenderDrawColor(ren, cCard.r, cCard.g, cCard.b, 255); SDL_RenderFillRect(ren, &row); }
                drawText(ren, fCard, market[i].name, row.x + 22, row.y + 7, foc ? cTextInv : cText);
                drawText(ren, fSub, market[i].desc, row.x + 22, row.y + 31, foc ? cTextInv : cMuted);
                std::string badge = installing ? "Установка..." : (inst ? "Открыть" : "Установить");
                drawText(ren, fSub, badge, row.x + row.w - 140, row.y + 18, foc ? cTextInv : (installing ? cAmber : (inst ? cGreen : cAccent)));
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
                bool foc = (i == hwIdx);
                SDL_Rect row = { marginX, listY + i * 56, W - marginX * 2, rowH };
                if (!foc) { SDL_SetRenderDrawColor(ren, cCard.r, cCard.g, cCard.b, 255); SDL_RenderFillRect(ren, &row); }
                drawText(ren, fCard, hwInfo[i].first, row.x + 22, row.y + 12, foc ? cTextInv : cText);
                drawText(ren, fSub, hwInfo[i].second, row.x + row.w / 2, row.y + 15, foc ? cTextInv : cMuted);
            }
            drawText(ren, fSub, "Назад — выход", marginX, H - 48, cMuted);
        }
        else if (screen == 5) {
            drawText(ren, fHead, "Обновление ПО", marginX, 118, cText);
            int boxW = 480, boxH = 180;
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
            } else if (otaStep == 1) drawTextCentered(ren, fCard, "Установлена последняя версия", W / 2, modal.y + 68, cText);
            else if (otaStep == 2) {
                drawTextCentered(ren, fCard, "Доступна версия " + foundUpdateVer, W / 2, modal.y + 36, cText);
                int btnW = 180, btnH = 44, gap = 24, startX = modal.x + (boxW - (btnW * 2 + gap)) / 2;
                SDL_Rect btnDl = { startX, modal.y + 96, btnW, btnH };
                SDL_SetRenderDrawColor(ren, otaBtnIdx == 0 ? cFocus.r : 36, otaBtnIdx == 0 ? cFocus.g : 42, otaBtnIdx == 0 ? cFocus.b : 52, 255);
                SDL_RenderFillRect(ren, &btnDl);
                drawTextCentered(ren, fCard, "Скачать", btnDl.x + btnW / 2, btnDl.y + 10, otaBtnIdx == 0 ? cTextInv : cText);
                SDL_Rect btnCan = { startX + btnW + gap, modal.y + 96, btnW, btnH };
                SDL_SetRenderDrawColor(ren, otaBtnIdx == 1 ? cFocus.r : 36, otaBtnIdx == 1 ? cFocus.g : 42, otaBtnIdx == 1 ? cFocus.b : 52, 255);
                SDL_RenderFillRect(ren, &btnCan);
                drawTextCentered(ren, fCard, "Отменить", btnCan.x + btnW / 2, btnCan.y + 10, otaBtnIdx == 1 ? cTextInv : cText);
            } else if (otaStep == 3) {
                drawTextCentered(ren, fCard, "Загрузка обновления...", W / 2, modal.y + 68, cAccent);
                drawTextCentered(ren, fSub, "Текущая версия: " + getVersion(), W / 2, H - 56, cMuted);
                SDL_RenderPresent(ren);
                system("/opt/tv-os/ota_update.sh");
                otaStep = 4;
                continue;
            } else if (otaStep == 4) {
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
            int listY = 184, rowH = 54;
            SDL_Rect cursor = { marginX, listY + (int)listCursorY, W - marginX * 2, rowH };
            SDL_SetRenderDrawColor(ren, cFocus.r, cFocus.g, cFocus.b, 255);
            SDL_RenderFillRect(ren, &cursor);
            for (int i = 0; i < (int)devItems.size(); i++) {
                bool foc = (i == devIdx);
                SDL_Rect row = { marginX, listY + i * 64, W - marginX * 2, rowH };
                if (!foc) { SDL_SetRenderDrawColor(ren, cCard.r, cCard.g, cCard.b, 255); SDL_RenderFillRect(ren, &row); }
                drawText(ren, fCard, devItems[i].title, row.x + 22, row.y + 7, foc ? cTextInv : cText);
                drawText(ren, fSub, devItems[i].desc, row.x + 22, row.y + 31, foc ? cTextInv : cMuted);
            }
            drawText(ren, fSub, "OK — выбрать • Назад — выход", marginX, H - 48, cMuted);
        }
        else if (screen == 7) {
            drawText(ren, fHead, "Сеть и Wi-Fi", marginX, 118, cText);
            drawText(ren, fSub, wifiList.empty() ? "Беспроводные сети не найдены (используется проводное подключение)" : "Выберите сеть для подключения", marginX, 150, cMuted);
            int listY = 184, rowH = 54;
            if (!wifiList.empty()) { SDL_Rect cursor = { marginX, listY + (int)listCursorY, W - marginX * 2, rowH }; SDL_SetRenderDrawColor(ren, cFocus.r, cFocus.g, cFocus.b, 255); SDL_RenderFillRect(ren, &cursor); }
            for (int i = 0; i < (int)wifiList.size() && i < 7; i++) {
                bool foc = (i == wifiIdx);
                SDL_Rect row = { marginX, listY + i * 64, W - marginX * 2, rowH };
                if (!foc) { SDL_SetRenderDrawColor(ren, cCard.r, cCard.g, cCard.b, 255); SDL_RenderFillRect(ren, &row); }
                drawText(ren, fCard, wifiList[i].ssid, row.x + 22, row.y + 7, foc ? cTextInv : cText);
                drawText(ren, fSub, "Сигнал: " + wifiList[i].signal + " • " + wifiList[i].security, row.x + 22, row.y + 31, foc ? cTextInv : cMuted);
                if (wifiList[i].active) drawText(ren, fSub, "Подключено", row.x + row.w - 135, row.y + 18, foc ? cTextInv : cGreen);
            }
            drawText(ren, fSub, "OK — подключиться • Назад — выход", marginX, H - 48, cMuted);
        }
        else if (screen == 8) {
            drawText(ren, fHead, "Bluetooth", marginX, 118, cText);
            drawText(ren, fSub, btList.empty() ? "Устройства поблизости не найдены" : "Нажмите OK для сопряжения или отключения", marginX, 150, cMuted);
            int listY = 184, rowH = 54;
            if (!btList.empty()) { SDL_Rect cursor = { marginX, listY + (int)listCursorY, W - marginX * 2, rowH }; SDL_SetRenderDrawColor(ren, cFocus.r, cFocus.g, cFocus.b, 255); SDL_RenderFillRect(ren, &cursor); }
            for (int i = 0; i < (int)btList.size() && i < 7; i++) {
                bool foc = (i == btIdx);
                SDL_Rect row = { marginX, listY + i * 64, W - marginX * 2, rowH };
                if (!foc) { SDL_SetRenderDrawColor(ren, cCard.r, cCard.g, cCard.b, 255); SDL_RenderFillRect(ren, &row); }
                drawText(ren, fCard, btList[i].name, row.x + 22, row.y + 7, foc ? cTextInv : cText);
                drawText(ren, fSub, btList[i].mac, row.x + 22, row.y + 31, foc ? cTextInv : cMuted);
                drawText(ren, fSub, btList[i].connected ? "Подключено" : "Сопрячь", row.x + row.w - 135, row.y + 18, foc ? cTextInv : (btList[i].connected ? cGreen : cAccent));
            }
            drawText(ren, fSub, "OK — выбрать • Назад — выход", marginX, H - 48, cMuted);
        }

        if (oskActive) {
            SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren, 8, 10, 14, 230);
            SDL_Rect dim = { 0, 0, W, H };
            SDL_RenderFillRect(ren, &dim);

            int kw = 840, kh = 440;
            SDL_Rect box = { (W - kw) / 2, (H - kh) / 2, kw, kh };
            SDL_SetRenderDrawColor(ren, 24, 28, 35, 255);
            SDL_RenderFillRect(ren, &box);

            drawText(ren, fCard, oskTitle, box.x + 24, box.y + 18, cText);
            SDL_Rect input = { box.x + 24, box.y + 52, kw - 48, 42 };
            SDL_SetRenderDrawColor(ren, 14, 17, 22, 255);
            SDL_RenderFillRect(ren, &input);
            drawText(ren, fCard, oskBuffer + "_", input.x + 14, input.y + 9, cAccent);

            int startY = box.y + 112;
            for (int r = 0; r < (int)oskKeys.size(); r++) {
                int cols = (int)oskKeys[r].size();
                int cellW = (kw - 48 - (cols - 1) * 6) / cols;
                int cellH = 38;
                for (int c = 0; c < cols; c++) {
                    bool foc = (r == oskRow && c == oskCol);
                    SDL_Rect cell = { box.x + 24 + c * (cellW + 6), startY + r * (cellH + 6), cellW, cellH };
                    SDL_SetRenderDrawColor(ren, foc ? 240 : 36, foc ? 243 : 42, foc ? 248 : 52, 255);
                    SDL_RenderFillRect(ren, &cell);
                    drawTextCentered(ren, fSub, oskKeys[r][c], cell.x + cellW / 2, cell.y + 10, foc ? cTextInv : cText);
                }
            }
        }

        if (!toastMsg.empty() && SDL_GetTicks() < toastTimer) {
            int tw = 440, th = 42;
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
