#!/bin/bash
set -e

U="https://github.com/Adwsssss11/tv-ota/releases/download/latest"
MIRROR="http://deb.debian.org/debian"

apt-get update -qq && apt-get install -y -qq isolinux syslinux-common syslinux-utils

rm -rf ~/mytvos-final && mkdir -p ~/mytvos-final && cd ~/mytvos-final

lb config \
  --mode debian \
  --architecture amd64 \
  --distribution bookworm \
  --linux-flavours "amd64" \
  --linux-packages "linux-image" \
  --security false \
  --apt-indices false \
  --zsync false \
  --mirror-bootstrap "$MIRROR" \
  --mirror-chroot "$MIRROR" \
  --mirror-binary "$MIRROR" \
  --binary-images iso-hybrid \
  --bootappend-live "boot=live components username=root quiet splash loglevel=0 vt.global_cursor_default=0" \
  --archive-areas "main contrib non-free-firmware"

echo "linux-image-amd64 live-boot systemd-sysv xorg xinit dbus-x11 xserver-xorg-video-all xserver-xorg-input-all openbox xterm libsdl2-2.0-0 libsdl2-ttf-2.0-0 fonts-dejavu-core pulseaudio network-manager bluez curl wget parted dosfstools grub-pc grub2-common squashfs-tools vlc chromium xdg-utils plymouth plymouth-themes psmisc g++ isolinux syslinux-common syslinux-utils" > config/package-lists/tv.list.chroot

mkdir -p config/includes.chroot/opt/tv-os config/includes.chroot/root/.config/openbox config/includes.chroot/etc/systemd/system/getty@tty1.service.d config/includes.chroot/etc/modprobe.d config/hooks/live

echo "blacklist pcspkr" > config/includes.chroot/etc/modprobe.d/nobeep.conf

cat << 'EOF' > config/includes.chroot/root/.config/openbox/rc.xml
<?xml version="1.0" encoding="UTF-8"?>
<openbox_config xmlns="http://openbox.org">
  <keyboard>
    <keybind key="XF86HomePage"><action name="Execute"><command>killall chromium vlc smplayer kodi 2>/dev/null || true</command></action></keybind>
    <keybind key="Home"><action name="Execute"><command>killall chromium vlc smplayer kodi 2>/dev/null || true</command></action></keybind>
    <keybind key="XF86Back"><action name="Close"/></keybind>
    <keybind key="XF86AudioRaiseVolume"><action name="Execute"><command>pactl set-sink-volume @DEFAULT_SINK@ +5%</command></action></keybind>
    <keybind key="XF86AudioLowerVolume"><action name="Execute"><command>pactl set-sink-volume @DEFAULT_SINK@ -5%</command></action></keybind>
    <keybind key="XF86AudioMute"><action name="Execute"><command>pactl set-sink-mute @DEFAULT_SINK@ toggle</command></action></keybind>
    <keybind key="XF86PowerOff"><action name="Execute"><command>poweroff</command></action></keybind>
  </keyboard>
  <applications>
    <application class="*">
      <decor>no</decor>
      <maximized>true</maximized>
      <fullscreen>yes</fullscreen>
    </application>
  </applications>
</openbox_config>
EOF

cat << EOF > config/includes.chroot/opt/tv-os/ota_check.sh
#!/bin/bash
URL="$U"
DIR="/opt/tv-os"

if ! ping -c 1 -W 2 8.8.8.8 >/dev/null 2>&1; then exit 0; fi

REMOTE_VER=\$(curl -fsSL --max-time 5 "\$URL/version.txt" | tr -d '[:space:]')
LOCAL_VER=\$(cat "\$DIR/version.txt" 2>/dev/null | tr -d '[:space:]')

if [ -n "\$REMOTE_VER" ] && [ "\$REMOTE_VER" != "\$LOCAL_VER" ] && [[ "\$REMOTE_VER" =~ ^[0-9.]+$ ]]; then
    echo "\$REMOTE_VER" > "\$DIR/.update_available"
else
    rm -f "\$DIR/.update_available"
fi
EOF
chmod +x config/includes.chroot/opt/tv-os/ota_check.sh

cat << EOF > config/includes.chroot/opt/tv-os/ota_update.sh
#!/bin/bash
URL="$U"
DIR="/opt/tv-os"

