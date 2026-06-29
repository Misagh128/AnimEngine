#pragma once
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <GLFW/glfw3.h>
#include <functional>
#include <string>
#include "../ui/LogPanel.h"
#include "../core/PathUtils.h"
#include "../../external/icons/IconsFontAwesome6.h"

class UI {
public:
    void init(GLFWwindow* window) {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();

        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

        // imgui.ini next to exe — survives working-dir changes (مورد ۵)
        static std::string iniPath = getExeDir() + "imgui.ini";
        io.IniFilename = iniPath.c_str();

        _loadFont(io);
        ImGui::StyleColorsDark();
        _applyStyle();

        ImGui_ImplGlfw_InitForOpenGL(window, true);
        ImGui_ImplOpenGL3_Init("#version 330");
        _redirectLogs();
    }

    void beginFrame() {
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
    }

    void endFrame() {
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }

    void cleanup() {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
    }

    void beginDockspace(float menuBarH = 0.0f, float statusBarH = 24.0f) {
        ImGuiViewport* vp = ImGui::GetMainViewport();
        ImVec2 pos  = vp->Pos;
        ImVec2 size = vp->Size;
        float top = menuBarH > 0.0f ? menuBarH : m_menuBarHeight;
        pos.y  += top;
        size.y -= top + statusBarH;

        ImGui::SetNextWindowPos(pos);
        ImGui::SetNextWindowSize(size);
        ImGui::SetNextWindowViewport(vp->ID);

        ImGuiWindowFlags flags =
            ImGuiWindowFlags_NoTitleBar            |
            ImGuiWindowFlags_NoCollapse            |
            ImGuiWindowFlags_NoResize              |
            ImGuiWindowFlags_NoMove                |
            ImGuiWindowFlags_NoBringToFrontOnFocus |
            ImGuiWindowFlags_NoNavFocus            |
            ImGuiWindowFlags_NoBackground          |
            ImGuiWindowFlags_NoDocking;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,   0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,    ImVec2(0, 0));
        ImGui::Begin("DockSpace", nullptr, flags);
        ImGui::PopStyleVar(3);
        ImGuiID id = ImGui::GetID("MainDockSpace");
        ImGui::DockSpace(id, ImVec2(0, 0), ImGuiDockNodeFlags_PassthruCentralNode);
        ImGui::End();
    }

    static void pushCheckboxStyle() {
        ImGui::PushStyleColor(ImGuiCol_FrameBg,        ImVec4(0.18f,  0.18f,  0.17f,  1.0f));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.851f, 0.467f, 0.341f, 0.35f));
        ImGui::PushStyleColor(ImGuiCol_FrameBgActive,  ImVec4(0.851f, 0.467f, 0.341f, 0.85f));
        ImGui::PushStyleColor(ImGuiCol_CheckMark,      ImVec4(1.0f,   1.0f,   1.0f,   1.0f));
    }
    static void popCheckboxStyle() { ImGui::PopStyleColor(4); }

