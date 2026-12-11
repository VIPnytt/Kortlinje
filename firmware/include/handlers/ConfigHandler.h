#pragma once

#include "modules/HandlerModule.h"

#include <cstddef>
#include <cstring>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>

class ConfigHandler : public HandlerModule
{
private:
    template <typename T>
    static constexpr bool isStorable{std::is_trivially_copyable_v<T> && !std::is_pointer_v<T> &&
                                     !std::is_member_pointer_v<T> && !std::is_null_pointer_v<T> &&
                                     !std::is_array_v<T> && !std::ranges::view<std::remove_cv_t<T>> &&
                                     !std::is_convertible_v<const T &, std::string_view>};

    [[nodiscard]] static bool formatPath(std::span<char> out, std::string_view module, std::string_view key);
    [[nodiscard]] static bool read(std::string_view module, std::string_view key, std::span<std::byte> out);
    [[nodiscard]] static bool write(std::string_view module, std::string_view key, std::span<const std::byte> data);

public:
    static bool begin();
    static bool get(std::string_view module, std::string_view key, std::string &value);
    static bool get(std::string_view module, std::string_view key, std::string_view &value) = delete;
    static bool remove(std::string_view module, std::string_view key);
    static bool set(std::string_view module, std::string_view key, std::string_view value);

    template <typename T>
        requires isStorable<T>
    static bool get(std::string_view module, std::string_view key, T &value)
    {
        T _value{};
        if (read(module, key, std::as_writable_bytes(std::span<T, 1U>{&_value, 1U})))
        {
            if (memcmp(&value, &_value, sizeof(T)) != 0)
            {
                value = _value;
            }
            return true;
        }
        return false;
    }

    template <typename T>
        requires isStorable<T>
    static bool set(std::string_view module, std::string_view key, const T &value)
    {
        return write(module, key, std::as_bytes(std::span<const T, 1U>{&value, 1U}));
    }
};
