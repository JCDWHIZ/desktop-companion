#pragma once

#include <string>
#include <string_view>
#include <vector>

// Broad kind of application in front. Never its title or contents.
enum class AppCategory {
    Unknown,    // not recognised, or denied; the two are deliberately the same
    Working,
    Watching,
    Focus,      // calls, presentations and games: stay out of the way
};

// `executable` is a file name such as "Code.exe"; case is ignored. Anything on
// the built-in private list or in `denied` reports Unknown.
[[nodiscard]] AppCategory categorizeApp(std::string_view executable,
                                        const std::vector<std::string>& denied = {});
[[nodiscard]] bool isAppPrivate(std::string_view executable, const std::vector<std::string>& denied = {});
