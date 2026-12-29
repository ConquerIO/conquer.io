#include "services/Localization.hpp"
#include "services/Logger.hpp"
#include <raylib.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace {

struct Catalog {
    std::string code;
    std::string name;
    std::unordered_map<std::string, std::string> entries;
};

constexpr const char* DEFAULT_LANGUAGE = "es";
constexpr const char* LANG_DIR = "assets/lang/";
constexpr const char* INDEX_FILE = "assets/lang/index.txt";

std::string default_language = DEFAULT_LANGUAGE;
std::string current_language;
std::vector<Catalog> catalogs;
std::vector<Loc::Language> loaded_languages;
std::unordered_set<std::string> warned_missing;

std::string trim(std::string_view text)
{
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && (text[begin] == ' ' || text[begin] == '\t' || text[begin] == '\r')) ++begin;
    while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t' || text[end - 1] == '\r')) --end;
    return std::string(text.substr(begin, end - begin));
}

std::string unescape(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\\' && i + 1 < text.size()) {
            const char next = text[++i];
            if (next == 'n') out.push_back('\n');
            else if (next == 't') out.push_back('\t');
            else if (next == '\\') out.push_back('\\');
            else {
                out.push_back('\\');
                out.push_back(next);
            }
        } else {
            out.push_back(text[i]);
        }
    }
    return out;
}

std::string resolveAssetPath(const std::string& relative)
{
    if (std::filesystem::exists(relative)) {
        return relative;
    }

    const std::filesystem::path appDir = GetApplicationDirectory();
    if (!appDir.empty()) {
        const std::filesystem::path appPath = appDir / relative;
        if (std::filesystem::exists(appPath)) {
            return appPath.string();
        }
    }

    const std::string installed = "/usr/share/conquer.io/" + relative;
    if (std::filesystem::exists(installed)) {
        return installed;
    }
    return relative;
}

bool readLines(const std::string& path, std::vector<std::string>& lines)
{
    std::ifstream file(path);
    if (!file) return false;

    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
    }
    return true;
}

bool loadLanguageFile(const std::string& code, std::unordered_map<std::string, std::string>& entries)
{
    const std::string path = resolveAssetPath(std::string(LANG_DIR) + code + ".lang");
    std::vector<std::string> lines;
    if (!readLines(path, lines)) {
        Logger::error(("Localización: no se pudo abrir " + path).c_str());
        return false;
    }

    for (std::size_t i = 0; i < lines.size(); ++i) {
        const std::string line = trim(lines[i]);
        if (line.empty() || line[0] == '#') continue;

        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) {
            Logger::warn(("Localización: línea sin '=' en " + path + ":" + std::to_string(i + 1)).c_str());
            continue;
        }

        const std::string key = trim(std::string_view(line).substr(0, eq));
        const std::string value = unescape(trim(std::string_view(line).substr(eq + 1)));
        if (key.empty()) {
            Logger::warn(("Localización: clave vacía en " + path + ":" + std::to_string(i + 1)).c_str());
            continue;
        }
        if (entries.find(key) != entries.end()) {
            Logger::warn(("Localización: clave duplicada '" + key + "' en " + path).c_str());
        }
        entries[key] = value;
    }
    return true;
}

const Catalog* findCatalog(std::string_view code)
{
    for (const Catalog& catalog : catalogs) {
        if (catalog.code == code) return &catalog;
    }
    return nullptr;
}

const Catalog* currentCatalog()
{
    return findCatalog(current_language);
}

void decodeUtf8(std::string_view text, std::set<int>& out)
{
    std::size_t i = 0;
    while (i < text.size()) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        int cp = 0;
        std::size_t extra = 0;
        if (c < 0x80) {
            cp = c;
        } else if ((c & 0xE0) == 0xC0) {
            cp = c & 0x1F;
            extra = 1;
        } else if ((c & 0xF0) == 0xE0) {
            cp = c & 0x0F;
            extra = 2;
        } else if ((c & 0xF8) == 0xF0) {
            cp = c & 0x07;
            extra = 3;
        } else {
            ++i;
            continue;
        }

        if (i + extra >= text.size()) break;
        bool valid = true;
        for (std::size_t j = 1; j <= extra; ++j) {
            const unsigned char next = static_cast<unsigned char>(text[i + j]);
            if ((next & 0xC0) != 0x80) {
                valid = false;
                break;
            }
            cp = (cp << 6) | (next & 0x3F);
        }
        i += extra + 1;
        if (valid && cp > 0) out.insert(cp);
    }
}

}

