#!/bin/bash
set -e

# 1. Ставим Plymouth (системный экран загрузки) и Python PIL для генерации логотипа
apt-get update -qq && apt-get install -y -qq plymouth plymouth-themes python3-pil

# 2. Генерируем строгую заставку 1280x720 (MyTV OS по центру + пингвин и Powered by Linux снизу)
mkdir -p /usr/share/plymouth/themes/mytv
python3 - << 'EOF'
from PIL import Image, ImageDraw, ImageFont

W, H = 1280, 720
img = Image.new("RGB", (W, H), (12, 14, 18))
d = ImageDraw.Draw(img)

try:
    f_big = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 44)
    f_sub = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 18)
except:
    f_big = f_sub = ImageFont.load_default()

# Иконка ТВ со значком Play по центру
cx, cy = W // 2 - 140, H // 2 - 25
d.rectangle([cx, cy, cx + 56, cy + 40], fill=(56, 152, 236))
d.rectangle([cx + 4, cy + 4, cx + 52, cy + 36], fill=(18, 22, 30))
d.rectangle([cx + 18, cy + 43, cx + 38, cy + 46], fill=(56, 152, 236))
d.polygon([(cx + 23, cy + 13), (cx + 23, cy + 27), (cx + 35, cy + 20)], fill=(240, 243, 248))
d.text((cx + 72, cy - 4), "MyTV OS", fill=(240, 243, 248), font=f_big)

# Пингвин Tux и надпись Powered by Linux снизу
bx, by = W // 2 - 105, H - 70
d.ellipse([bx - 13, by - 7, bx + 13, by + 19], fill=(32, 36, 44))
d.ellipse([bx - 9, by - 18, bx + 9, by], fill=(32, 36, 44))
d.ellipse([bx - 9, by - 2, bx + 9, by + 16], fill=(242, 245, 250))
d.ellipse([bx - 4, by - 13, bx - 1, by - 10], fill=(242, 245, 250))
d.ellipse([bx + 1, by - 13, bx + 4, by - 10], fill=(242, 245, 250))
d.polygon([(bx - 4, by - 8), (bx + 4, by - 8), (bx, by - 4)], fill=(245, 166, 35))
d.ellipse([bx - 10, by + 15, bx - 2, by + 20], fill=(245, 166, 35))
d.ellipse([bx + 2, by + 15, bx + 10, by + 20], fill=(245, 166, 35))
d.text((bx + 24, by - 8), "Powered by Linux", fill=(138, 146, 162), font=f_sub)

img.save("/usr/share/plymouth/themes/mytv/splash.png")
EOF

# 3. Создаём тему Plymouth
cat << 'EOF' > /usr/share/plymouth/themes/mytv/mytv.plymouth
[Plymouth Theme]
Name=MyTV Boot
Description=MyTV OS Splash
ModuleName=script

[script]
ImageDir=/usr/share/plymouth/themes/mytv
ScriptFile=/usr/share/plymouth/themes/mytv/mytv.script
EOF

cat << 'EOF' > /usr/share/plymouth/themes/mytv/mytv.script
wallpaper_image = Image("splash.png");
screen_width = Window.GetWidth();
screen_height = Window.GetHeight();
resized_wallpaper_image = wallpaper_image.Scale(screen_width, screen_height);
wallpaper_sprite = Sprite(resized_wallpaper_image);
wallpaper_sprite.SetZ(-100);
EOF

plymouth-set-default-theme -R mytv

# 4. Включаем фреймбуфер и splash в GRUB, полностью глушим текстовую консоль
sed -i 's/^GRUB_CMDLINE_LINUX_DEFAULT=.*/GRUB_CMDLINE_LINUX_DEFAULT="quiet splash loglevel=0 systemd.show_status=false vt.global_cursor_default=0"/' /etc/default/grub
grep -q "GRUB_GFXPAYLOAD_LINUX" /etc/default/grub || echo 'GRUB_GFXPAYLOAD_LINUX=1280x720x32' >> /etc/default/grub
update-grub

# 5. Прячем мигание консоли перед стартом X11
cat << 'EOF' > /root/.profile
if [ -z "$DISPLAY" ] && [ "$(tty)" = "/dev/tty1" ]; then
    exec startx -- -keeptty >/dev/null 2>&1
fi
EOF

cat << 'EOF' > /root/.xinitrc
exec openbox &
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

echo "Готово! Теперь заставка будет висеть с первой секунды поверх консоли."
