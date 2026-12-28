#pragma once
#include "../catch_test_macros.hpp"

#include <initializer_list>
#include <tuple>

namespace Catch {
namespace Generators {
template<typename T> struct as {};
template<typename... Ts> std::vector<std::tuple<Ts...>> table(std::initializer_list<std::tuple<Ts...>> rows) { return {rows}; }
} // namespace Generators
} // namespace Catch

namespace trolli_catch {
template<typename... Ts> std::tuple<Ts...> generate(const std::vector<std::tuple<Ts...>> &rows) { return rows[state().choose(rows.size())]; }
template<typename T, typename... Ts> T generate(Catch::Generators::as<T>, Ts... values)
{
    const T all[] = {T(values)...};
    return all[state().choose(sizeof...(values))];
}
} // namespace trolli_catch

#undef GENERATE
#define GENERATE(...) ([&]() { using namespace Catch::Generators; return trolli_catch::generate(__VA_ARGS__); }())
