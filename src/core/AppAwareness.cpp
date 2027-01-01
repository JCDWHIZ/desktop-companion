#include "core/AppAwareness.h"

#include <algorithm>
#include <array>

namespace {
std::string normalized(std::string_view name)
{
    const auto first = name.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) return {};
    name = name.substr(first, name.find_last_not_of(" \t\r\n") - first + 1);
    std::string result(name);
    std::transform(result.begin(), result.end(), result.begin(), [](char c) {
        return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    });
    if (result.ends_with(".exe")) result.resize(result.size() - 4);
    return result;
}

template <std::size_t N>
bool matches(std::string_view name, const std::array<std::string_view, N>& list)
{
    return std::find(list.begin(), list.end(), name) != list.end();
}

// Never observed, whatever the user's own list says.
constexpr std::array<std::string_view, 16> privateFragments{
    "1password", "bitwarden", "keepass", "lastpass", "dashlane", "nordpass", "roboform", "protonpass",
    "enpass", "authenticator", "authy", "bank", "wallet", "credential", "logonui", "consent",
};
constexpr std::array<std::string_view, 18> working{
    "code", "code - insiders", "cursor", "devenv", "rider64", "idea64", "pycharm64", "webstorm64",
    "sublime_text", "notepad++", "winword", "excel", "powerpnt", "onenote", "notion", "obsidian",
    "windowsterminal", "figma",
};
constexpr std::array<std::string_view, 8> watching{
    "vlc", "mpc-hc64", "netflix", "spotify", "video.ui", "wmplayer", "plex", "stremio",
};
constexpr std::array<std::string_view, 9> focus{
    "zoom", "teams", "ms-teams", "webex", "skype", "obs64", "steam", "discord", "epicgameslauncher",
};
} // namespace

bool isAppPrivate(std::string_view executable, const std::vector<std::string>& denied)
{
    const auto name = normalized(executable);
    for (const auto fragment : privateFragments) {
        if (name.find(fragment) != std::string::npos) return true;
    }
    return std::any_of(denied.begin(), denied.end(), [&name](const std::string& entry) {
        const auto wanted = normalized(entry);
        return !wanted.empty() && wanted == name;
    });
}

AppCategory categorizeApp(std::string_view executable, const std::vector<std::string>& denied)
{
    if (isAppPrivate(executable, denied)) return AppCategory::Unknown;
    const auto name = normalized(executable);
    if (matches(name, working)) return AppCategory::Working;
    if (matches(name, watching)) return AppCategory::Watching;
    if (matches(name, focus)) return AppCategory::Focus;
    return AppCategory::Unknown;
}