echo "0" > /tmp/ota_progress
(
  curl -fL "\$URL/tv_os" -o "\$DIR/tv_os.new" 2>&1 | \
  tr '\r' '\n' | awk '{for(i=1;i<=NF;i++) if(\$i ~ /^[0-9.]+%$/) {gsub(/%/,"",\$i); print int(\$i) > "/tmp/ota_progress"; fflush()}}'
  if [ -s "\$DIR/tv_os.new" ]; then
      chmod +x "\$DIR/tv_os.new"
      mv -f "\$DIR/tv_os.new" "\$DIR/tv_os"
      curl -fsSL "\$URL/version.txt" -o "\$DIR/version.txt"
      rm -f "\$DIR/.update_available"
  fi
  echo "100" > /tmp/ota_progress
) >/dev/null 2>&1 &
EOF
chmod +x config/includes.chroot/opt/tv-os/ota_update.sh
cat << 'EOF' > config/includes.chroot/opt/tv-os/do_install.sh
#!/bin/bash
set -e
MODE=$1

set_prog() {
    echo "$1|$2" > /tmp/install_progress
}

set_prog 5 "Разметка и форматирование накопителя..."
parted -s /dev/sda mklabel msdos
parted -s /dev/sda mkpart primary ext4 1MiB 100%
parted -s /dev/sda set 1 boot on
mkfs.ext4 -F /dev/sda1 >/dev/null 2>&1

set_prog 15 "Подготовка файловой системы..."
mkdir -p /mnt/target
mount /dev/sda1 /mnt/target

# Распаковка системы с плавным ростом процентов от 15% до 80%
unsquashfs -f -d /mnt/target /run/live/medium/live/filesystem.squashfs >/dev/null 2>&1 &
PID=$!
PCT=15
while kill -0 $PID 2>/dev/null; do
    if [ $PCT -lt 78 ]; then
        PCT=$((PCT + 2))
        set_prog $PCT "Распаковка системных файлов MyTV OS..."
    fi
    sleep 1
done
wait $PID

if [ "$MODE" = "net" ]; then
    set_prog 82 "Обновление системных пакетов по сети..."
    chroot /mnt/target apt-get update -qq && chroot /mnt/target apt-get upgrade -y -qq
fi

set_prog 88 "Очистка временных файлов..."
chroot /mnt/target apt-get clean
rm -rf /mnt/target/var/lib/apt/lists/* /mnt/target/tmp/*

echo "/dev/sda1 / ext4 defaults,noatime 0 1" > /mnt/target/etc/fstab
mkdir -p /mnt/target/home/tvuser/storage/{Movies,Music,Downloads}
touch /mnt/target/opt/tv-os/.installed

set_prog 94 "Установка и настройка загрузчика..."
for d in dev proc sys run; do mount --bind /$d /mnt/target/$d; done
sed -i 's/^GRUB_TIMEOUT=.*/GRUB_TIMEOUT=0/' /mnt/target/etc/default/grub
sed -i 's/^GRUB_CMDLINE_LINUX_DEFAULT=.*/GRUB_CMDLINE_LINUX_DEFAULT="quiet rootdelay=5"/' /mnt/target/etc/default/grub
grep -q "GRUB_TIMEOUT_STYLE" /mnt/target/etc/default/grub || echo 'GRUB_TIMEOUT_STYLE=hidden' >> /mnt/target/etc/default/grub
chroot /mnt/target grub-install --target=i386-pc --recheck --force /dev/sda >/dev/null 2>&1
chroot /mnt/target update-grub >/dev/null 2>&1
sync

set_prog 100 "Установка завершена!"
EOF
chmod +x config/includes.chroot/opt/tv-os/do_install.sh


cat << 'EOF' > installer.cpp
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <string>
#include <fstream>
#include <cstdlib>

void drawText(SDL_Renderer* r, TTF_Font* f, const std::string& t, int x, int y, SDL_Color c) {
    if (t.empty() || !f) return;
    SDL_Surface* s = TTF_RenderUTF8_Blended(f, t.c_str(), c);
    if (!s) return;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(r, s);
    SDL_Rect dst = { x, y, s->w, s->h };
    SDL_RenderCopy(r, tex, nullptr, &dst);
    SDL_FreeSurface(s); SDL_DestroyTexture(tex);
}

