#pragma once
#include <string>

// Directory that contains the running executable (set by the platform layer).
void setExecutableDirectory(const std::string& dir);

// Finds a project file (e.g. "shaders/phong.frag") by searching the working
// directory, the executable directory and their parents. Returns the first
// existing path, or the input unchanged if nothing is found.
std::string resolveAssetPath(const std::string& relativePath);

bool readTextFile(const std::string& path, std::string& out);
bool fileExists(const std::string& path);
