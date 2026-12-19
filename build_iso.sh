#!/bin/bash
set -e

U="https://github.com/Adwsssss11/tv-ota/releases/download/latest"
MIRROR="https://deb.debian.org/debian"

apt-get update -qq && apt-get install -y -qq isolinux syslinux-common syslinux-utils grub-pc-bin xorriso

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
  --bootappend-live "boot=live components username=root quiet splash rootdelay=5 loglevel=0 systemd.show_status=false vt.global_cursor_default=0" \
  --archive-areas "main contrib non-free-firmware"
echo "linux-image-amd64 live-boot systemd-sysv xorg xinit dbus-x11 xserver-xorg-video-all xserver-xorg-input-all openbox xterm libsdl2-2.0-0 libsdl2-ttf-2.0-0 fonts-dejavu-core pulseaudio network-manager bluez curl wget parted dosfstools grub-pc grub2-common squashfs-tools vlc chromium xdg-utils plymouth plymouth-themes python3-pil psmisc g++ isolinux syslinux-common syslinux-utils" > config/package-lists/tv.list.chroot

mkdir -p config/includes.chroot/opt/tv-os config/includes.chroot/root/.config/openbox config/includes.chroot/etc/systemd/system/getty@tty1.service.d config/includes.chroot/etc/modprobe.d config/hooks/live config/includes.binary/isolinux

echo "blacklist pcspkr" > config/includes.chroot/etc/modprobe.d/nobeep.conf

cat << 'EOF' > config/includes.binary/isolinux/isolinux.cfg
DEFAULT mytv
TIMEOUT 10
PROMPT 0

LABEL mytv
  MENU LABEL MyTV OS (Start / Install)
  KERNEL /live/vmlinuz
  APPEND initrd=/live/initrd.img boot=live components username=root quiet splash rootdelay=5 loglevel=0 systemd.show_status=false vt.global_cursor_default=0
EOF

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
echo "linux-image-amd64 live-boot systemd-sysv xorg xinit dbus-x11 xserver-xorg-video-all xserver-xorg-input-all openbox xterm libsdl2-2.0-0 libsdl2-ttf-2.0-0 fonts-dejavu-core pulseaudio network-manager bluez curl wget parted dosfstools grub-pc grub2-common squashfs-tools vlc chromium xdg-utils plymouth plymouth-themes python3-pil psmisc g++ isolinux syslinux-common syslinux-utils" > config/package-lists/tv.list.chroot

mkdir -p config/includes.chroot/opt/tv-os config/includes.chroot/root/.config/openbox config/includes.chroot/etc/systemd/system/getty@tty1.service.d config/includes.chroot/etc/modprobe.d config/hooks/live config/includes.binary/isolinux

echo "blacklist pcspkr" > config/includes.chroot/etc/modprobe.d/nobeep.conf

cat << 'EOF' > config/includes.binary/isolinux/isolinux.cfg
DEFAULT mytv
TIMEOUT 10
PROMPT 0

LABEL mytv
  MENU LABEL MyTV OS (Start / Install)
  KERNEL /live/vmlinuz
  APPEND initrd=/live/initrd.img boot=live components username=root quiet splash rootdelay=5 loglevel=0 systemd.show_status=false vt.global_cursor_default=0
EOF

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
cat << 'EOF' > config/includes.chroot/opt/tv-os/do_install.sh
#!/bin/bash
set -e
ACTION=$1
TARGET=$2

set_prog() {
    echo "$1|$2" > /tmp/install_progress
}

get_parent_disk() {
    local dev="$1"
    if [[ "$dev" == *"nvme"* ]] || [[ "$dev" == *"mmcblk"* ]]; then
        echo "$dev" | sed -E 's/p[0-9]+$//'
    else
        echo "$dev" | sed -E 's/[0-9]+$//'
    fi
}

if [ "$ACTION" = "delete" ]; then
    DISK=$(get_parent_disk "$TARGET")
    PARTNUM=$(echo "$TARGET" | grep -oE '[0-9]+$' || true)
    if [ -n "$PARTNUM" ] && [ "$TARGET" != "$DISK" ]; then
        wipefs -a "$TARGET" >/dev/null 2>&1 || true
        parted -s "$DISK" rm "$PARTNUM" >/dev/null 2>&1 || true
    else
        wipefs -a "$DISK" >/dev/null 2>&1 || true
        parted -s "$DISK" mklabel msdos >/dev/null 2>&1 || true
    fi
    partprobe "$DISK" >/dev/null 2>&1 || true
    exit 0
