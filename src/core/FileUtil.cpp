#include "core/FileUtil.h"
#include <cstdio>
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