void drawTextCentered(SDL_Renderer* r, TTF_Font* f, const std::string& t, int cx, int y, SDL_Color c) {
    if (t.empty() || !f) return;
    SDL_Surface* s = TTF_RenderUTF8_Blended(f, t.c_str(), c);
    if (!s) return;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(r, s);
    SDL_Rect dst = { cx - s->w / 2, y, s->w, s->h };
    SDL_RenderCopy(r, tex, nullptr, &dst);
    SDL_FreeSurface(s); SDL_DestroyTexture(tex);
}

int readProgress(std::string& stageOut) {
    std::ifstream f("/tmp/install_progress");
    if (!f.is_open()) return 0;
    std::string line;
    std::getline(f, line);
    size_t pos = line.find('|');
    if (pos == std::string::npos) return 0;
    int pct = std::atoi(line.substr(0, pos).c_str());
    stageOut = line.substr(pos + 1);
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    return pct;
}

int main() {
    int q = system("plymouth quit 2>/dev/null || true"); (void)q;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "2");
    SDL_Init(SDL_INIT_VIDEO); TTF_Init();

    SDL_Window* win = SDL_CreateWindow("Установка MyTV OS", 0, 0, 1280, 720, SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    TTF_Font* h1 = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 28);
    TTF_Font* p  = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 18);
    TTF_Font* sm = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 15);

    int step = 0, targetPct = 0;
    float smoothPct = 0.0f, animY = 0.0f;
    bool netInstall = false, started = false, running = true;
    std::string stageText = "Подготовка к установке...";
    SDL_Event e;

    while (running) {
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = false;
            if (e.type == SDL_KEYDOWN) {
                if (step == 0) {
                    if (e.key.keysym.sym == SDLK_UP || e.key.keysym.sym == SDLK_DOWN) netInstall = !netInstall;
                    if (e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_KP_ENTER) step = 1;
                } else if (step == 2 && (e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_KP_ENTER)) {
                    int r = system("reboot"); (void)r;
                }
            }
        }

        animY += ((netInstall ? 70.0f : 0.0f) - animY) * 0.22f;
        SDL_SetRenderDrawColor(ren, 14, 72, 130, 255);
        SDL_RenderClear(ren);

        int W, H;
        SDL_GetRendererOutputSize(ren, &W, &H);
        SDL_Rect box = { (W - 740) / 2, (H - 460) / 2, 740, 460 };
        SDL_SetRenderDrawColor(ren, 248, 249, 251, 255);
        SDL_RenderFillRect(ren, &box);

        int bx = box.x + 45, by = box.y + 40;
        SDL_Color dark = { 28, 30, 35, 255 }, gray = { 105, 115, 128, 255 }, blue = { 0, 102, 190, 255 }, white = { 255, 255, 255, 255 };

        if (step == 0) {
            drawText(ren, h1, "Установка MyTV OS", bx, by, blue);
            drawText(ren, sm, "Целевой накопитель: Диск 0 (/dev/sda)", bx, by + 45, gray);
            drawText(ren, p, "Выберите режим установки:", bx, by + 95, dark);

            SDL_Rect opt1 = { bx, by + 135, 650, 58 }, opt2 = { bx, by + 205, 650, 58 };
            SDL_SetRenderDrawColor(ren, 236, 239, 244, 255);
            SDL_RenderFillRect(ren, &opt1); SDL_RenderFillRect(ren, &opt2);

            SDL_Rect sel = { bx, by + 135 + (int)animY, 650, 58 };
            SDL_SetRenderDrawColor(ren, 208, 230, 252, 255);
            SDL_RenderFillRect(ren, &sel);

            drawText(ren, p, "Стандартная установка (распаковка из образа)", bx + 20, by + 152, dark);
            drawText(ren, p, "Сетевая установка (распаковка и обновление пакетов)", bx + 20, by + 222, dark);

            SDL_Rect btn = { bx + 430, by + 320, 220, 48 };
            SDL_SetRenderDrawColor(ren, 0, 118, 212, 255);
            SDL_RenderFillRect(ren, &btn);
            drawText(ren, p, "Установить [Enter]", bx + 455, by + 333, white);
        } else if (step == 1) {
            if (!started) {
                started = true;
                int q1 = system("echo '2|Инициализация установщика...' > /tmp/install_progress"); (void)q1;
                std::string cmd = netInstall ? "/opt/tv-os/do_install.sh net &" : "/opt/tv-os/do_install.sh offline &";
                int q2 = system(cmd.c_str()); (void)q2;
            }

            targetPct = readProgress(stageText);
            smoothPct += (targetPct - smoothPct) * 0.12f;
            if (targetPct == 100 && smoothPct > 99.4f) smoothPct = 100.0f;
            int dispPct = (int)(smoothPct + 0.5f);

            drawText(ren, h1, "Установка MyTV OS...", bx, by, blue);
            drawText(ren, p, stageText, bx, by + 65, dark);
            drawText(ren, sm, "Пожалуйста, не выключайте питание устройства.", bx, by + 105, gray);

            SDL_Rect barBg = { bx, by + 175, 650, 32 };
            SDL_SetRenderDrawColor(ren, 224, 228, 234, 255);
            SDL_RenderFillRect(ren, &barBg);

            int fillW = (int)(650.0f * (smoothPct / 100.0f));
            if (fillW > 0) {
                SDL_Rect barFill = { bx, by + 175, fillW, 32 };
                SDL_SetRenderDrawColor(ren, 0, 118, 212, 255);
                SDL_RenderFillRect(ren, &barFill);
            }

            drawTextCentered(ren, p, std::to_string(dispPct) + "%", bx + 325, by + 180, (dispPct > 52) ? white : dark);

            if (dispPct >= 100) {
                SDL_Delay(400);
                step = 2;
            }
        } else if (step == 2) {
            drawText(ren, h1, "MyTV OS успешно установлена", bx, by, { 18, 135, 65, 255 });
            drawText(ren, p, "Система готова к работе. Нажмите Enter для перезагрузки.", bx, by + 65, dark);
            drawText(ren, sm, "Перед запуском извлеките установочную флешку или диск.", bx, by + 105, gray);

            SDL_Rect btn = { bx + 410, by + 320, 240, 48 };
            SDL_SetRenderDrawColor(ren, 18, 135, 65, 255);
            SDL_RenderFillRect(ren, &btn);
            drawText(ren, p, "Перезагрузить [Enter]", bx + 430, by + 333, white);
        }

        SDL_RenderPresent(ren);
    }
    return 0;
}
EOF