fi

if [ "$ACTION" = "format" ]; then
    DISK=$(get_parent_disk "$TARGET")
    if [ "$TARGET" = "$DISK" ]; then
        wipefs -a "$DISK" >/dev/null 2>&1 || true
        parted -s "$DISK" mklabel msdos
        parted -s "$DISK" mkpart primary ext4 1MiB 100%
        parted -s "$DISK" set 1 boot on
        partprobe "$DISK" >/dev/null 2>&1 || true
        TARGET="${DISK}1"
        [[ "$DISK" == *"nvme"* ]] && TARGET="${DISK}p1"
    fi
    mkfs.ext4 -F "$TARGET" >/dev/null 2>&1
    exit 0
fi

if [ "$ACTION" = "create" ]; then
    DISK=$(get_parent_disk "$TARGET")
    parted -s "$DISK" print >/dev/null 2>&1 || parted -s "$DISK" mklabel msdos
    parted -s "$DISK" mkpart primary ext4 1MiB 100% >/dev/null 2>&1 || true
    partprobe "$DISK" >/dev/null 2>&1 || true
    sleep 1
    NEWPART=$(lsblk -lnpo NAME "$DISK" | tail -n 1)
    [ -n "$NEWPART" ] && [ "$NEWPART" != "$DISK" ] && mkfs.ext4 -F "$NEWPART" >/dev/null 2>&1
    exit 0
fi
EOF

cat << 'EOF' >> config/includes.chroot/opt/tv-os/do_install.sh

DISK=$(get_parent_disk "$TARGET")
PART="$TARGET"

set_prog 5 "Подготовка раздела $PART..."
if [ "$PART" = "$DISK" ]; then
    wipefs -a "$DISK" >/dev/null 2>&1 || true
    parted -s "$DISK" mklabel msdos
    parted -s "$DISK" mkpart primary ext4 1MiB 100%
    parted -s "$DISK" set 1 boot on
    partprobe "$DISK" >/dev/null 2>&1 || true
    PART="${DISK}1"
    [[ "$DISK" == *"nvme"* ]] && PART="${DISK}p1"
    mkfs.ext4 -F "$PART" >/dev/null 2>&1
else
    FSTYPE=$(blkid -s TYPE -o value "$PART" 2>/dev/null || true)
    if [ "$FSTYPE" != "ext4" ]; then
        mkfs.ext4 -F "$PART" >/dev/null 2>&1
    fi
fi

set_prog 15 "Монтирование целевого раздела..."
mkdir -p /mnt/target
mount "$PART" /mnt/target

unsquashfs -f -d /mnt/target /run/live/medium/live/filesystem.squashfs >/dev/null 2>&1 &
PID=$!
PCT=15
while kill -0 $PID 2>/dev/null; do
    if [ $PCT -lt 82 ]; then
        PCT=$((PCT + 2))
        set_prog $PCT "Распаковка системных файлов MyTV OS..."
    fi
    sleep 1
done
wait $PID

set_prog 88 "Настройка окружения и заставки..."
chroot /mnt/target apt-get clean
rm -rf /mnt/target/var/lib/apt/lists/* /mnt/target/tmp/*

UUID=$(blkid -s UUID -o value "$PART")
echo "UUID=$UUID / ext4 defaults,noatime 0 1" > /mnt/target/etc/fstab
mkdir -p /mnt/target/home/tvuser/storage/{Movies,Music,Downloads}
touch /mnt/target/opt/tv-os/.installed

set_prog 94 "Установка загрузчика и темы Plymouth..."
for d in dev proc sys run; do mount --bind /$d /mnt/target/$d; done
sed -i 's/^GRUB_TIMEOUT=.*/GRUB_TIMEOUT=0/' /mnt/target/etc/default/grub
sed -i 's/^GRUB_CMDLINE_LINUX_DEFAULT=.*/GRUB_CMDLINE_LINUX_DEFAULT="quiet splash rootdelay=5 loglevel=0 systemd.show_status=false vt.global_cursor_default=0"/' /mnt/target/etc/default/grub
grep -q "GRUB_TIMEOUT_STYLE" /mnt/target/etc/default/grub || echo 'GRUB_TIMEOUT_STYLE=hidden' >> /mnt/target/etc/default/grub
grep -q "GRUB_GFXPAYLOAD_LINUX" /mnt/target/etc/default/grub || echo 'GRUB_GFXPAYLOAD_LINUX=1280x720x32' >> /mnt/target/etc/default/grub
chroot /mnt/target plymouth-set-default-theme -R mytv 2>/dev/null || true
chroot /mnt/target grub-install --target=i386-pc --recheck --force "$DISK" >/dev/null 2>&1
chroot /mnt/target update-grub >/dev/null 2>&1
sync

