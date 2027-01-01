#include "services/Localization.hpp"
#include "services/Logger.hpp"
#include <raylib.h>
#include <libintl.h>
#include <algorithm>
#include <clocale>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <system_error>
#include <unordered_set>
#include <vector>

#if defined(LC_MESSAGES)
#define CONQUER_LC_MESSAGES LC_MESSAGES
#define CONQUER_LOCALE_ENV "LC_MESSAGES"
#else
#define CONQUER_LC_MESSAGES LC_ALL
#define CONQUER_LOCALE_ENV "LC_ALL"
#endif

namespace {

constexpr const char* DEFAULT_LANGUAGE = "es";
constexpr const char* LANG_DIR = "assets/lang/";
constexpr const char* INDEX_FILE = "assets/lang/index.txt";
constexpr const char* GETTEXT_DOMAIN = "conquer.io";

std::string default_language = DEFAULT_LANGUAGE;
std::string current_language;
std::string locale_root;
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

#ifndef __EMSCRIPTEN__
void setEnvVar(const char* name, const std::string& value)
{
#ifdef _WIN32
    _putenv_s(name, value.c_str());
#else
    setenv(name, value.c_str(), 1);
#endif
}

bool isCLocale(const char* value)
{
    if (value == nullptr) return true;
    return std::strcmp(value, "C") == 0
        || std::strcmp(value, "POSIX") == 0
        || std::strncmp(value, "C.", 2) == 0;
}
#endif

const Loc::Language* findLanguage(std::string_view code)
{
    for (const Loc::Language& language : loaded_languages) {
        if (language.code == code) return &language;
    }
    return nullptr;
}

bool catalogExists(const std::string& code){
    std::error_code ec;
    const std::filesystem::path path = std::filesystem::path(locale_root) / code / "LC_MESSAGES" / (std::string(GETTEXT_DOMAIN) + ".mo");
    return std::filesystem::exists(path, ec);
}

void initGettext(){
    setlocale(LC_ALL, "");
#ifndef __EMSCRIPTEN__
    const char* current_locale = std::setlocale(CONQUER_LC_MESSAGES, nullptr);
    if (isCLocale(current_locale)) {

#ifdef _WIN32
        const char* candidates[] = {"en-US", "es-ES", "en_US", "es_ES"};
#else
        const char* candidates[] = {
            "en_US.UTF-8", "en_US.utf8",
            "es_ES.UTF-8", "es_ES.utf8",
            "en_GB.UTF-8", "en_GB.utf8",
        };
#endif
        for (const char* candidate : candidates) {
            if (std::setlocale(CONQUER_LC_MESSAGES, candidate) != nullptr) {
                setEnvVar(CONQUER_LOCALE_ENV, candidate);
                break;
            }
        }
    }
#endif

    const std::string resolved = resolveAssetPath(LANG_DIR);
    std::error_code ec;
    const std::filesystem::path absolute = std::filesystem::absolute(resolved, ec);
    locale_root = (ec ? std::filesystem::path(resolved) : absolute).lexically_normal().string();

    bindtextdomain(GETTEXT_DOMAIN, locale_root.c_str());
    bind_textdomain_codeset(GETTEXT_DOMAIN, "UTF-8");
    textdomain(GETTEXT_DOMAIN);
}

void applyLanguageEnvironment(){
#ifdef __EMSCRIPTEN__
    std::setlocale(CONQUER_LC_MESSAGES, current_language.c_str());
#else
    const std::string languages = current_language == default_language ? current_language : current_language + ":" + default_language;
    setEnvVar("LANGUAGE", languages);
    std::setlocale(CONQUER_LC_MESSAGES, "");
#endif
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

void collectPoCodepoints(std::set<int>& out){
    const std::string poDir = resolveAssetPath("po/");
    std::error_code ec;
    bool found = false;

    if (std::filesystem::is_directory(poDir, ec)) {
        for (const auto& entry : std::filesystem::directory_iterator(poDir, ec)) {
            if (ec) {
                break;
            }
            if (!entry.is_regular_file() || entry.path().extension() != ".po"){
                continue;
            }
            found = true;
            std::vector<std::string> lines;
            if (readLines(entry.path().string(), lines)) {
                for (const std::string& line : lines) {
                    decodeUtf8(line, out);
                }
            }
        }
    }

    if (!found) {
        for (int cp = 0xA0; cp <= 0xFF; ++cp) {
            out.insert(cp);
        }
        out.insert(0x152);
        out.insert(0x153);
    }
}

}

namespace Loc {

void clear()
{
    default_language = DEFAULT_LANGUAGE;
    current_language.clear();
    locale_root.clear();
    loaded_languages.clear();
    warned_missing.clear();
}

void init(const std::string& language)
{
    clear();
    default_language = DEFAULT_LANGUAGE;
    initGettext();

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
        if (catalogExists(info.code)) {
            loaded_languages.push_back(info);
        } 
        else {
            Logger::error(("Localización: no se encontró catálogo para '" + info.code + "'").c_str());
        }
    }

    if (!findLanguage(language)) {
        if (!findLanguage(default_language)) {
            Logger::error("Localización: falta el catálogo del idioma por defecto");
        }
        if (!loaded_languages.empty()) {
            current_language = loaded_languages.front().code;
        }
        else {
            current_language = default_language;
        }
        if (!language.empty() && language != current_language) {
            Logger::warn(("Localización: idioma no disponible '" + language + "'; se usa '" + current_language + "'").c_str());
        }
    } else {
        current_language = language;
    }

    applyLanguageEnvironment();
    Logger::info(("Localización inicializada: " + std::to_string(loaded_languages.size()) + " idioma(s), actual '" + current_language + "'").c_str());
}

bool setLanguage(std::string_view code)
{
    if (!findLanguage(code)) {
        Logger::warn(("Localización: idioma no disponible '" + std::string(code) + "'").c_str());
        return false;
    }
    current_language = std::string(code);
    applyLanguageEnvironment();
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
    const std::string msgid(key);
    const char* translated = gettext(msgid.c_str());
    std::string result = translated != nullptr ? translated : msgid;
    if (result == msgid) {
        const std::string missing = msgid;
        if (warned_missing.insert(missing).second) {
            Logger::warn(("Localización: falta la clave '" + missing + "'").c_str());
        }
    }
    return result;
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
    for (const Language& language : loaded_languages) {
        decodeUtf8(language.name, unique);
    }
    collectPoCodepoints(unique);
    return std::vector<int>(unique.begin(), unique.end());
}

}
