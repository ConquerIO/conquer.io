#pragma once
#include <cstddef>
#include <cstdint>
#include <random>

/*
    Generador aleatorio de la partida (vive en registry.ctx()). Toda la lógica
    de juego saca sus números de aquí, así que la misma semilla reproduce la
    misma partida. La semilla se puede fijar con ./game --seed N.
*/
struct Random {
    std::uint32_t seed = 0;
    std::mt19937 engine;

    explicit Random(std::uint32_t seedValue = 0) : seed(seedValue), engine(seedValue) {}

    // Valor uniforme en [0, 1].
    float uniform01()
    {
        return std::uniform_real_distribution<float>(0.0f, 1.0f)(engine);
    }

    // Valor uniforme en [min, max].
    float range(float min, float max)
    {
        return min + uniform01() * (max - min);
    }

    // Entero uniforme en [min, max], ambos incluidos.
    int intRange(int min, int max)
    {
        return std::uniform_int_distribution<int>(min, max)(engine);
    }

    // Índice uniforme en [0, n).
    std::size_t index(std::size_t n)
    {
        return std::uniform_int_distribution<std::size_t>(0, n - 1)(engine);
    }
};