set_prog 100 "Установка завершена!"
EOF
chmod +x config/includes.chroot/opt/tv-os/do_install.sh

# Подключаем твою фирменную заставку из patch_boot.sh в сборку Live-системы
cp "$GITHUB_WORKSPACE/patch_boot.sh" config/hooks/live/01-plymouth.hook.chroot
sed -i 's/apt-get update/# apt-get update/' config/hooks/live/01-plymouth.hook.chroot
sed -i 's/update-grub/update-grub 2>\/dev\/null || true/' config/hooks/live/01-plymouth.hook.chroot
chmod +x config/hooks/live/01-plymouth.hook.chroot

cat << 'EOF' > installer.cpp
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <cstdio>
#include <cstdlib>

struct PartRow {
    std::string dev;
    std::string name;
    std::string totalSize;
    std::string fsInfo;
    std::string partType;
};

std::vector<PartRow> scanPartitions() {
    std::vector<PartRow> rows;
    FILE* p = popen("lsblk -lnpo NAME,SIZE,FSTYPE,TYPE,LABEL 2>/dev/null | grep -E '/dev/(sd|nvme|vd|hd)'", "r");
    if (!p) return rows;
    char buf[512];
    int diskNum = -1, partNum = 0;
    while (fgets(buf, sizeof(buf), p)) {
        std::string line(buf);
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
        std::istringstream ss(line);
        std::string dev, size, fstype, type, label;
        ss >> dev >> size >> fstype >> type;
        std::getline(ss, label);
        while (!label.empty() && label.front() == ' ') label.erase(label.begin());

        if (type == "disk") {
            diskNum++;
            partNum = 0;
            rows.push_back({ dev, "Диск " + std::to_string(diskNum) + " (" + dev + ")", size, "Весь диск", "Накопитель" });
        } else if (type == "part") {
            partNum++;
            std::string title = "  Диск " + std::to_string(diskNum) + " Раздел " + std::to_string(partNum);
            if (!label.empty()) title += ": " + label;
            std::string fsStr = fstype.empty() ? "Не размечен" : fstype;
            rows.push_back({ dev, title, size, fsStr, "Основной" });
        }
    }
    pclose(p);
    return rows;
}

void drawText(SDL_Renderer* r, TTF_Font* f, const std::string& t, int x, int y, SDL_Color c) {
    if (t.empty() || !f) return;
    SDL_Surface* s = TTF_RenderUTF8_Blended(f, t.c_str(), c);
    if (!s) return;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(r, s);
    SDL_Rect dst = { x, y, s->w, s->h };
    SDL_RenderCopy(r, tex, nullptr, &dst);
    SDL_FreeSurface(s); SDL_DestroyTexture(tex);
}

void drawTextCenter(SDL_Renderer* r, TTF_Font* f, const std::string& t, int cx, int y, SDL_Color c) {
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
    return (pct < 0) ? 0 : (pct > 100 ? 100 : pct);
}

