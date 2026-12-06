#!/bin/bash
set -e

echo "=== Начинаем сборку загрузочного ISO-образа MyTV OS 2.0 ==="
mkdir -p iso_build && cd iso_build

# Инициализируем конфигурацию Debian 12 (Bookworm) x86_64
lb config \
  --architecture amd64 \
  --distribution bookworm \
  --binary-images iso-hybrid \
  --bootappend-live "boot=live components quiet splash loglevel=0 vt.global_cursor_default=0" \
  --archive-areas "main contrib non-free-firmware"

# Список пакетов, которые сразу будут вшиты в ISO
mkdir -p config/package-lists
cat << 'EOF' > config/package-lists/mytv.list.chroot
xorg
openbox
libsdl2-2.0-0
libsdl2-ttf-2.0-0
network-manager
bluez
pulseaudio
curl
vlc
chromium
plymouth
plymouth-themes
psmisc
sudo
EOF

# Копируем скомпилированный бинарник tv_os и версию внутрь будущего ISO
mkdir -p config/includes.chroot/opt/tv-os
cp ../tv_os config/includes.chroot/opt/tv-os/tv_os
cp ../version.txt config/includes.chroot/opt/tv-os/version.txt
chmod +x config/includes.chroot/opt/tv-os/tv_os

# Вшиваем скрипт проверки обновлений (ota_check.sh)
cat << 'EOF' > config/includes.chroot/opt/tv-os/ota_check.sh
#!/bin/bash
REMOTE_VER=$(curl -fsSL "https://github.com" | tr -d "\r\n ")
LOCAL_VER=$(cat /opt/tv-os/version.txt 2>/dev/null | tr -d "\r\n ")
if [ -n "$REMOTE_VER" ] && [ "$REMOTE_VER" != "$LOCAL_VER" ]; then
    echo "$REMOTE_VER" > /opt/tv-os/.update_available
else
    rm -f /opt/tv-os/.update_available
fi
EOF

# Вшиваем скрипт загрузки обновлений с реальными процентами (ota_update.sh)
cat << 'EOF' > config/includes.chroot/opt/tv-os/ota_update.sh
#!/bin/bash
echo "0" > /tmp/ota_progress
(
  curl -fL "https://github.com" -o /opt/tv-os/tv_os.new 2>&1 | \
  tr "\r" "\n" | awk '{for(i=1;i<=NF;i++) if($i ~ /^[0-9.]+%$/) {gsub(/%/,"",$i); print int($i) > "/tmp/ota_progress"; fflush()}}'
  chmod +x /opt/tv-os/tv_os.new
  mv -f /opt/tv-os/tv_os.new /opt/tv-os/tv_os
  curl -fsSL "https://github.com" -o /opt/tv-os/version.txt
  rm -f /opt/tv-os/.update_available
  echo "100" > /tmp/ota_progress
) >/dev/null 2>&1 &
EOF
chmod +x config/includes.chroot/opt/tv-os/ota_*.sh

# Отключаем пищалку BIOS/PC Speaker
mkdir -p config/includes.chroot/etc/modprobe.d
echo "blacklist pcspkr" > config/includes.chroot/etc/modprobe.d/nobeep.conf

# Настраиваем автовход пользователя user и запуск оболочки MyTV в цикле
mkdir -p config/includes.chroot/etc/systemd/system/getty@tty1.service.d
cat << 'EOF' > config/includes.chroot/etc/systemd/system/getty@tty1.service.d/autologin.conf
[Service]
ExecStart=
ExecStart=-/sbin/agetty --autologin user --noclear %I $TERM
EOF

mkdir -p config/includes.chroot/etc/skel
cat << 'EOF' > config/includes.chroot/etc/skel/.bash_profile
if [ -z "$DISPLAY" ] && [ "$(tty)" = "/dev/tty1" ]; then
    exec startx
fi
EOF

cat << 'EOF' > config/includes.chroot/etc/skel/.xinitrc
#!/bin/bash
sudo plymouth quit 2>/dev/null || true
xset s off -dpms
openbox &
while true; do
    /opt/tv-os/tv_os
    sleep 1
done
EOF
chmod +x config/includes.chroot/etc/skel/.xinitrc

# Хук внутри chroot: ставим заставку Plymouth и права sudo без пароля
mkdir -p config/hooks/live
cat << 'EOF' > config/hooks/live/01-setup-mytv.hook.chroot
#!/bin/bash
plymouth-set-default-theme -R spinner || true
echo "user ALL=(ALL) NOPASSWD: ALL" > /etc/sudoers.d/mytv-user
chmod 440 /etc/sudoers.d/mytv-user
EOF
chmod +x config/hooks/live/01-setup-mytv.hook.chroot

# Запускаем сборку ISO
sudo lb build
mv live-image-amd64.hybrid.iso ../mytvos.iso
echo "=== ISO-образ mytvos.iso успешно собран! ==="
