#!/bin/bash
set -e

apt-get update -qq && apt-get install -y -qq ca-certificates

cat << 'EOF' > /opt/tv-os/ota_check.sh
#!/bin/bash
H="https://github.com"
P="/Adwsssss11/tv-ota/releases/download/latest"
DIR="/opt/tv-os"

REMOTE_VER=$(curl -s -L --max-time 10 "${H}${P}/version.txt" | tr -d '[:space:]\r\n')
LOCAL_VER=$(cat "${DIR}/version.txt" 2>/dev/null | tr -d '[:space:]\r\n')

if [ -n "$REMOTE_VER" ] && [ "$REMOTE_VER" != "$LOCAL_VER" ] && [[ "$REMOTE_VER" =~ ^[0-9.]+$ ]]; then
    echo "$REMOTE_VER" > "${DIR}/.update_available"
else
    rm -f "${DIR}/.update_available"
fi
EOF
chmod +x /opt/tv-os/ota_check.sh

cat << 'EOF' > /opt/tv-os/ota_update.sh
#!/bin/bash
H="https://github.com"
P="/Adwsssss11/tv-ota/releases/download/latest"
DIR="/opt/tv-os"

/opt/tv-os/ota_check.sh
if [ -f "${DIR}/.update_available" ]; then
    NEW_VER=$(cat "${DIR}/.update_available")
    curl -s -L --max-time 30 "${H}${P}/tv_os" -o "${DIR}/tv_os.new"
    if [ -s "${DIR}/tv_os.new" ] && [ $(stat -c%s "${DIR}/tv_os.new") -gt 50000 ]; then
        chmod +x "${DIR}/tv_os.new"
        mv "${DIR}/tv_os.new" "${DIR}/tv_os"
        echo "$NEW_VER" > "${DIR}/version.txt"
        rm -f "${DIR}/.update_available"
    else
        rm -f "${DIR}/tv_os.new"
    fi
fi
EOF
chmod +x /opt/tv-os/ota_update.sh

echo "OTA успешно привязан к GitHub! Теперь проверь обновление в меню ТВ."
