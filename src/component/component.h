#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <variant>

#include <SDL3/SDL.h>
#include <SDL3/SDL_rect.h>

namespace component
{

using Value = std::variant<
    std::monostate,
    bool,
    int,
    float,
    double,
    std::uint32_t,
    std::uint64_t,
    SDL_FPoint,
    SDL_FRect,
    SDL_Color,
    std::string>;

using Map = std::unordered_map<std::string, Value>;

template <typename T>
inline const T* get(const Map& map, const std::string& key)
{
    auto it = map.find(key);
    if (it == map.end())
    {
        return nullptr;
    }
    return std::get_if<T>(&it->second);
}

template <typename T>
inline T* get(Map& map, const std::string& key)
{
    auto it = map.find(key);
    if (it == map.end())
    {
        return nullptr;
    }
    return std::get_if<T>(&it->second);
}

} // namespace component