private:
    float m_menuBarHeight = 0.0f;

    void _loadFont(ImGuiIO& io) {
        std::string base = getExeDir();  // always next to exe

        // Try Inter font from assets/ next to exe
        const std::string fontPaths[] = {
            base + "assets/fonts/Inter/static/Inter_18pt-Regular.ttf",
            base + "assets/fonts/Inter/Inter_18pt-Regular.ttf",
            base + "assets/fonts/Inter_18pt-Regular.ttf",
            base + "assets/fonts/Inter-Regular.ttf",
            ""
        };

        ImFontConfig cfg;
        cfg.OversampleH        = 4;
        cfg.OversampleV        = 4;
        cfg.PixelSnapH         = false;
        cfg.RasterizerMultiply = 1.0f;

        bool loaded = false;
        for (int i = 0; !fontPaths[i].empty(); i++) {
            FILE* f = fopen(fontPaths[i].c_str(), "rb");
            if (f) {
                fclose(f);
                io.Fonts->AddFontFromFileTTF(fontPaths[i].c_str(), 14.0f, &cfg);
                loaded = true;
                printf("[UI] Font loaded: %s\n", fontPaths[i].c_str());
                break;
            }
        }
        if (!loaded) {
            cfg.SizePixels = 14.0f;
            io.Fonts->AddFontDefault(&cfg);
            printf("[UI] Inter not found — using default font\n");
        }

        // Font Awesome icons
        // CMakeLists copies external/icons/ → <exe>/assets/icons/
        // Also check legacy locations in case user placed it manually
        const std::string faPaths[] = {
            base + "assets/icons/fa-solid-900.ttf",
            base + "assets/fonts/fa-solid-900.ttf",
            base + "assets/fa-solid-900.ttf",
            ""
        };
        for (int i = 0; !faPaths[i].empty(); i++) {
            FILE* f = fopen(faPaths[i].c_str(), "rb");
            if (f) {
                fclose(f);
                ImFontConfig faCfg;
                faCfg.MergeMode        = true;
                faCfg.PixelSnapH       = true;
                faCfg.GlyphMinAdvanceX = 14.0f;
                static const ImWchar faRanges[] = { ICON_MIN_FA, ICON_MAX_16_FA, 0 };
                io.Fonts->AddFontFromFileTTF(faPaths[i].c_str(), 13.0f, &faCfg, faRanges);
                printf("[UI] Font Awesome 6 loaded: %s\n", faPaths[i].c_str());
                break;
            }
        }
    }

    void _redirectLogs() {
        redirectLogsToPanel();
    }

    void _applyStyle() {
        ImGuiStyle& s = ImGui::GetStyle();
        s.WindowRounding          = 6.0f;
        s.FrameRounding           = 4.0f;
        s.PopupRounding           = 6.0f;
        s.ScrollbarRounding       = 99.0f;
        s.GrabRounding            = 99.0f;
        s.TabRounding             = 4.0f;
        s.ChildRounding           = 4.0f;
        s.ItemSpacing             = ImVec2(8, 5);
        s.WindowPadding           = ImVec2(10, 10);
        s.FramePadding            = ImVec2(6, 4);
        s.DockingSeparatorSize    = 1.0f;
        s.WindowMenuButtonPosition = ImGuiDir_None;
        s.ScrollbarSize           = 8.0f;
        s.GrabMinSize             = 40.0f;
        s.TabBarBorderSize        = 0.0f;
        s.SeparatorTextBorderSize = 1.0f;

        const ImVec4 accent    = ImVec4(0.851f, 0.467f, 0.341f, 1.000f);
        const ImVec4 accentHov = ImVec4(0.920f, 0.550f, 0.420f, 1.000f);
        const ImVec4 accentAct = ImVec4(0.780f, 0.400f, 0.280f, 1.000f);
        const ImVec4 bg        = ImVec4(0.122f, 0.122f, 0.118f, 1.000f);
        const ImVec4 bgPanel   = ImVec4(0.145f, 0.145f, 0.141f, 1.000f);
        const ImVec4 bgPopup   = ImVec4(0.110f, 0.110f, 0.106f, 1.000f);
        const ImVec4 frame     = ImVec4(0.180f, 0.180f, 0.176f, 1.000f);
        const ImVec4 frameHov  = ImVec4(0.220f, 0.220f, 0.216f, 1.000f);
        const ImVec4 title     = ImVec4(0.098f, 0.098f, 0.094f, 1.000f);
        const ImVec4 titleAct  = ImVec4(0.122f, 0.122f, 0.118f, 1.000f);
        const ImVec4 sep       = ImVec4(0.220f, 0.220f, 0.216f, 1.000f);
        const ImVec4 text      = ImVec4(0.900f, 0.890f, 0.870f, 1.000f);
        const ImVec4 textDis   = ImVec4(0.500f, 0.490f, 0.470f, 1.000f);
        const ImVec4 hdrSel    = ImVec4(0.851f, 0.467f, 0.341f, 0.300f);
        const ImVec4 hdrHov    = ImVec4(0.851f, 0.467f, 0.341f, 0.180f);
        const ImVec4 tab       = ImVec4(0.145f, 0.145f, 0.141f, 1.000f);
        const ImVec4 tabAct    = ImVec4(0.180f, 0.180f, 0.176f, 1.000f);
        const ImVec4 tabHov    = ImVec4(0.851f, 0.467f, 0.341f, 0.200f);
        const ImVec4 scrBg     = ImVec4(0.098f, 0.098f, 0.094f, 0.600f);
        const ImVec4 scrGrab   = ImVec4(0.280f, 0.280f, 0.270f, 1.000f);
        const ImVec4 scrHov    = ImVec4(0.851f, 0.467f, 0.341f, 0.700f);
        const ImVec4 btnBg     = ImVec4(0.200f, 0.200f, 0.196f, 1.000f);
        const ImVec4 btnHov    = ImVec4(0.851f, 0.467f, 0.341f, 0.700f);

        ImVec4* c = s.Colors;
        c[ImGuiCol_Text]                  = text;
        c[ImGuiCol_TextDisabled]          = textDis;
        c[ImGuiCol_WindowBg]              = bg;
        c[ImGuiCol_ChildBg]               = bgPanel;
        c[ImGuiCol_PopupBg]               = bgPopup;
        c[ImGuiCol_Border]                = sep;
        c[ImGuiCol_BorderShadow]          = ImVec4(0,0,0,0);
        c[ImGuiCol_FrameBg]               = frame;
        c[ImGuiCol_FrameBgHovered]        = frameHov;
        c[ImGuiCol_FrameBgActive]         = ImVec4(0.851f, 0.467f, 0.341f, 0.700f);
        c[ImGuiCol_TitleBg]               = title;
        c[ImGuiCol_TitleBgActive]         = titleAct;
        c[ImGuiCol_TitleBgCollapsed]      = title;
        c[ImGuiCol_MenuBarBg]             = title;
        c[ImGuiCol_ScrollbarBg]           = scrBg;
        c[ImGuiCol_ScrollbarGrab]         = scrGrab;
        c[ImGuiCol_ScrollbarGrabHovered]  = scrHov;
        c[ImGuiCol_ScrollbarGrabActive]   = accent;
        c[ImGuiCol_CheckMark]             = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
        c[ImGuiCol_SliderGrab]            = accent;
        c[ImGuiCol_SliderGrabActive]      = accentAct;
        c[ImGuiCol_Button]                = btnBg;
        c[ImGuiCol_ButtonHovered]         = btnHov;
        c[ImGuiCol_ButtonActive]          = accentAct;
        c[ImGuiCol_Header]                = hdrSel;
        c[ImGuiCol_HeaderHovered]         = hdrHov;
        c[ImGuiCol_HeaderActive]          = hdrSel;
        c[ImGuiCol_Separator]             = sep;
        c[ImGuiCol_SeparatorHovered]      = accent;
        c[ImGuiCol_SeparatorActive]       = accentAct;
        c[ImGuiCol_ResizeGrip]            = ImVec4(0,0,0,0);
        c[ImGuiCol_ResizeGripHovered]     = accent;
        c[ImGuiCol_ResizeGripActive]      = accentAct;
        c[ImGuiCol_Tab]                   = tab;
        c[ImGuiCol_TabHovered]            = tabHov;
        c[ImGuiCol_TabActive]             = tabAct;
        c[ImGuiCol_TabUnfocused]          = tab;
        c[ImGuiCol_TabUnfocusedActive]    = tabAct;
        c[ImGuiCol_DockingPreview]        = ImVec4(0.851f, 0.467f, 0.341f, 0.500f);
        c[ImGuiCol_DockingEmptyBg]        = bg;
        c[ImGuiCol_PlotLines]             = accent;
        c[ImGuiCol_PlotLinesHovered]      = accentHov;
        c[ImGuiCol_PlotHistogram]         = accent;
        c[ImGuiCol_PlotHistogramHovered]  = accentHov;
        c[ImGuiCol_TableHeaderBg]         = title;
        c[ImGuiCol_TableBorderStrong]     = sep;
        c[ImGuiCol_TableBorderLight]      = frame;
        c[ImGuiCol_TableRowBg]            = ImVec4(0,0,0,0);
        c[ImGuiCol_TableRowBgAlt]         = ImVec4(1,1,1,0.03f);
        c[ImGuiCol_TextSelectedBg]        = ImVec4(0.851f, 0.467f, 0.341f, 0.350f);
        c[ImGuiCol_NavHighlight]          = accent;
        c[ImGuiCol_ModalWindowDimBg]      = ImVec4(0,0,0,0.500f);
        c[ImGuiCol_NavWindowingHighlight] = ImVec4(0.851f, 0.467f, 0.341f, 0.700f);
        c[ImGuiCol_NavWindowingDimBg]     = ImVec4(0.0f,  0.0f,  0.0f,  0.200f);
    }
};
