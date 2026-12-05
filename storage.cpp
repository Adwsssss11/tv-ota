#include "common.h"
#include <fstream>
#include <ctime>
#include <cstdio>
#include <cstdlib>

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
    while (!result.empty() && (result.back() == '\n' || result.back() == '\r' || result.back() == ' ')) result.pop_back();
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

bool isInstalled(const std::string& bin) { return system(("which " + bin + " >/dev/null 2>&1").c_str()) == 0; }
bool isInstalling(const std::string& pkg) { return fs::exists("/tmp/installing_" + pkg); }

void installInBackground(const std::string& pkg) {
    if (isInstalling(pkg)) return;
    std::string lock = "/tmp/installing_" + pkg;
    system(("(touch " + lock + " && DEBIAN_FRONTEND=noninteractive apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq " + pkg + " ; rm -f " + lock + ") >/dev/null 2>&1 &").c_str());
}

static std::string getDiskSpaceInfo(const std::string& path) {
    return execCmd(("df -h \"" + path + "\" 2>/dev/null | awk 'NR==2 {print \"Свободно \" $4 \" из \" $2}'").c_str());
}

std::vector<FileEntry> getStorageRoots(const fs::path& internalRoot) {
    system("mkdir -p /media && for dev in /dev/sd[b-z][1-9]* /dev/nvme[1-9]n1p*; do [ -b \"$dev\" ] && mnt=\"/media/usb_$(basename $dev)\" && mkdir -p \"$mnt\" && mountpoint -q \"$mnt\" || mount \"$dev\" \"$mnt\" 2>/dev/null || true; done");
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
