#pragma once
#define PATCH_ICON 1
#define APP 100
#define NOTICES 101
#define GAME 110
#define OUTPUT 111
#define ORIGINAL 112
#define ARCADE 113
#define BROWSE 120
#define STATUS 130
#define LEGAL 131
#define TEXTBOX 132
#define SHIM 200
#define RENDERER 201
#define CONFIG 202
#define TERMS 203
#define CNC 204
#define BUNDLED 205
#define MINIZ_LICENSE 206
#define BLOCK_LICENSE 207
#ifndef RC_INVOKED
#include <windows.h>
#include <filesystem>
#include <string>
#include <array>
namespace fs = std::filesystem;
using Paths = std::array<fs::path,4>;
std::wstring licenses();
bool arcadeFolder(const fs::path& wave);
bool supported(const fs::path& folder);
std::wstring install(const Paths& paths);
#endif
