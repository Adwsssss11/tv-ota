#include "common.h"
#include <algorithm>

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

    TTF_CloseFont(fLogo); TTF_CloseFont(fHead); TTF_CloseFont(fCard); TTF_CloseFont(fSub);
    SDL_DestroyRenderer(ren); SDL_DestroyWindow(win);
    TTF_Quit(); SDL_Quit();
    return 0;
}
