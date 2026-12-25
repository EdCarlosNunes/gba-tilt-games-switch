#include "rom_scanner.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <dirent.h>
#include <sys/stat.h>

static bool fileExists(const std::string& path) {
    struct stat st{};
    return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

static bool isDir(const std::string& path) {
    struct stat st{};
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

static std::string joinPath(const std::string& base, const std::string& name) {
    if (base.empty()) return name;
    if (base.back() == '/') return base + name;
    return base + "/" + name;
}

static std::string getLowerExt(const std::string& name) {
    size_t dot = name.find_last_of('.');
    if (dot == std::string::npos) return "";
    std::string ext = name.substr(dot);
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext;
}

static bool isSupportedRom(const std::string& name) {
    std::string ext = getLowerExt(name);
    return ext == ".gba" || ext == ".zip";
}

static std::string getStem(const std::string& name) {
    size_t dot = name.find_last_of('.');
    if (dot == std::string::npos) return name;
    return name.substr(0, dot);
}

static std::string cleanDisplayName(const std::string& stem) {
    std::string out;
    bool inParen = false;
    bool inBracket = false;
    for (char c : stem) {
        if (c == '(') { inParen = true; continue; }
        if (c == ')') { inParen = false; continue; }
        if (c == '[') { inBracket = true; continue; }
        if (c == ']') { inBracket = false; continue; }
        if (!inParen && !inBracket) out += c;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    while (!out.empty() && out.front() == ' ') out.erase(out.begin());
    return out.empty() ? stem : out;
}

static void readGbaHeader(const std::string& path, std::string& titleOut, std::string& codeOut) {
    if (getLowerExt(path) != ".gba") {
        titleOut = "ZIP ROM";
        codeOut = "GBA";
        return;
    }

    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return;

    uint8_t header[0xC0]{};
    size_t readBytes = std::fread(header, 1, sizeof(header), f);
    std::fclose(f);
    if (readBytes < 0xB0) return;

    char title[13]{};
    for (int i = 0; i < 12; ++i) {
        char c = static_cast<char>(header[0xA0 + i]);
        title[i] = (c >= 32 && c < 127) ? c : ' ';
    }
    titleOut = title;
    while (!titleOut.empty() && titleOut.back() == ' ') titleOut.pop_back();

    char code[5]{};
    for (int i = 0; i < 4; ++i) {
        char c = static_cast<char>(header[0xAC + i]);
        code[i] = (c >= 32 && c < 127) ? c : '_';
    }
    codeOut = code;
}

std::string resolveCoverPath(const GbaGame& game, const std::string& coversDir) {
    std::vector<std::string> candidates = {
        joinPath(coversDir, game.stem + ".png"),
        joinPath(coversDir, game.stem + ".jpg"),
        joinPath(coversDir, game.displayName + ".png"),
        joinPath(coversDir, game.displayName + ".jpg"),
        joinPath(coversDir, game.gameCode + ".png"),
        joinPath(coversDir, game.gameCode + ".jpg")
    };
    for (const auto& c : candidates) {
        if (fileExists(c)) return c;
    }
    return "";
}

static void scanDirectoryRecursive(
    const std::string& currentDir,
    const std::string& coversDir,
    std::vector<GbaGame>& games,
    int depth
) {
    if (depth > 3) return;
    DIR* dir = opendir(currentDir.c_str());
    if (!dir) return;

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        std::string name = entry->d_name;
        if (name == "." || name == "..") continue;
        if (!name.empty() && name[0] == '.') continue; // skip macOS ._ files or hidden files

        std::string full = joinPath(currentDir, name);
        bool dirFlag = (entry->d_type == DT_DIR) || (entry->d_type == DT_UNKNOWN && isDir(full));
        if (dirFlag) {
            scanDirectoryRecursive(full, coversDir, games, depth + 1);
            continue;
        }

        if (!isSupportedRom(name)) continue;

        GbaGame game;
        game.filename = name;
        game.stem = getStem(name);
        game.displayName = cleanDisplayName(game.stem);
        game.fullPath = full;
        readGbaHeader(game.fullPath, game.gameTitle, game.gameCode);
        game.coverPath = resolveCoverPath(game, coversDir);
        game.hasCover = !game.coverPath.empty();
        games.push_back(std::move(game));
    }
    closedir(dir);
}

std::vector<GbaGame> scanGbaRoms(const std::string& romsDir, const std::string& coversDir) {
    std::vector<GbaGame> games;
    scanDirectoryRecursive(romsDir, coversDir, games, 0);

    std::sort(games.begin(), games.end(), [](const GbaGame& a, const GbaGame& b) {
        return a.displayName < b.displayName;
    });
    return games;
}
