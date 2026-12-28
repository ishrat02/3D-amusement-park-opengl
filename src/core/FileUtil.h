#pragma once
#include <string>
#include <vector>

// Directory that contains the running executable (set by the platform layer).
void setExecutableDirectory(const std::string& dir);

// Finds a project file (e.g. "shaders/phong.frag") by searching the working
// directory, the executable directory and their parents. Returns the first
// existing path, or the input unchanged if nothing is found.
std::string resolveAssetPath(const std::string& relativePath);

bool readTextFile(const std::string& path, std::string& out);
// Writes a picture (rows from bottom to top, blue-green-red, rows padded to 4 bytes) as
// photos/photo_001.bmp, photo_002.bmp ... next to config.ini. Returns the path, "" = failed.
std::string savePhoto(int width, int height, const std::vector<unsigned char>& pixels);
bool fileExists(const std::string& path);
