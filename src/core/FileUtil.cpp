#include "core/FileUtil.h"
#include <cstdio>
#include <cstring>
#include <direct.h>
#include <vector>

static std::string g_exeDir;

void setExecutableDirectory(const std::string& dir) { g_exeDir = dir; }

bool fileExists(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::fclose(f);
    return true;
}

std::string resolveAssetPath(const std::string& rel) {
    std::vector<std::string> bases;
    bases.push_back("");
    bases.push_back("../");
    bases.push_back("../../");
    if (!g_exeDir.empty()) {
        bases.push_back(g_exeDir + "/");
        bases.push_back(g_exeDir + "/../");
        bases.push_back(g_exeDir + "/../../");
        bases.push_back(g_exeDir + "/../../../");
    }
#ifdef ASSET_ROOT
    bases.push_back(std::string(ASSET_ROOT) + "/");
#endif
    for (size_t i = 0; i < bases.size(); ++i) {
        std::string p = bases[i] + rel;
        if (fileExists(p)) return p;
    }
    return rel;
}

std::string savePhoto(int width, int height, const std::vector<unsigned char>& pixels) {
    std::string folder = resolveAssetPath("config.ini");
    size_t slash = folder.find_last_of("/\\");
    folder = (slash == std::string::npos ? std::string() : folder.substr(0, slash + 1)) + "photos";
    _mkdir(folder.c_str());                                 // fails if it exists already, which is fine

    std::string path;
    for (int i = 1; i < 10000; ++i) {
        char name[32];
        std::snprintf(name, sizeof(name), "/photo_%03d.bmp", i);
        path = folder + name;
        if (!fileExists(path)) break;
    }
    // BMP: 14 bytes file header + 40 bytes picture header (little-endian numbers)
    unsigned char header[54];
    std::memset(header, 0, sizeof(header));
    auto number = [&](int at, unsigned int value, int bytes) { for (int i = 0; i < bytes; ++i) header[at + i] = (unsigned char)(value >> (8 * i)); };
    header[0] = 'B'; header[1] = 'M';
    number(2, 54u + (unsigned int)pixels.size(), 4);
    number(10, 54, 4);
    number(14, 40, 4);
    number(18, (unsigned int)width, 4);
    number(22, (unsigned int)height, 4);
    number(26, 1, 2);
    number(28, 24, 2);
    number(34, (unsigned int)pixels.size(), 4);
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return "";
    bool ok = std::fwrite(header, 1, 54, f) == 54 && std::fwrite(&pixels[0], 1, pixels.size(), f) == pixels.size();
    ok = std::fclose(f) == 0 && ok;
    return ok ? path : "";
}

bool readTextFile(const std::string& path, std::string& out) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    long size = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    out.assign((size_t)(size > 0 ? size : 0), '\0');
    if (size > 0) {
        size_t got = std::fread(&out[0], 1, (size_t)size, f);
        out.resize(got);
    }
    std::fclose(f);
    return true;
}