g++ -O3 -s -std=c++17 installer.cpp -o config/includes.chroot/opt/tv-os/installer -lSDL2 -lSDL2_ttf
cp "$GITHUB_WORKSPACE/tv_os" config/includes.chroot/opt/tv-os/tv_os
cp "$GITHUB_WORKSPACE/version.txt" config/includes.chroot/opt/tv-os/version.txt
chmod +x config/includes.chroot/opt/tv-os/tv_os

cat << 'EOF' > config/includes.chroot/root/.xinitrc
plymouth quit 2>/dev/null || true
xset s off -dpms
openbox &
if [ ! -f /opt/tv-os/.installed ]; then
    /opt/tv-os/installer
else
    /opt/tv-os/ota_check.sh &
    while true; do
        /opt/tv-os/tv_os
        sleep 0.5
    done
fi
EOF

cat << 'EOF' > config/includes.chroot/etc/systemd/system/getty@tty1.service.d/override.conf
[Service]
ExecStart=
ExecStart=-/sbin/agetty --autologin root --noclear %I $TERM
EOF

cat << 'EOF' > config/includes.chroot/root/.profile
if [ -z "$DISPLAY" ] && [ "$(tty)" = "/dev/tty1" ]; then
    startx >/tmp/xorg.log 2>&1
fi
EOF

# Хук этапа binary (выполняется прямо перед упаковкой isolinux!)
mkdir -p config/hooks/binary
cat << 'EOF' > config/hooks/binary/01-fix-isolinux.hook.binary
#!/bin/bash
mkdir -p chroot/root/isolinux /root/isolinux
find /usr chroot/usr -name "isolinux.bin" -exec cp -f {} chroot/root/isolinux/ \; -exec cp -f {} /root/isolinux/ \; 2>/dev/null || true
find /usr chroot/usr -name "*.c32" -exec cp -f {} chroot/root/isolinux/ \; -exec cp -f {} /root/isolinux/ \; 2>/dev/null || true
EOF
chmod +x config/hooks/binary/01-fix-isolinux.hook.binary

sudo sed -i 's|/Contents-${LB_ARCHITECTURES}.gz|/main/Contents-${LB_ARCHITECTURES}.gz|g' /usr/lib/live/build/* 2>/dev/null || true


lb build
cp *.iso "$GITHUB_WORKSPACE/mytvos.iso"
echo "=== ОБРАЗ mytvos.iso УСПЕШНО СОБРАН! ==="
