#!/bin/bash
set -e

# 1. Прячем текстовые логи консоли и ядра
> /etc/issue
> /etc/issue.net
> /etc/motd
touch /root/.hushlogin

sed -i 's/ro quiet.*/ro quiet loglevel=0 systemd.show_status=false vt.global_cursor_default=0/' /etc/default/grub
update-grub

# 2. Создаём графическую заставку с логотипом MyTV и пингвином Linux
cat << 'EOF' > /opt/tv-os/boot_splash.cpp
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <cmath>
#include <string>

void fillCircle(SDL_Renderer* r, int cx, int cy, int rad, SDL_Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    for (int dy = -rad; dy <= rad; dy++) {
        int dx = (int)std::sqrt(rad * rad - dy * dy);
        SDL_RenderDrawLine(r, cx - dx, cy + dy, cx + dx, cy + dy);
    }
}

void drawText(SDL_Renderer* r, TTF_Font* f, const std::string& t, int x, int y, SDL_Color c) {
    if (!f || t.empty()) return;
    SDL_Surface* s = TTF_RenderUTF8_Blended(f, t.c_str(), c);
    if (!s) return;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(r, s);
    SDL_Rect dst = { x, y, s->w, s->h };
    SDL_RenderCopy(r, tex, nullptr, &dst);
    SDL_FreeSurface(s);
    SDL_DestroyTexture(tex);
}

// Рисуем пингвина Linux (Tux)
void drawPenguin(SDL_Renderer* r, int x, int y) {
    SDL_Color black = { 30, 34, 42, 255 };
    SDL_Color white = { 242, 245, 250, 255 };
    SDL_Color orange = { 245, 166, 35, 255 };

    // Тело и голова
    fillCircle(r, x, y + 6, 13, black);
    fillCircle(r, x, y - 9, 9, black);
    // Белое брюшко
    fillCircle(r, x, y + 7, 9, white);
    // Глаза
    fillCircle(r, x - 3, y - 11, 2, white);
    fillCircle(r, x + 3, y - 11, 2, white);
    // Клюв и лапки
    fillCircle(r, x, y - 7, 3, orange);
    fillCircle(r, x - 6, y + 18, 4, orange);
    fillCircle(r, x + 6, y + 18, 4, orange);
}

// Рисуем иконку ТВ со значком Play рядом с MyTV OS
void drawTvIcon(SDL_Renderer* r, int x, int y) {
    SDL_Color accent = { 56, 152, 236, 255 };
    SDL_Color inner  = { 20, 26, 36, 255 };
    SDL_Color white  = { 240, 243, 248, 255 };

    // Корпус экрана
    SDL_Rect frame = { x, y, 54, 38 };
    SDL_SetRenderDrawColor(r, accent.r, accent.g, accent.b, 255);
    SDL_RenderFillRect(r, &frame);

    SDL_Rect screen = { x + 4, y + 4, 46, 30 };
    SDL_SetRenderDrawColor(r, inner.r, inner.g, inner.b, 255);
    SDL_RenderFillRect(r, &screen);

    // Подставка ТВ
    SDL_Rect stand = { x + 17, y + 41, 20, 3 };
    SDL_SetRenderDrawColor(r, accent.r, accent.g, accent.b, 255);
    SDL_RenderFillRect(r, &stand);

    // Треугольник Play внутри экрана
    SDL_SetRenderDrawColor(r, white.r, white.g, white.b, 255);
    for (int i = 0; i < 12; i++) {
        SDL_RenderDrawLine(r, x + 22 + i, y + 13 + i / 2, x + 22 + i, y + 25 - i / 2);
    }
}

int main() {
    SDL_Init(SDL_INIT_VIDEO);
    TTF_Init();

    SDL_Window* win = SDL_CreateWindow("Boot", 0, 0, 1280, 720, SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    const char* fontPath = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
    TTF_Font* fBig = TTF_OpenFont(fontPath, 38);
    TTF_Font* fSub = TTF_OpenFont(fontPath, 16);

    int W, H;
    SDL_GetRendererOutputSize(ren, &W, &H);

    SDL_SetRenderDrawColor(ren, 12, 14, 18, 255);
    SDL_RenderClear(ren);

    // Центральный блок: Иконка ТВ + MyTV OS
    int centerX = W / 2 - 125;
    int centerY = H / 2 - 25;
    drawTvIcon(ren, centerX, centerY);
    drawText(ren, fBig, "MyTV OS", centerX + 70, centerY - 2, { 240, 243, 248, 255 });

    // Нижний блок: Пингвин + Powered by Linux
    int botX = W / 2 - 95;
    int botY = H - 75;
    drawPenguin(ren, botX, botY);
    drawText(ren, fSub, "Powered by Linux", botX + 24, botY - 8, { 138, 146, 162, 255 });

    SDL_RenderPresent(ren);
    SDL_Delay(2200);

    TTF_CloseFont(fBig);
    TTF_CloseFont(fSub);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    TTF_Quit();
    SDL_Quit();
    return 0;
}
EOF

g++ -O3 -s -std=c++17 /opt/tv-os/boot_splash.cpp -o /opt/tv-os/boot_splash -lSDL2 -lSDL2_ttf

# 3. Прописываем тихий запуск с заставкой при включении
cat << 'EOF' > /root/.profile
if [ -z "$DISPLAY" ] && [ "$(tty)" = "/dev/tty1" ]; then
    clear
    exec startx -- -keeptty >/dev/null 2>&1
fi
EOF

cat << 'EOF' > /root/.xinitrc
exec openbox &
if [ ! -f /opt/tv-os/.installed ]; then
    /opt/tv-os/installer
else
    /opt/tv-os/boot_splash
    /opt/tv-os/ota_check.sh &
    while true; do
        /opt/tv-os/tv_os
        sleep 0.5
    done
fi
EOF

echo "Готово! Перезагрузите ТВ для проверки заставки."
