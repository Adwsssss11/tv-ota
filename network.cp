#include "common.h"
#include <sstream>
#include <cstdlib>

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
        std::vector<std::string> p;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, ':')) p.push_back(item);
        if (p.size() >= 3 && !p[1].empty()) {
            list.push_back({ p[1], p[2] + "%", (p.size() >= 4 && !p[3].empty()) ? p[3] : "Открытая", p[0] == "yes" });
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
            bool conn = !execCmd(("bluetoothctl info " + mac + " 2>/dev/null | grep 'Connected: yes'").c_str()).empty();
            list.push_back({ mac, name, conn });
        }
    }
    return list;
}
