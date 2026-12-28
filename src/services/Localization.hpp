#pragma once
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Loc {

struct Language {
    std::string code;
    std::string name;
};

using Arg = std::pair<std::string_view, std::string_view>;

void init(const std::string& language = "es");

bool setLanguage(std::string_view code);

const std::string& language();
const std::string& defaultLanguage();
const std::vector<Language>& languages();

/*
 * Devuelve el valor de un texto con una clave `key`
 */
std::string tr(std::string_view key);

/**
 * Formatea el valor de un texto con clave `key` y argumentos
 */
std::string fmt(std::string_view key, std::initializer_list<Arg> args);

std::vector<int> codepoints();

void clear();

}
