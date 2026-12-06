#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif

int main() {
    std::cout << "VibeCraft Launcher 1.0\n";
    std::cout << "=====================\n";
    std::cout << "1. Play VibeCraft\n";
    std::cout << "2. Exit\n";
    std::cout << "Select: ";

    int choice = 0;
    if (!(std::cin >> choice) || choice != 1) return 0;

    const auto game = std::filesystem::current_path() / "VibeCraft.exe";
    if (!std::filesystem::exists(game)) {
        std::cerr << "VibeCraft.exe was not found next to the launcher.\n";
        std::cerr << "Build the VibeCraft target and place it beside the launcher.\n";
        return 1;
    }

#ifdef _WIN32
    const auto path = game.wstring();
    const auto result = reinterpret_cast<std::intptr_t>(
        ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
    if (result <= 32) {
        std::cerr << "Could not start VibeCraft. Windows error: " << result << "\n";
        return 1;
    }
#else
    std::string command = "\"" + game.string() + "\"";
    if (std::system(command.c_str()) != 0) return 1;
#endif
    return 0;
}
