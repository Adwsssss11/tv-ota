#pragma once
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <string>
#include <vector>
#include <filesystem>

namespace fs = std::filesystem;

struct AppTile { std::string title, sub, cmd; SDL_Color baseColor; float animScale; };
struct MarketApp { std::string name, desc, pkg, checkBin, runArgs; };
struct SettingItem { std::string title, desc, action; };
struct FileEntry { std::string name, sizeInfo; fs::path path; bool isDir, isStorageRoot; };
struct WifiNet { std::string ssid, signal, security; bool active; };
struct BtDevice { std::string mac, name; bool connected; };

void drawText(SDL_Renderer* r, TTF_Font* f, const std::string& t, int x, int y, SDL_Color c);
void drawTextCentered(SDL_Renderer* r, TTF_Font* f, const std::string& t, int centerX, int y, SDL_Color c);
std::string execCmd(const char* cmd);
std::string getTime();
std::string getVersion();
std::string getAvailUpdate();
bool isInstalled(const std::string& bin);
bool isInstalling(const std::string& pkg);
void installInBackground(const std::string& pkg);

// Модуль дисков и флешек (storage.cpp)
std::vector<FileEntry> getStorageRoots(const fs::path& internalRoot);
std::vector<FileEntry> scanDir(const fs::path& dir, const fs::path& activeRoot);

// Модуль сетей и клавиатуры (network.cpp)
bool hasBluetoothHardware();
std::vector<WifiNet> scanWifiNetworks();
std::vector<BtDevice> scanBluetoothDevices();
