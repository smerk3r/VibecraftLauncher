#include <GLFW/glfw3.h>
#include "imgui.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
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
    std::string title, description, slug;
};

static std::string PathText(const fs::path& p) {
#ifdef _WIN32
    auto u = p.u8string();
    return std::string(reinterpret_cast<const char*>(u.data()), u.size());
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
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~')
            out += static_cast<char>(c);
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}

static std::string SearchModrinth(const std::string& query) {
    HINTERNET session = WinHttpOpen(L"VibeCraftLauncher/1.2",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return {};
    HINTERNET connect = WinHttpConnect(session, L"api.modrinth.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connect) { WinHttpCloseHandle(session); return {}; }
    std::string path = "/v2/search?limit=24&query=" + UrlEncode(query.empty() ? "minecraft" : query);
    std::wstring wpath(path.begin(), path.end());
    HINTERNET request = WinHttpOpenRequest(connect, L"GET", wpath.c_str(), nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    std::string body;
    if (request && WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
        WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(request, nullptr)) {
        DWORD available = 0;
        do {
            available = 0;
            if (!WinHttpQueryDataAvailable(request, &available) || !available) break;
            std::string chunk(available, '\0');
            DWORD read = 0;
            if (!WinHttpReadData(request, chunk.data(), available, &read)) break;
            chunk.resize(read); body += chunk;
        } while (available);
    }
    if (request) WinHttpCloseHandle(request);
    WinHttpCloseHandle(connect); WinHttpCloseHandle(session);
    return body;
}

static void OpenUrl(const std::wstring& url) {
    ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

static bool LaunchVibeCraft(const fs::path& root, std::string& status) {
    fs::path exe = root / L"VibeCraft.exe";
    if (!fs::exists(exe)) { status = "Не найден VibeCraft.exe рядом с лаунчером"; return false; }
    auto result = reinterpret_cast<std::intptr_t>(
        ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, root.c_str(), SW_SHOWNORMAL));
    status = result > 32 ? "VibeCraft запускается..." : "Не удалось запустить VibeCraft.exe";
    return result > 32;
}

static bool LaunchMinecraft(std::string& status) {
    wchar_t* local = nullptr;
    size_t len = 0;
    _wdupenv_s(&local, &len, L"LOCALAPPDATA");
    std::vector<fs::path> candidates;
    if (local) {
        candidates.emplace_back(fs::path(local) / L"Programs/Minecraft Launcher/MinecraftLauncher.exe");
        free(local);
    }
    wchar_t* pf = nullptr;
    _wdupenv_s(&pf, &len, L"ProgramFiles");
    if (pf) { candidates.emplace_back(fs::path(pf) / L"Minecraft Launcher/MinecraftLauncher.exe"); free(pf); }
    wchar_t* pf86 = nullptr;
    _wdupenv_s(&pf86, &len, L"ProgramFiles(x86)");
    if (pf86) { candidates.emplace_back(fs::path(pf86) / L"Minecraft Launcher/MinecraftLauncher.exe"); free(pf86); }

    for (const auto& exe : candidates) {
        if (fs::exists(exe)) {
            auto result = reinterpret_cast<std::intptr_t>(
                ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
            if (result > 32) { status = "Открыт официальный Minecraft Launcher"; return true; }
        }
    }
    OpenUrl(L"minecraft://");
    status = "Пробую открыть Minecraft Launcher. Если он не установлен, установи официальный лаунчер.";
    return true;
}
#endif

static void DrawBlockArt(ImDrawList* dl, ImVec2 p, float scale, bool vibe) {
    const ImU32 grass = vibe ? IM_COL32(66, 205, 157, 255) : IM_COL32(91, 190, 75, 255);
    const ImU32 dirt = IM_COL32(132, 83, 53, 255);
    const ImU32 side = IM_COL32(79, 53, 40, 255);
    float s = scale;
    ImVec2 top[4] = {{p.x,p.y+s*.25f},{p.x+s*.5f,p.y},{p.x+s,p.y+s*.25f},{p.x+s*.5f,p.y+s*.5f}};
    dl->AddConvexPolyFilled(top, 4, grass);
    dl->AddQuadFilled({p.x,p.y+s*.25f},{p.x+s*.5f,p.y+s*.5f},{p.x+s*.5f,p.y+s},{p.x,p.y+s*.75f},dirt);
    dl->AddQuadFilled({p.x+s*.5f,p.y+s*.5f},{p.x+s,p.y+s*.25f},{p.x+s,p.y+s*.75f},{p.x+s*.5f,p.y+s},side);
    dl->AddLine(top[0],top[1],IM_COL32(255,255,255,35),1.5f);
}

static bool BigButton(const char* label, ImVec2 size, ImU32 color) {
    ImGui::PushStyleColor(ImGuiCol_Button, color);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(75,145,225,255));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(45,105,185,255));
    bool pressed = ImGui::Button(label, size);
    ImGui::PopStyleColor(3);
    return pressed;
}

int main() {
    if (!glfwInit()) return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    GLFWwindow* window = glfwCreateWindow(1180, 760, "VibeCraft Launcher 1.2", nullptr, nullptr);
    if (!window) { glfwTerminate(); return 1; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
#ifdef _WIN32
    ImFont* russianFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 18.0f, nullptr, io.Fonts->GetGlyphRangesCyrillic());
    if (russianFont) io.FontDefault = russianFont;
#endif
    ImGui::StyleColorsDark();
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding = 14; st.FrameRounding = 8; st.GrabRounding = 8;
    st.WindowPadding = ImVec2(22, 20); st.ItemSpacing = ImVec2(12, 12);
    st.Colors[ImGuiCol_WindowBg] = ImVec4(.045f,.055f,.075f,1);
    st.Colors[ImGuiCol_FrameBg] = ImVec4(.10f,.14f,.20f,1);
    st.Colors[ImGuiCol_Button] = ImVec4(.12f,.30f,.50f,1);
    st.Colors[ImGuiCol_ButtonHovered] = ImVec4(.18f,.42f,.68f,1);
    st.Colors[ImGuiCol_Header] = ImVec4(.12f,.30f,.50f,1);
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 130");

    int page = 0, selectedGame = 0;
    char nickname[64] = "Player", search[128] = "sodium";
    std::string status = "Готово";
    std::vector<ModProject> projects;
    std::vector<fs::path> mods;
    fs::path root = fs::current_path(), modsDir = root / "mods";
    std::error_code ec; fs::create_directories(modsDir, ec);
    auto refreshMods = [&]() {
        mods.clear(); std::error_code e;
        if (!fs::exists(modsDir,e)) return;
        for (const auto& x : fs::directory_iterator(modsDir,e))
            if (x.is_regular_file() && x.path().extension()==".jar") mods.push_back(x.path());
        std::sort(mods.begin(),mods.end());
    };
    refreshMods();
    const double appStarted = glfwGetTime();
    const float splashDuration = 2.45f;

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        ImGui_ImplOpenGL3_NewFrame(); ImGui_ImplGlfw_NewFrame(); ImGui::NewFrame();
        ImVec2 display = io.DisplaySize;
        const float elapsed = static_cast<float>(glfwGetTime()-appStarted);

        if (elapsed < splashDuration) {
            ImDrawList* dl = ImGui::GetBackgroundDrawList();
            dl->AddRectFilled({0,0},display,IM_COL32(9,14,24,255));
            for (int i=0;i<24;i++) {
                float x = fmodf(i*173.0f + elapsed*24.0f, display.x);
                float y = fmodf(i*91.0f + 25.0f, display.y);
                dl->AddCircleFilled({x,y},1.5f,IM_COL32(130,180,235,70));
            }
            const float cx=display.x*.5f, cy=display.y*.48f;
            DrawBlockArt(dl,{cx-52,cy-72},104,true);
            dl->AddText(io.FontDefault,{32,cx-120,cy+74},IM_COL32(245,248,255,255),"VibeCraft Launcher");
            const char* launchText="ЗАПУСК";
            ImVec2 ts=io.FontDefault->CalcTextSizeA(18,FLT_MAX,0,launchText);
            dl->AddText(io.FontDefault,18,{cx-ts.x*.5f,cy+125},IM_COL32(155,190,225,255),launchText);
            float progress=std::clamp(elapsed/splashDuration,0.0f,1.0f);
            float eased=progress*progress*(3.0f-2.0f*progress);
            // The startup ribbon peels away diagonally, revealing the launcher beneath.
            float ribbonY = cy-112 - eased*display.y*1.25f;
            float ribbonH = 104.0f*(1.0f-.22f*eased);
            float ribbonX = -40.0f + eased*display.x*.30f;
            ImVec2 a{ribbonX,ribbonY}, b{display.x+50,ribbonY-38*eased};
            ImVec2 c{display.x+50,ribbonY+ribbonH-38*eased}, d{ribbonX,ribbonY+ribbonH};
            dl->AddQuadFilled(a,b,c,d,IM_COL32(31,92,151,245));
            dl->AddLine(a,b,IM_COL32(120,190,245,255),2);
            dl->AddLine(d,c,IM_COL32(8,38,72,255),3);
            float foldX = ribbonX + (display.x+90-ribbonX)*.62f;
            dl->AddTriangleFilled({foldX,ribbonY-8},{foldX+48,ribbonY+24},{foldX,ribbonY+58},IM_COL32(12,43,76,230));
            dl->AddText(io.FontDefault,23,{cx-70,ribbonY+30},IM_COL32(255,255,255,255),"VIBECRAFT");
            dl->AddText(io.FontDefault,14,{cx-40,display.y-45},IM_COL32(125,150,180,220),"Загрузка...");
        } else {
            ImGui::SetNextWindowPos({0,0}); ImGui::SetNextWindowSize(display);
            ImGui::Begin("LauncherRoot",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|
                ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoSavedSettings);
            ImGui::BeginChild("Sidebar",{205,0},true);
            ImGui::TextColored({.45f,.72f,1,1},"VIBECRAFT");
            ImGui::TextDisabled("LAUNCHER 1.2");
            ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
            const char* nav[]={"Главная","Мои моды","Viberinth","Настройки"};
            for(int i=0;i<4;i++) if(ImGui::Selectable(nav[i],page==i,0,{175,42})) page=i;
            ImGui::SetCursorPosY(ImGui::GetWindowHeight()-55);
            ImGui::TextDisabled("Версия 1.2 • Windows");
            ImGui::EndChild();
            ImGui::SameLine();
            ImGui::BeginChild("Content",{0,0},false);
            if(page==0) {
                ImGui::Text("Добро пожаловать!");
                ImGui::TextDisabled("Выбери игру, в которую хочешь играть.");
                ImGui::Spacing();
                float cardW=(ImGui::GetContentRegionAvail().x-18)/2;
                ImGui::BeginChild("MinecraftCard",{cardW,300},true);
                ImDrawList* d=ImGui::GetWindowDrawList(); ImVec2 p=ImGui::GetCursorScreenPos();
                d->AddRectFilled(p,{p.x+cardW-24,p.y+132},IM_COL32(62,115,75,255),10);
                d->AddRectFilled({p.x,p.y+82},{p.x+cardW-24,p.y+132},IM_COL32(92,64,48,255),0);
                DrawBlockArt(d,{p.x+cardW*.5f-45,p.y+22},90,false);
                ImGui::Dummy({1,145});
                ImGui::Text("Minecraft Original");
                ImGui::TextDisabled("Официальная Minecraft Java Edition");
                ImGui::Spacing();
                if(BigButton("ИГРАТЬ В MINECRAFT",{cardW-48,44},IM_COL32(54,128,78,255))) {
#ifdef _WIN32
                    LaunchMinecraft(status);
#else
                    status="Официальный лаунчер можно открыть в Windows.";
#endif
                }
                ImGui::EndChild();
                ImGui::SameLine();
                ImGui::BeginChild("VibeCard",{cardW,300},true);
                p=ImGui::GetCursorScreenPos(); d=ImGui::GetWindowDrawList();
                d->AddRectFilled(p,{p.x+cardW-24,p.y+132},IM_COL32(43,83,130,255),10);
                d->AddRectFilled({p.x,p.y+82},{p.x+cardW-24,p.y+132},IM_COL32(88,59,48,255),0);
                DrawBlockArt(d,{p.x+cardW*.5f-45,p.y+22},90,true);
                ImGui::Dummy({1,145});
                ImGui::Text("VibeCraft");
                ImGui::TextDisabled("Наша собственная игра");
                ImGui::Spacing();
                if(BigButton("ИГРАТЬ В VIBECRAFT",{cardW-48,44},IM_COL32(42,112,185,255))) {
#ifdef _WIN32
                    LaunchVibeCraft(root,status);
#else
                    status="Запуск VibeCraft доступен в Windows-сборке.";
#endif
                }
                ImGui::EndChild();
                ImGui::Spacing(); ImGui::Separator();
                ImGui::Text("Профиль игрока");
                ImGui::SetNextItemWidth(280); ImGui::InputText("Офлайн-никнейм",nickname,sizeof(nickname));
                ImGui::TextDisabled("Лицензионный аккаунт Microsoft подключается через официальный OAuth — вход пока не реализован.");
            } else if(page==1) {
                ImGui::Text("Мои моды"); ImGui::TextDisabled("Файлы .jar в папке mods рядом с лаунчером.");
                if(ImGui::Button("Обновить список")) refreshMods();
                ImGui::SameLine();
#ifdef _WIN32
                if(ImGui::Button("Открыть папку")) OpenUrl(modsDir.wstring());
#endif
                ImGui::Separator();
                if(mods.empty()) ImGui::TextDisabled("Модов пока нет. Помести .jar-файлы в папку mods.");
                for(size_t i=0;i<mods.size();i++) {
                    ImGui::PushID(static_cast<int>(i));
                    ImGui::Text("%s",PathText(mods[i].filename()).c_str()); ImGui::SameLine();
                    if(ImGui::Button("Удалить")) { std::error_code e; fs::remove(mods[i],e); status=e?"Не удалось удалить мод":"Мод удалён"; refreshMods(); ImGui::PopID(); break; }
                    ImGui::PopID();
                }
            } else if(page==2) {
                ImGui::Text("Viberinth"); ImGui::TextDisabled("Каталог модов из Modrinth. Проекты и файлы принадлежат их авторам.");
                ImGui::SetNextItemWidth(350); ImGui::InputText("Поиск",search,sizeof(search)); ImGui::SameLine();
                if(ImGui::Button("Найти")) {
#ifdef _WIN32
                    projects.clear(); try {
                        auto data=json::parse(SearchModrinth(search));
                        for(const auto& hit:data.value("hits",json::array()))
                            projects.push_back({hit.value("title",std::string("Без названия")),hit.value("description",std::string()),hit.value("slug",std::string())});
                        status="Найдено проектов: "+std::to_string(projects.size());
                    } catch(...) { status="Не удалось загрузить каталог. Проверь интернет."; }
#else
                    status="Поиск доступен в Windows-сборке.";
#endif
                }
                ImGui::Separator();
                for(const auto& pr:projects) {
                    ImGui::PushID(pr.slug.c_str()); ImGui::Text("%s",pr.title.c_str());
                    ImGui::TextWrapped("%s",pr.description.c_str());
                    if(ImGui::Button("Открыть на Modrinth")) {
#ifdef _WIN32
                        OpenUrl(std::wstring(L"https://modrinth.com/mod/")+std::wstring(pr.slug.begin(),pr.slug.end()));
#endif
                    }
                    ImGui::Separator(); ImGui::PopID();
                }
                if(projects.empty()) ImGui::TextDisabled("Введи название мода и нажми «Найти».");
            } else {
                ImGui::Text("Настройки"); ImGui::TextDisabled("Настройки лаунчера");
                ImGui::BulletText("Язык интерфейса: русский");
                ImGui::BulletText("Папка модов: %s",PathText(modsDir).c_str());
                ImGui::BulletText("Анимация заставки включена");
                ImGui::Separator();
                ImGui::Text("Создатели");
                ImGui::BulletText("smerk3r");
                ImGui::BulletText("vibecoder_");
                ImGui::BulletText("ItzRealJudelow");
            }
            ImGui::SetCursorPosY(ImGui::GetWindowHeight()-38);
            ImGui::Separator(); ImGui::TextDisabled("%s",status.c_str());
            ImGui::EndChild(); ImGui::End();
        }

        ImGui::Render();
        int w=0,h=0; glfwGetFramebufferSize(window,&w,&h); glViewport(0,0,w,h);
        glClearColor(.035f,.045f,.065f,1); glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }
    ImGui_ImplOpenGL3_Shutdown(); ImGui_ImplGlfw_Shutdown(); ImGui::DestroyContext();
    glfwDestroyWindow(window); glfwTerminate(); return 0;
}