int main() {
    int q = system("plymouth quit 2>/dev/null || true"); (void)q;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "2");
    SDL_Init(SDL_INIT_VIDEO); TTF_Init();

    SDL_Window* win = SDL_CreateWindow("Установка MyTV OS", 0, 0, 1280, 720, SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    TTF_Font* h1 = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 26);
    TTF_Font* p  = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 17);
    TTF_Font* sm = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 15);

    std::vector<PartRow> rows = scanPartitions();
    int step = 0; // 0-таблица разделов, 1-прогресс установки, 2-завершено
    int selRow = 0, selBtn = 4; // 0-Обновить, 1-Удалить, 2-Форматировать, 3-Создать, 4-Далее
    int targetPct = 0;
    float smoothPct = 0.0f;
    bool started = false, running = true;
    std::string statusNote, stageText = "Подготовка...";
    SDL_Event e;

    auto runDiskAction = [&](int btn) {
        if (rows.empty() && btn != 0) return;
        std::string dev = rows.empty() ? "" : rows[selRow].dev;
        if (btn == 0) {
            rows = scanPartitions();
            selRow = 0;
            statusNote = "Список разделов обновлён.";
        } else if (btn == 1) {
            int r = system(("/opt/tv-os/do_install.sh delete " + dev).c_str()); (void)r;
            rows = scanPartitions();
            if (selRow >= (int)rows.size()) selRow = std::max(0, (int)rows.size() - 1);
            statusNote = "Выбранный раздел или диск очищен.";
        } else if (btn == 2) {
            int r = system(("/opt/tv-os/do_install.sh format " + dev).c_str()); (void)r;
            rows = scanPartitions();
            statusNote = "Раздел отформатирован в ext4.";
        } else if (btn == 3) {
            int r = system(("/opt/tv-os/do_install.sh create " + dev).c_str()); (void)r;
            rows = scanPartitions();
            statusNote = "Новый раздел создан и отформатирован.";
        } else if (btn == 4) {
            step = 1;
        }
    };

    while (running) {
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = false;
            if (e.type == SDL_KEYDOWN) {
                SDL_Keycode k = e.key.keysym.sym;
                if (step == 0) {
                    if (k == SDLK_UP && selRow > 0) selRow--;
                    if (k == SDLK_DOWN && selRow < (int)rows.size() - 1) selRow++;
                    if (k == SDLK_LEFT) selBtn = (selBtn + 4) % 5;
                    if (k == SDLK_RIGHT) selBtn = (selBtn + 1) % 5;
                    if (k == SDLK_RETURN || k == SDLK_KP_ENTER) runDiskAction(selBtn);
                } else if (step == 2 && (k == SDLK_RETURN || k == SDLK_KP_ENTER)) {
                    int r = system("reboot"); (void)r;
                }
            }
        }


        SDL_SetRenderDrawColor(ren, 16, 76, 138, 255); SDL_RenderClear(ren);
        int W, H; SDL_GetRendererOutputSize(ren, &W, &H);
        SDL_Rect box = { (W - 860) / 2, (H - 540) / 2, 860, 540 };
        SDL_SetRenderDrawColor(ren, 248, 249, 251, 255); SDL_RenderFillRect(ren, &box);
        int bx = box.x + 36, by = box.y + 30;
        SDL_Color dark = { 28, 30, 35, 255 }, gray = { 95, 105, 118, 255 }, blue = { 0, 102, 190, 255 }, white = { 255, 255, 255, 255 };

        if (step == 0) {
            drawText(ren, h1, "Где вы хотите установить MyTV OS?", bx, by, blue);

            SDL_Rect tbl = { bx, by + 52, 788, 290 };
            SDL_SetRenderDrawColor(ren, 255, 255, 255, 255); SDL_RenderFillRect(ren, &tbl);
            SDL_SetRenderDrawColor(ren, 195, 202, 212, 255); SDL_RenderDrawRect(ren, &tbl);

            SDL_Rect hdr = { bx + 1, by + 53, 786, 34 };
            SDL_SetRenderDrawColor(ren, 238, 241, 246, 255); SDL_RenderFillRect(ren, &hdr);
            drawText(ren, sm, "Имя", bx + 16, by + 61, dark);
            drawText(ren, sm, "Общий размер", bx + 380, by + 61, dark);
            drawText(ren, sm, "Файловая система", bx + 525, by + 61, dark);
            drawText(ren, sm, "Тип", bx + 685, by + 61, dark);

            int maxVis = 6, start = (selRow >= maxVis) ? (selRow - maxVis + 1) : 0;
            for (int i = start; i < (int)rows.size() && i < start + maxVis; ++i) {
                int ry = by + 90 + (i - start) * 40;
                if (i == selRow) {
                    SDL_Rect rsel = { bx + 2, ry, 784, 38 };
                    SDL_SetRenderDrawColor(ren, 204, 228, 252, 255); SDL_RenderFillRect(ren, &rsel);
                }
                drawText(ren, p, rows[i].name, bx + 16, ry + 8, dark);
                drawText(ren, p, rows[i].totalSize, bx + 380, ry + 8, dark);
                drawText(ren, p, rows[i].fsInfo, bx + 525, ry + 8, dark);
                drawText(ren, p, rows[i].partType, bx + 685, ry + 8, dark);
            }

            std::vector<std::string> tools = { "Обновить", "Удалить", "Форматировать", "Создать" };
            for (int b = 0; b < 4; ++b) {
                SDL_Rect tb = { bx + b * 165, by + 358, 155, 36 };
                SDL_SetRenderDrawColor(ren, selBtn == b ? 0 : 232, selBtn == b ? 118 : 236, selBtn == b ? 212 : 242, 255);
                SDL_RenderFillRect(ren, &tb);
                drawTextCenter(ren, sm, tools[b], tb.x + 77, tb.y + 9, selBtn == b ? white : dark);
            }

            SDL_Rect nextBtn = { bx + 638, by + 435, 150, 42 };
            SDL_SetRenderDrawColor(ren, selBtn == 4 ? 0 : 210, selBtn == 4 ? 118 : 218, selBtn == 4 ? 212 : 228, 255);
            SDL_RenderFillRect(ren, &nextBtn);
            drawTextCenter(ren, p, "Далее", nextBtn.x + 75, nextBtn.y + 10, selBtn == 4 ? white : dark);

            if (!statusNote.empty()) drawText(ren, sm, statusNote, bx, by + 406, { 18, 135, 65, 255 });
            drawText(ren, sm, "Раздел: вверх и вниз • Действие: влево и вправо • Выполнить: подтвердить", bx, by + 448, gray);
        } else if (step == 1) {
            if (!started) {
                started = true;
                int q1 = system("echo '2|Инициализация установщика...' > /tmp/install_progress"); (void)q1;
                int q2 = system(("/opt/tv-os/do_install.sh install " + rows[selRow].dev + " &").c_str()); (void)q2;
            }
            targetPct = readProgress(stageText);
            smoothPct += (targetPct - smoothPct) * 0.12f;
            if (targetPct == 100 && smoothPct > 99.4f) smoothPct = 100.0f;
            int dispPct = (int)(smoothPct + 0.5f);

            drawText(ren, h1, "Установка MyTV OS...", bx, by + 20, blue);
            drawText(ren, p, stageText, bx, by + 85, dark);
            drawText(ren, sm, "Не выключайте питание до завершения процесса.", bx, by + 125, gray);

            SDL_Rect barBg = { bx, by + 210, 788, 36 };
            SDL_SetRenderDrawColor(ren, 224, 228, 234, 255); SDL_RenderFillRect(ren, &barBg);
            int fillW = (int)(788.0f * (smoothPct / 100.0f));
            if (fillW > 0) {
                SDL_Rect barFill = { bx, by + 210, fillW, 36 };
                SDL_SetRenderDrawColor(ren, 0, 118, 212, 255); SDL_RenderFillRect(ren, &barFill);
            }
            drawTextCenter(ren, p, std::to_string(dispPct) + "%", bx + 394, by + 216, (dispPct > 52) ? white : dark);

            if (dispPct >= 100) { SDL_Delay(400); step = 2; }
        } else if (step == 2) {
            drawText(ren, h1, "MyTV OS успешно установлена", bx, by + 20, { 18, 135, 65, 255 });
            drawText(ren, p, "Система готова к первому запуску.", bx, by + 85, dark);
            drawText(ren, sm, "Перед перезагрузкой извлеките установочную флешку или диск.", bx, by + 125, gray);
            SDL_Rect btn = { bx + 548, by + 420, 240, 48 };
            SDL_SetRenderDrawColor(ren, 18, 135, 65, 255); SDL_RenderFillRect(ren, &btn);
            drawTextCenter(ren, p, "Перезагрузить", btn.x + 120, btn.y + 13, white);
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
    SDL_RENDER_DRIVER=software /opt/tv-os/installer
else
    /opt/tv-os/ota_check.sh &
    while true; do
        SDL_RENDER_DRIVER=software /opt/tv-os/tv_os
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
    exec startx -- -keeptty >/tmp/xorg.log 2>&1
fi
EOF
mkdir -p config/includes.binary/boot/grub
cp /usr/lib/ISOLINUX/isolinux.bin config/includes.binary/isolinux/ 2>/dev/null || true
cp /usr/lib/syslinux/modules/bios/*.c32 config/includes.binary/isolinux/ 2>/dev/null || true
cp config/includes.binary/isolinux/isolinux.cfg config/includes.binary/isolinux/syslinux.cfg

cat << 'EOF' > config/includes.binary/boot/grub/grub.cfg
set timeout=1
set default=0
menuentry "MyTV OS" {
    linux /live/vmlinuz boot=live components username=root quiet splash rootdelay=5 loglevel=0 systemd.show_status=false vt.global_cursor_default=0
    initrd /live/initrd.img
}
EOF

sed -i 's|/Contents-${LB_ARCHITECTURES}.gz|/main/Contents-${LB_ARCHITECTURES}.gz|g' /usr/lib/live/build/* 2>/dev/null || true

lb build
cp *.iso "$GITHUB_WORKSPACE/mytvos.iso"
echo "=== ОБРАЗ mytvos.iso УСПЕШНО СОБРАН! ==="