namespace Loc {

void clear()
{
    default_language = DEFAULT_LANGUAGE;
    current_language.clear();
    catalogs.clear();
    loaded_languages.clear();
    warned_missing.clear();
}

void init(const std::string& language)
{
    clear();
    default_language = DEFAULT_LANGUAGE;

    std::vector<Language> index;
    const std::string indexPath = resolveAssetPath(INDEX_FILE);
    std::vector<std::string> lines;
    if (readLines(indexPath, lines)) {
        for (const std::string& raw : lines) {
            const std::string line = trim(raw);
            if (line.empty() || line[0] == '#') continue;
            const std::size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            const std::string code = trim(std::string_view(line).substr(0, eq));
            const std::string name = trim(std::string_view(line).substr(eq + 1));
            if (!code.empty() && !name.empty()) {
                index.push_back(Language{code, name});
            }
        }
    }
    if (index.empty()) {
        Logger::warn("Localización: índice de idiomas vacío o ausente; se usa solo 'es'");
        index.push_back(Language{DEFAULT_LANGUAGE, "Español"});
    }

    for (const Language& info : index) {
        Catalog catalog;
        catalog.code = info.code;
        catalog.name = info.name;
        if (loadLanguageFile(info.code, catalog.entries)) {
            loaded_languages.push_back(info);
            catalogs.push_back(std::move(catalog));
        }
    }

    if (!findCatalog(language)) {
        if (!findCatalog(default_language)) {
            Logger::error("Localización: falta el catálogo del idioma por defecto");
        }
        if (!catalogs.empty()) current_language = catalogs.front().code;
        else current_language = default_language;
        if (!language.empty() && language != current_language) {
            Logger::warn(("Localización: idioma no disponible '" + language + "'; se usa '" + current_language + "'").c_str());
        }
    } else {
        current_language = language;
    }

    Logger::info(("Localización inicializada: " + std::to_string(catalogs.size()) + " idioma(s), actual '" + current_language + "'").c_str());
}

bool setLanguage(std::string_view code)
{
    if (!findCatalog(code)) {
        Logger::warn(("Localización: idioma no disponible '" + std::string(code) + "'").c_str());
        return false;
    }
    current_language = std::string(code);
    return true;
}

const std::string& language()
{
    return current_language;
}

const std::string& defaultLanguage()
{
    return default_language;
}

const std::vector<Language>& languages()
{
    return loaded_languages;
}

std::string tr(std::string_view key)
{
    const Catalog* current = currentCatalog();
    if (current != nullptr) {
        const auto it = current->entries.find(std::string(key));
        if (it != current->entries.end()) return it->second;
    }

    const Catalog* fallback = findCatalog(default_language);
    if (fallback != nullptr) {
        const auto it = fallback->entries.find(std::string(key));
        if (it != fallback->entries.end()) return it->second;
    }

    const std::string missing(key);
    if (warned_missing.insert(missing).second) {
        Logger::warn(("Localización: falta la clave '" + missing + "'").c_str());
    }
    return missing;
}

std::string fmt(std::string_view key, std::initializer_list<Arg> args)
{
    std::string text = tr(key);
    for (const Arg& arg : args) {
        const std::string marker = "{" + std::string(arg.first) + "}";
        std::size_t pos = 0;
        while ((pos = text.find(marker, pos)) != std::string::npos) {
            text.replace(pos, marker.size(), arg.second);
            pos += arg.second.size();
        }
    }
    return text;
}

std::vector<int> codepoints()
{
    std::set<int> unique;
    for (const Catalog& catalog : catalogs) {
        decodeUtf8(catalog.name, unique);
        for (const auto& [key, value] : catalog.entries) {
            decodeUtf8(key, unique);
            decodeUtf8(value, unique);
        }
    }
    return std::vector<int>(unique.begin(), unique.end());
}

}
