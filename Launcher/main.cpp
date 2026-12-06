#include <GLFW/glfw3.h>
#include "imgui.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <winhttp.h>
#endif

namespace fs = std::filesystem;
using json = nlohmann::json;

struct ModProject {
    std::string title;
    std::string description;
    std::string slug;
    std::string url;
};

static std::string Utf8Path(const fs::path& p) {
#ifdef _WIN32
    const auto u8 = p.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
#else
    return p.string();
#endif
}

#ifdef _WIN32
static std::string UrlEncode(const std::string& value) {
    static const char hex[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : value) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
            out += static_cast<char>(c);
        } else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 15];
        }
    }
    return out;
}

static std::string SearchModrinth(const std::string& query) {
    HINTERNET session = WinHttpOpen(L"VibeCraftLauncher/1.1",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return {};
    HINTERNET connect = WinHttpConnect(session, L"api.modrinth.com",
        INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connect) { WinHttpCloseHandle(session); return {}; }

    const std::string path = "/v2/search?limit=24&query=" + UrlEncode(query.empty() ? "minecraft" : query);
    std::wstring wpath(path.begin(), path.end());
    HINTERNET request = WinHttpOpenRequest(connect, L"GET", wpath.c_str(),
        nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE);
    std::string body;
    if (request && WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(request, nullptr)) {
        DWORD available = 0;
        do {
            available = 0;
            if (!WinHttpQueryDataAvailable(request, &available) || available == 0) break;
            std::string chunk(available, '\0');
            DWORD read = 0;
            if (!WinHttpReadData(request, chunk.data(), available, &read)) break;
            chunk.resize(read);
            body += chunk;
        } while (available > 0);
    }
    if (request) WinHttpCloseHandle(request);
    WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return body;
}

static void OpenUrl(const std::string& url) {
    ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
#endif

int main() {
    if (!glfwInit()) return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    GLFWwindow* window = glfwCreateWindow(1180, 760, "VibeCraft Launcher 1.1", nullptr, nullptr);
    if (!window) { glfwTerminate(); return 1; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 10.0f;
    style.FrameRounding = 7.0f;
    style.GrabRounding = 7.0f;
    style.ItemSpacing = ImVec2(12, 10);
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 130");

    int page = 0;
    int gameChoice = 0;
    char nickname[64] = "Player";
    char search[128] = "sodium";
    std::string status = "Готово";
    std::vector<ModProject> projects;
    std::vector<fs::path> mods;
    fs::path root = fs::current_path();
    fs::path modsDir = root / "mods";
    std::error_code ec;
    fs::create_directories(modsDir, ec);

    auto refreshMods = [&]() {
        mods.clear();
        std::error_code iterError;
        if (!fs::exists(modsDir, iterError)) return;
        for (const auto& entry : fs::directory_iterator(modsDir, iterError)) {
            if (entry.is_regular_file() && entry.path().extension() == ".jar")
                mods.push_back(entry.path());
        }
        std::sort(mods.begin(), mods.end());
    };
    refreshMods();

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
        ImGui::Begin("VibeCraft Launcher", nullptr,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);

        ImGui::TextColored(ImVec4(0.55f, 0.72f, 1.0f, 1.0f), "VIBECRAFT LAUNCHER");
        ImGui::SameLine();
        ImGui::TextDisabled("1.1");
        ImGui::Separator();

        const char* tabs[] = {"Главная", "Мои моды", "Viberinth"};
        for (int i = 0; i < 3; ++i) {
            if (i) ImGui::SameLine();
            if (ImGui::Button(tabs[i], ImVec2(150, 38))) page = i;
        }
        ImGui::Spacing();
        ImGui::Separator();

        if (page == 0) {
            ImGui::Text("Выбор игры");
            ImGui::RadioButton("Minecraft Original", &gameChoice, 0);
            ImGui::SameLine();
            ImGui::RadioButton("VibeCraft", &gameChoice, 1);
            ImGui::Spacing();
            ImGui::Text("Аккаунт");
            ImGui::InputText("Офлайн-ник", nickname, sizeof(nickname));
            ImGui::TextDisabled("Лицензионный вход Microsoft будет добавлен отдельно через официальный OAuth.");
            ImGui::Spacing();
            if (ImGui::Button("Играть", ImVec2(220, 48))) {
#ifdef _WIN32
                if (gameChoice == 1) {
                    fs::path exe = root / "VibeCraft.exe";
                    if (fs::exists(exe)) {
                        auto wide = exe.wstring();
                        auto result = reinterpret_cast<std::intptr_t>(
                            ShellExecuteW(nullptr, L"open", wide.c_str(), nullptr, root.wstring().c_str(), SW_SHOWNORMAL));
                        status = result > 32 ? "VibeCraft запускается" : "Не удалось запустить VibeCraft.exe";
                    } else status = "Не найден VibeCraft.exe рядом с лаунчером";
                } else {
                    status = "Укажи установленный Minecraft Java: запуск пока не настроен";
                }
#else
                status = "Запуск игр доступен в Windows-сборке";
#endif
            }
            ImGui::SameLine();
            ImGui::TextDisabled("Выбранная игра: %s", gameChoice == 0 ? "Minecraft Original" : "VibeCraft");
            ImGui::Spacing();
            ImGui::TextWrapped("Моды Minecraft хранятся в папке mods рядом с лаунчером. VibeCraft будет использовать отдельный формат .vibe.");
        } else if (page == 1) {
            ImGui::Text("Мои моды");
            ImGui::TextDisabled("Папка: %s", Utf8Path(modsDir).c_str());
            if (ImGui::Button("Обновить список")) refreshMods();
            ImGui::SameLine();
            if (ImGui::Button("Открыть папку")) {
#ifdef _WIN32
                OpenUrl(Utf8Path(modsDir));
#endif
            }
            ImGui::Separator();
            if (mods.empty()) ImGui::TextDisabled("Пока нет .jar-модов. Добавь файлы в папку mods — они появятся здесь.");
            for (std::size_t i = 0; i < mods.size(); ++i) {
                ImGui::PushID(static_cast<int>(i));
                ImGui::Text("%s", Utf8Path(mods[i].filename()).c_str());
                ImGui::SameLine();
                if (ImGui::Button("Удалить")) {
                    std::error_code removeError;
                    fs::remove(mods[i], removeError);
                    status = removeError ? "Не удалось удалить файл" : "Мод удалён";
                    refreshMods();
                    ImGui::PopID();
                    break;
                }
                ImGui::PopID();
            }
        } else {
            ImGui::Text("Viberinth");
            ImGui::TextWrapped("Каталог проектов Modrinth. Моды остаются у своих авторов: Viberinth показывает каталог через официальный API, а не копирует чужие файлы.");
            ImGui::SetNextItemWidth(360);
            ImGui::InputText("Поиск модов", search, sizeof(search));
            ImGui::SameLine();
            if (ImGui::Button("Найти")) {
#ifdef _WIN32
                const std::string response = SearchModrinth(search);
                projects.clear();
                try {
                    const auto data = json::parse(response);
                    for (const auto& hit : data.value("hits", json::array())) {
                        projects.push_back({
                            hit.value("title", std::string("Без названия")),
                            hit.value("description", std::string()),
                            hit.value("slug", std::string()),
                            hit.value("project_id", std::string())
                        });
                    }
                    status = "Найдено проектов: " + std::to_string(projects.size());
                } catch (...) {
                    status = "Не удалось загрузить каталог. Проверь интернет и повтори поиск.";
                }
#else
                status = "Каталог доступен в Windows-сборке";
#endif
            }
            ImGui::Separator();
            if (projects.empty()) ImGui::TextDisabled("Введи название мода и нажми «Найти».");
            for (const auto& project : projects) {
                ImGui::PushID(project.slug.c_str());
                ImGui::Text("%s", project.title.c_str());
                ImGui::TextWrapped("%s", project.description.c_str());
                ImGui::SameLine();
                ImGui::TextDisabled("[%s]", project.slug.c_str());
                if (ImGui::Button("Открыть страницу Modrinth")) {
#ifdef _WIN32
                    OpenUrl("https://modrinth.com/mod/" + project.slug);
#endif
                }
                ImGui::Separator();
                ImGui::PopID();
            }
        }

        ImGui::SetCursorPosY(ImGui::GetWindowHeight() - 42);
        ImGui::Separator();
        ImGui::TextDisabled("%s", status.c_str());
        ImGui::End();

        ImGui::Render();
        int displayW = 0, displayH = 0;
        glfwGetFramebufferSize(window, &displayW, &displayH);
        glViewport(0, 0, displayW, displayH);
        glClearColor(0.055f, 0.065f, 0.09f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
