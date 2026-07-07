#include "menu.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_opengl2.h"
#include <string>
#include <vector>
#include <cfloat>
#include <cmath>

namespace Config {
    bool menuOpen = true;

    bool killAuraEnabled = false;
    bool antiKbEnabled = false;
    bool safeWalkEnabled = false;
    int  safeWalkMode = 0;
    bool safeWalkAutoClick = true;
    float safeWalkClickDelay = 290.0f;
    float breezilySlowdown = 0.50f;

    bool  wTapEnabled = true;
    bool  autoCritEnabled = false;
    bool  blockHitEnabled = false;
    float blockHitChance = 0.3f;
    float minCps = 9.0f;
    float maxCps = 13.0f;
    float rotationSpeed = 0.65f;
    float attackAngle = 12.0f;
    float baseReach = 3.0f;
    float reachVariance = 0.2f;

    bool  antiBotEnabled = false;
    bool  autoClickerEnabled = false;
    bool  acLeftClick = true;
    bool  acRightClick = false;
    float acMinCps = 8.0f;
    float acMaxCps = 14.0f;
    bool  acButterfly = true;
    bool  acBreakBlocks = true;
    bool  acJitter = false;

    float kbHumanErrorChance = 0.10f;
    float kbReductionBase = 0.6f;
    float kbReductionVariance = 0.2f;
    float kbVerticalMultiplier = 1.0f;

    int killAuraKey = -1;
    int safeWalkKey = -1;
    int antiBotKey = -1;
    int autoClickerKey = -1;
    int antiKbKey = -1;
}

namespace Menu {

    static const ImVec4 COL_BG = ImVec4(0.02f, 0.02f, 0.06f, 0.96f);
    static const ImVec4 COL_PANEL_BG = ImVec4(0.04f, 0.04f, 0.08f, 0.80f);
    static const ImVec4 COL_OUTLINE_1 = ImVec4(0.0f, 0.8f, 1.0f, 0.8f);
    static const ImVec4 COL_OUTLINE_2 = ImVec4(1.0f, 0.2f, 0.8f, 0.8f);
    static const ImVec4 COL_ACCENT = ImVec4(0.0f, 0.8f, 1.0f, 1.0f);  
    static const ImVec4 COL_ACCENT_2 = ImVec4(1.0f, 0.2f, 0.8f, 1.0f);
    static const ImVec4 COL_ACCENT_DIM = ImVec4(0.0f, 0.8f, 1.0f, 0.35f);
    static const ImVec4 COL_ENABLED_TXT = ImVec4(0.2f, 1.0f, 0.5f, 1.0f);
    static const ImVec4 COL_DISABLED_TXT = ImVec4(1.0f, 0.3f, 0.4f, 1.0f);
    static const ImVec4 COL_TEXT_MAIN = ImVec4(0.95f, 0.95f, 1.0f, 1.0f);
    static const ImVec4 COL_TEXT_DIM = ImVec4(0.6f, 0.7f, 0.9f, 1.0f);
    static const ImVec4 COL_GOLD = ImVec4(1.00f, 0.82f, 0.30f, 1.0f);
    static const ImVec4 COL_HOVER = ImVec4(1.0f, 0.2f, 0.8f, 0.15f);

    static int* s_captureTargetPtr = nullptr;
    static int  s_captureArmDelay = 0;

    static bool s_lastKillAuraKey = false;
    static bool s_lastSafeWalkKey = false;
    static bool s_lastAntiBotKey = false;
    static bool s_lastAutoClickerKey = false;
    static bool s_lastAntiKbKey = false;

    static std::string GetKeyName(int vKey)
    {
        if (vKey < 0) return "None";
        switch (vKey)
        {
        case VK_LBUTTON:  return "LMB";
        case VK_RBUTTON:  return "RMB";
        case VK_MBUTTON:  return "MMB";
        case VK_XBUTTON1: return "Mouse4";
        case VK_XBUTTON2: return "Mouse5";
        case VK_BACK:     return "Backspace";
        case VK_TAB:      return "Tab";
        case VK_RETURN:   return "Enter";
        case VK_SHIFT:    return "Shift";
        case VK_LSHIFT:   return "L-Shift";
        case VK_RSHIFT:   return "R-Shift";
        case VK_CONTROL:  return "Ctrl";
        case VK_MENU:     return "Alt";
        case VK_CAPITAL:  return "CapsLock";
        case VK_ESCAPE:   return "Escape";
        case VK_SPACE:    return "Space";
        case VK_INSERT:   return "Insert";
        case VK_DELETE:   return "Delete";
        case VK_HOME:     return "Home";
        case VK_END:      return "End";
        }
        if (vKey >= '0' && vKey <= '9') { return std::string(1, (char)vKey); }
        if (vKey >= 'A' && vKey <= 'Z') { return std::string(1, (char)vKey); }
        if (vKey >= VK_F1 && vKey <= VK_F24) return "F" + std::to_string(vKey - VK_F1 + 1);
        char buf[16]; snprintf(buf, sizeof(buf), "0x%02X", vKey);
        return std::string(buf);
    }

    static void PollKeybindCapture()
    {
        if (s_captureTargetPtr == nullptr) return;
        if (s_captureArmDelay < 8) { s_captureArmDelay++; return; }

        for (int key = 0x01; key <= 0xFE; key++)
        {
            if (key == VK_LBUTTON) continue;

            if (key == VK_ESCAPE)
            {
                if (GetAsyncKeyState(key) & 0x8000)
                {
                    *s_captureTargetPtr = -1;
                    s_captureTargetPtr = nullptr;
                    s_captureArmDelay = 0;
                    return;
                }
                continue;
            }

            if (GetAsyncKeyState(key) & 0x8000)
            {
                *s_captureTargetPtr = key;
                s_captureTargetPtr = nullptr;
                s_captureArmDelay = 0;
                break;
            }
        }
    }

    static void PollModuleToggles()
    {
        if (s_captureTargetPtr != nullptr) return;

        auto edge = [](int key, bool& last, bool& flag)
            {
                if (key < 0) { last = false; return; }
                bool cur = (GetAsyncKeyState(key) & 0x8000) != 0;
                if (cur && !last) flag = !flag;
                last = cur;
            };

        edge(Config::killAuraKey, s_lastKillAuraKey, Config::killAuraEnabled);
        edge(Config::safeWalkKey, s_lastSafeWalkKey, Config::safeWalkEnabled);
        edge(Config::antiBotKey, s_lastAntiBotKey, Config::antiBotEnabled);
        edge(Config::autoClickerKey, s_lastAutoClickerKey, Config::autoClickerEnabled);
        edge(Config::antiKbKey, s_lastAntiKbKey, Config::antiKbEnabled);
    }

    static void KeybindRow(const char* label, int* keyVar)
    {
        ImGui::PushID(keyVar);
        bool capturingThis = (s_captureTargetPtr == keyVar);

        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(COL_TEXT_DIM, "%s", label);

        std::string display = capturingThis
            ? "Press a key..."
            : ("[ " + GetKeyName(*keyVar) + " ]");

        const float pillW = capturingThis ? 190.0f : 130.0f;
        float avail = ImGui::GetContentRegionAvail().x;
        ImGui::SameLine(0.0f, avail - pillW > 4.0f ? avail - pillW : 4.0f);

        ImGui::PushStyleColor(ImGuiCol_Button,
            capturingThis
            ? ImVec4(COL_ACCENT_2.x, COL_ACCENT_2.y, COL_ACCENT_2.z, 0.55f)
            : ImVec4(0.05f, 0.05f, 0.1f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, COL_HOVER);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, COL_ACCENT_2);
        ImGui::PushStyleColor(ImGuiCol_Border, COL_ACCENT);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.5f);

        if (ImGui::Button(display.c_str(), ImVec2(pillW, 26.0f)))
        {
            if (s_captureTargetPtr == nullptr)
            {
                s_captureTargetPtr = keyVar;
                s_captureArmDelay = 0;
            }
        }

        ImGui::PopStyleVar();
        ImGui::PopStyleColor(4);

        if (capturingThis)
        {
            ImGui::SameLine();
            ImGui::TextColored(COL_ACCENT_2, "(Esc to unbind)");
        }

        ImGui::PopID();
    }

    static ImVec2 TextSizePx(ImFont* font, float pixelSize, const char* text)
    {
        return font->CalcTextSizeA(pixelSize, FLT_MAX, 0.0f, text);
    }

    static void DrawTextPx(ImDrawList* dl, ImFont* font, float pixelSize, ImVec2 pos, ImU32 col, const char* text, bool shadow = true)
    {
        if (shadow)
            dl->AddText(font, pixelSize, ImVec2(pos.x + 1.0f, pos.y + 1.0f), IM_COL32(0, 0, 0, 200), text);
        dl->AddText(font, pixelSize, pos, col, text);
    }

    struct FeatureEntry { const char* name; bool enabled; };

    static void DrawActiveFeaturesList()
    {
        std::vector<FeatureEntry> entries = {
            { "KillAura",    Config::killAuraEnabled   },
            { "SafeWalk",    Config::safeWalkEnabled   },
            { "AntiBot",     Config::antiBotEnabled    },
            { "AutoClicker", Config::autoClickerEnabled},
            { "Anti-KB",     Config::antiKbEnabled     },
        };

        std::vector<const char*> active;
        for (auto& e : entries) if (e.enabled) active.push_back(e.name);
        if (active.empty()) return;

        ImFont* font = ImGui::GetFont();
        const float headerSize = font->FontSize * 0.85f;
        const float itemSize = font->FontSize * 1.05f;
        const float padding = 14.0f;
        const float rowGap = 8.0f;
        const float dotGap = 14.0f;

        const char* headerLabel = "ACTIVE MODULES";
        ImVec2 headerSz = TextSizePx(font, headerSize, headerLabel);

        float maxW = headerSz.x;
        for (auto n : active)
        {
            float w = TextSizePx(font, itemSize, n).x + dotGap;
            if (w > maxW) maxW = w;
        }

        float rowH = itemSize + 4.0f;
        float boxW = maxW + padding * 2.0f;
        float boxH = headerSize + 12.0f + (float)active.size() * (rowH + rowGap) - rowGap + padding * 2.0f;

        ImVec2 bMin = ImVec2(12.0f, 12.0f);
        ImVec2 bMax = ImVec2(bMin.x + boxW, bMin.y + boxH);

        ImDrawList* dl = ImGui::GetBackgroundDrawList();

        dl->AddRectFilled(ImVec2(bMin.x + 4.0f, bMin.y + 5.0f), ImVec2(bMax.x + 4.0f, bMax.y + 5.0f),
            IM_COL32(0, 0, 0, 140), 12.0f);
        dl->AddRectFilled(bMin, bMax, IM_COL32(10, 8, 20, 235), 12.0f);

        dl->AddRect(bMin, bMax, ImGui::GetColorU32(COL_ACCENT), 12.0f, 0, 2.0f);

        dl->AddRectFilledMultiColor(
            ImVec2(bMin.x, bMin.y), ImVec2(bMax.x, bMin.y + 4.0f),
            ImGui::GetColorU32(COL_ACCENT_2), ImGui::GetColorU32(COL_ACCENT),
            ImGui::GetColorU32(COL_ACCENT), ImGui::GetColorU32(COL_ACCENT_2)
        );

        float x = bMin.x + padding;
        float y = bMin.y + padding;

        DrawTextPx(dl, font, headerSize, ImVec2(x, y), ImGui::GetColorU32(COL_ACCENT), headerLabel, false);
        y += headerSize + 12.0f;

        for (auto name : active)
        {
            float dotY = y + itemSize * 0.5f - 1.0f;
            dl->AddCircleFilled(ImVec2(x + 4.0f, dotY), 4.0f, ImGui::GetColorU32(COL_ACCENT_2));
            dl->AddCircle(ImVec2(x + 4.0f, dotY), 6.0f, ImGui::GetColorU32(ImVec4(COL_ACCENT_2.x, COL_ACCENT_2.y, COL_ACCENT_2.z, 0.5f)), 12, 1.5f);

            DrawTextPx(dl, font, itemSize, ImVec2(x + dotGap, y), ImGui::GetColorU32(COL_TEXT_MAIN), name);

            y += rowH + rowGap;
        }
    }

    static void DrawTopRightDisclaimer()
    {
        ImGuiIO& io = ImGui::GetIO();
        const char* line1 = "Penguin Client is free and open source,";
        const char* line2 = "if you paid for this you got scammed.";

        ImFont* font = ImGui::GetFont();
        const float textSize = font->FontSize * 1.1f;
        const float padding = 14.0f;

        ImVec2 sz1 = TextSizePx(font, textSize, line1);
        ImVec2 sz2 = TextSizePx(font, textSize, line2);

        float boxW = (sz1.x > sz2.x ? sz1.x : sz2.x) + padding * 2.0f;
        float boxH = sz1.y + sz2.y + padding * 2.0f + 8.0f;

        ImVec2 bMax = ImVec2(io.DisplaySize.x - 12.0f, 12.0f + boxH);
        ImVec2 bMin = ImVec2(bMax.x - boxW, 12.0f);

        ImDrawList* dl = ImGui::GetBackgroundDrawList();

        dl->AddRectFilled(ImVec2(bMin.x + 4.0f, bMin.y + 5.0f), ImVec2(bMax.x + 4.0f, bMax.y + 5.0f),
            IM_COL32(0, 0, 0, 140), 12.0f);
        dl->AddRectFilled(bMin, bMax, IM_COL32(20, 12, 8, 235), 12.0f);

        dl->AddRect(bMin, bMax, ImGui::GetColorU32(COL_GOLD), 12.0f, 0, 2.0f);

        dl->AddRectFilled(ImVec2(bMin.x, bMin.y), ImVec2(bMax.x, bMin.y + 4.0f), ImGui::GetColorU32(COL_GOLD), 12.0f);

        float t = (float)ImGui::GetTime() * 2.0f;
        float rr = 0.7f + 0.3f * sinf(t);
        float gg = 0.2f + 0.3f * sinf(t + 2.0943f);
        float bb = 0.9f + 0.1f * sinf(t + 4.1887f);
        ImU32 glowColor = ImGui::GetColorU32(ImVec4(rr, gg, bb, 1.0f));

        float x = bMin.x + padding;
        float y1 = bMin.y + padding;
        float y2 = y1 + sz1.y + 8.0f;

        DrawTextPx(dl, font, textSize, ImVec2(x, y1), glowColor, line1);
        DrawTextPx(dl, font, textSize, ImVec2(x, y2), ImGui::GetColorU32(COL_GOLD), line2);
    }

    static bool DrawCategoryHeader(const char* name, bool enabledState)
    {
        ImGui::PushID(name);

        float    fullWidth = ImGui::GetContentRegionAvail().x;
        ImVec2   cursorStart = ImGui::GetCursorScreenPos();
        float    rowHeight = 40.0f;
        ImDrawList* dl = ImGui::GetWindowDrawList();

        ImGuiID stateId = ImGui::GetID("cardOpen");
        bool    localOpen = ImGui::GetStateStorage()->GetBool(stateId, false);

        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0, 0, 0, 0));
        bool clicked = ImGui::Button("##cardBtn", ImVec2(fullWidth, rowHeight));
        bool hovered = ImGui::IsItemHovered();
        if (clicked) {
            localOpen = !localOpen;
            ImGui::GetStateStorage()->SetBool(stateId, localOpen);
        }
        ImGui::PopStyleColor(3);

        ImU32 bg_left = ImGui::GetColorU32(ImVec4(COL_ACCENT_2.x, COL_ACCENT_2.y, COL_ACCENT_2.z, localOpen ? 0.18f : (hovered ? 0.12f : 0.05f)));
        ImU32 bg_right = ImGui::GetColorU32(ImVec4(COL_ACCENT.x, COL_ACCENT.y, COL_ACCENT.z, localOpen ? 0.18f : (hovered ? 0.12f : 0.05f)));
        dl->AddRectFilledMultiColor(cursorStart, ImVec2(cursorStart.x + fullWidth, cursorStart.y + rowHeight), bg_left, bg_right, bg_right, bg_left);

        ImU32 borderCol = localOpen ? ImGui::GetColorU32(COL_ACCENT) : ImGui::GetColorU32(COL_OUTLINE_2);
        dl->AddRect(cursorStart, ImVec2(cursorStart.x + fullWidth, cursorStart.y + rowHeight), borderCol, 8.0f, 0, 1.5f);

        ImU32 barColor = enabledState ? ImGui::GetColorU32(COL_ENABLED_TXT) : ImGui::GetColorU32(ImVec4(0.3f, 0.3f, 0.4f, 1.0f));
        if (enabledState)
        {
            dl->AddRectFilled(cursorStart, ImVec2(cursorStart.x + 12.0f, cursorStart.y + rowHeight),
                ImGui::GetColorU32(ImVec4(COL_ENABLED_TXT.x, COL_ENABLED_TXT.y, COL_ENABLED_TXT.z, 0.18f)), 8.0f);
        }
        dl->AddRectFilled(cursorStart, ImVec2(cursorStart.x + 5.0f, cursorStart.y + rowHeight), barColor, 8.0f);

        ImVec2 textPos = ImVec2(
            cursorStart.x + 22.0f,
            cursorStart.y + (rowHeight - ImGui::GetTextLineHeight()) * 0.5f);
        dl->AddText(textPos, ImGui::GetColorU32(COL_TEXT_MAIN), name);

        const char* badge = enabledState ? "ON" : "OFF";
        ImVec2      badgeSz = ImGui::CalcTextSize(badge);
        float       padX = 10.0f;
        float       pillW = badgeSz.x + padX * 2.0f;
        float       pillH = badgeSz.y + 8.0f;
        ImVec2 pillMin = ImVec2(
            cursorStart.x + fullWidth - pillW - 40.0f,
            cursorStart.y + (rowHeight - pillH) * 0.5f);
        ImVec2 pillMax = ImVec2(pillMin.x + pillW, pillMin.y + pillH);

        ImU32 pillBg = enabledState
            ? ImGui::GetColorU32(ImVec4(COL_ENABLED_TXT.x, COL_ENABLED_TXT.y, COL_ENABLED_TXT.z, 0.2f))
            : ImGui::GetColorU32(ImVec4(COL_DISABLED_TXT.x, COL_DISABLED_TXT.y, COL_DISABLED_TXT.z, 0.18f));
        dl->AddRectFilled(pillMin, pillMax, pillBg, pillH * 0.5f);
        dl->AddRect(pillMin, pillMax,
            ImGui::GetColorU32(enabledState ? COL_ENABLED_TXT : COL_DISABLED_TXT),
            pillH * 0.5f, 0, 1.5f);
        dl->AddText(ImVec2(pillMin.x + padX, pillMin.y + 4.0f),
            ImGui::GetColorU32(enabledState ? COL_ENABLED_TXT : COL_DISABLED_TXT), badge);

        ImVec2 chevCenter = ImVec2(cursorStart.x + fullWidth - 20.0f, cursorStart.y + rowHeight * 0.5f);
        ImU32  chevColor = ImGui::GetColorU32(COL_ACCENT);
        float  cs = 5.0f;
        if (localOpen)
        {
            dl->AddTriangleFilled(
                ImVec2(chevCenter.x - cs, chevCenter.y - cs * 0.4f),
                ImVec2(chevCenter.x + cs, chevCenter.y - cs * 0.4f),
                ImVec2(chevCenter.x, chevCenter.y + cs * 0.7f),
                chevColor);
        }
        else
        {
            dl->AddTriangleFilled(
                ImVec2(chevCenter.x - cs * 0.5f, chevCenter.y - cs),
                ImVec2(chevCenter.x - cs * 0.5f, chevCenter.y + cs),
                ImVec2(chevCenter.x + cs * 0.7f, chevCenter.y),
                chevColor);
        }

        ImGui::PopID();
        ImGui::Spacing();
        return localOpen;
    }

    void Initialize(HWND hwnd)
    {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO(); (void)io;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

        ImGui::StyleColorsDark();

        ImGuiStyle& style = ImGui::GetStyle();
        style.WindowRounding = 12.0f;
        style.ChildRounding = 10.0f;
        style.FrameRounding = 6.0f;
        style.GrabRounding = 6.0f;
        style.PopupRounding = 8.0f;
        style.ScrollbarRounding = 8.0f;
        style.WindowBorderSize = 1.0f;
        style.FrameBorderSize = 1.0f;
        style.WindowPadding = ImVec2(16, 16);
        style.FramePadding = ImVec2(10, 6);
        style.ItemSpacing = ImVec2(10, 10);
        style.ScrollbarSize = 12.0f;

        ImVec4* c = style.Colors;
        c[ImGuiCol_WindowBg] = COL_BG;
        c[ImGuiCol_Border] = COL_OUTLINE_1;
        c[ImGuiCol_FrameBg] = ImVec4(0.05f, 0.05f, 0.1f, 1.0f);
        c[ImGuiCol_FrameBgHovered] = ImVec4(0.1f, 0.1f, 0.2f, 1.0f);
        c[ImGuiCol_FrameBgActive] = ImVec4(COL_ACCENT.x, COL_ACCENT.y, COL_ACCENT.z, 0.3f);
        c[ImGuiCol_CheckMark] = COL_ACCENT_2;
        c[ImGuiCol_SliderGrab] = COL_ACCENT;
        c[ImGuiCol_SliderGrabActive] = COL_ACCENT_2;
        c[ImGuiCol_Button] = ImVec4(0.08f, 0.08f, 0.15f, 1.0f);
        c[ImGuiCol_ButtonHovered] = COL_HOVER;
        c[ImGuiCol_ButtonActive] = COL_ACCENT_2;
        c[ImGuiCol_Header] = ImVec4(0.1f, 0.1f, 0.2f, 1.0f);
        c[ImGuiCol_HeaderHovered] = COL_HOVER;
        c[ImGuiCol_HeaderActive] = ImVec4(COL_ACCENT_2.x, COL_ACCENT_2.y, COL_ACCENT_2.z, 0.4f);
        c[ImGuiCol_Separator] = ImVec4(COL_ACCENT.x, COL_ACCENT.y, COL_ACCENT.z, 0.3f);
        c[ImGuiCol_Text] = COL_TEXT_MAIN;
        c[ImGuiCol_TextDisabled] = COL_TEXT_DIM;
        c[ImGuiCol_ScrollbarBg] = ImVec4(0.02f, 0.02f, 0.05f, 1.0f);
        c[ImGuiCol_ScrollbarGrab] = ImVec4(COL_ACCENT.x, COL_ACCENT.y, COL_ACCENT.z, 0.4f);
        c[ImGuiCol_ScrollbarGrabHovered] = COL_ACCENT;
        c[ImGuiCol_ScrollbarGrabActive] = COL_ACCENT_2;
        c[ImGuiCol_TitleBg] = ImVec4(0.02f, 0.02f, 0.06f, 1.0f);
        c[ImGuiCol_TitleBgActive] = ImVec4(0.05f, 0.05f, 0.1f, 1.0f);

        ImGui_ImplWin32_Init(hwnd);
        ImGui_ImplOpenGL2_Init();
    }

    void Shutdown()
    {
        ImGui_ImplOpenGL2_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
    }

    void Render()
    {
        PollKeybindCapture();
        PollModuleToggles();

        DrawActiveFeaturesList();
        DrawTopRightDisclaimer();

        if (!Config::menuOpen) return;

        ImGui::SetNextWindowSize(ImVec2(740, 660), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSizeConstraints(ImVec2(480, 380), ImVec2(FLT_MAX, FLT_MAX));

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18, 16));

        ImGui::Begin("Penguin Client", &Config::menuOpen, ImGuiWindowFlags_NoCollapse);

        {
            ImVec2 iconPos = ImGui::GetCursorScreenPos();
            ImDrawList* dl = ImGui::GetWindowDrawList();

            float d = 8.0f;
            ImVec2 c = ImVec2(iconPos.x + d, iconPos.y + d + 2.0f);
            dl->AddQuadFilled(
                ImVec2(c.x, c.y - d), ImVec2(c.x + d, c.y),
                ImVec2(c.x, c.y + d), ImVec2(c.x - d, c.y),
                ImGui::GetColorU32(COL_ACCENT_2));
            dl->AddQuad(
                ImVec2(c.x, c.y - d), ImVec2(c.x + d, c.y),
                ImVec2(c.x, c.y + d), ImVec2(c.x - d, c.y),
                ImGui::GetColorU32(COL_ACCENT), 2.0f);

            ImGui::SetCursorScreenPos(ImVec2(iconPos.x + d * 2 + 12.0f, iconPos.y));

            ImFont* f = ImGui::GetFont();
            float   ps = f->Scale;
            f->Scale = 1.4f;
            ImGui::PushFont(f);
            ImGui::TextColored(COL_ACCENT_2, "PENGUIN");
            ImGui::SameLine(0, 8);
            ImGui::TextColored(COL_ACCENT, "CLIENT");
            f->Scale = ps;
            ImGui::PopFont();
        }

        {
            const char* hint = "R-Shift  toggle menu";
            ImVec2 hintSz = ImGui::CalcTextSize(hint);
            float  availW = ImGui::GetContentRegionAvail().x;
            ImGui::SameLine();
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + availW - hintSz.x - 24.0f);
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            ImVec2 pillMin = ImVec2(p.x - 12.0f, p.y - 4.0f);
            ImVec2 pillMax = ImVec2(p.x + hintSz.x + 12.0f, p.y + hintSz.y + 4.0f);
            dl->AddRectFilled(pillMin, pillMax, IM_COL32(20, 20, 40, 200), pillMax.y - pillMin.y);
            dl->AddRect(pillMin, pillMax, ImGui::GetColorU32(COL_ACCENT), pillMax.y - pillMin.y, 0, 1.0f);
            ImGui::TextColored(COL_ACCENT, "%s", hint);
        }

        ImGui::Spacing();

        {
            ImVec2 p = ImGui::GetCursorScreenPos();
            float  w = ImGui::GetContentRegionAvail().x;
            ImDrawList* dl = ImGui::GetWindowDrawList();
            ImU32 colLeft = ImGui::GetColorU32(COL_ACCENT_2);
            ImU32 colMid = ImGui::GetColorU32(ImVec4(COL_ACCENT.x, COL_ACCENT.y, COL_ACCENT.z, 0.6f));
            ImU32 colRight = ImGui::GetColorU32(ImVec4(COL_ACCENT_2.x, COL_ACCENT_2.y, COL_ACCENT_2.z, 0.0f));
            dl->AddRectFilledMultiColor(
                ImVec2(p.x, p.y), ImVec2(p.x + w, p.y + 2.5f),
                colLeft, colMid, colRight, colRight);
            ImGui::Dummy(ImVec2(w, 2.5f));
        }

        ImGui::Spacing();
        ImGui::Spacing();

        if (DrawCategoryHeader("KillAura", Config::killAuraEnabled))
        {
            ImGui::Indent(8.0f);
            ImGui::Checkbox("Enabled##ka", &Config::killAuraEnabled);
            KeybindRow("Toggle key", &Config::killAuraKey);

            ImGui::Separator();
            ImGui::TextColored(COL_ACCENT_2, "Attack Settings");
            ImGui::Checkbox("Auto-Crit", &Config::autoCritEnabled);
            ImGui::Checkbox("W-Tap", &Config::wTapEnabled);
            ImGui::Checkbox("Block-Hit", &Config::blockHitEnabled);
            ImGui::SliderFloat("Block-Hit Chance", &Config::blockHitChance, 0.0f, 1.0f, "%.2f");
            ImGui::SliderFloat("Min CPS##ka", &Config::minCps, 4.0f, 20.0f, "%.1f");
            ImGui::SliderFloat("Max CPS##ka", &Config::maxCps, 4.0f, 20.0f, "%.1f");
            if (Config::minCps > Config::maxCps) Config::maxCps = Config::minCps;

            ImGui::Separator();
            ImGui::TextColored(COL_ACCENT_2, "Aim Settings");
            ImGui::SliderFloat("Rotation Speed", &Config::rotationSpeed, 0.10f, 1.00f, "%.2f");
            ImGui::SliderFloat("Attack Angle", &Config::attackAngle, 3.0f, 30.0f, "%.1f");

            ImGui::Separator();
            ImGui::TextColored(COL_ACCENT_2, "Reach Settings");
            ImGui::SliderFloat("Base Reach", &Config::baseReach, 3.0f, 6.0f, "%.1f");
            ImGui::SliderFloat("Reach Variance", &Config::reachVariance, 0.0f, 1.5f, "%.1f");
            ImGui::Unindent(8.0f);
            ImGui::Spacing();
        }

        if (DrawCategoryHeader("SafeWalk", Config::safeWalkEnabled))
        {
            ImGui::Indent(8.0f);
            ImGui::Checkbox("Enabled##sw", &Config::safeWalkEnabled);
            KeybindRow("Toggle key", &Config::safeWalkKey);

            const char* modes[] = { "Sneak", "Breezily", "Legit" };
            ImGui::Combo("Mode", &Config::safeWalkMode, modes, IM_ARRAYSIZE(modes));
            ImGui::Checkbox("Auto Click", &Config::safeWalkAutoClick);
            ImGui::SliderFloat("Click Delay", &Config::safeWalkClickDelay, 100.0f, 500.0f, "%.0f ms");
            ImGui::SliderFloat("Breezily Slowdown", &Config::breezilySlowdown, 0.20f, 1.00f, "%.2f");
            ImGui::Unindent(8.0f);
            ImGui::Spacing();
        }

        if (DrawCategoryHeader("AntiBot", Config::antiBotEnabled))
        {
            ImGui::Indent(8.0f);
            ImGui::Checkbox("Enabled##ab", &Config::antiBotEnabled);
            KeybindRow("Toggle key", &Config::antiBotKey);
            ImGui::Unindent(8.0f);
            ImGui::Spacing();
        }

        if (DrawCategoryHeader("AutoClicker", Config::autoClickerEnabled))
        {
            ImGui::Indent(8.0f);
            ImGui::Checkbox("Enabled##ac", &Config::autoClickerEnabled);
            KeybindRow("Toggle key", &Config::autoClickerKey);

            ImGui::Checkbox("Left Click", &Config::acLeftClick);
            ImGui::Checkbox("Right Click", &Config::acRightClick);
            ImGui::SliderFloat("Min CPS##ac", &Config::acMinCps, 1.0f, 40.0f, "%.1f");
            ImGui::SliderFloat("Max CPS##ac", &Config::acMaxCps, 1.0f, 40.0f, "%.1f");
            if (Config::acMinCps > Config::acMaxCps) Config::acMaxCps = Config::acMinCps;
            ImGui::Checkbox("Butterfly", &Config::acButterfly);
            ImGui::Checkbox("Break blocks", &Config::acBreakBlocks);
            ImGui::Checkbox("Jitter", &Config::acJitter);
            ImGui::Unindent(8.0f);
            ImGui::Spacing();
        }

        if (DrawCategoryHeader("Anti-Knockback", Config::antiKbEnabled))
        {
            ImGui::Indent(8.0f);
            ImGui::Checkbox("Enabled##akb", &Config::antiKbEnabled);
            KeybindRow("Toggle key", &Config::antiKbKey);

            ImGui::Separator();
            ImGui::TextColored(COL_ACCENT_2, "Reduction Settings");
            ImGui::SliderFloat("Horizontal Base", &Config::kbReductionBase, 0.0f, 1.0f, "%.2f");
            ImGui::SliderFloat("Horizontal Variance", &Config::kbReductionVariance, 0.0f, 0.5f, "%.2f");
            ImGui::SliderFloat("Vertical Multiplier", &Config::kbVerticalMultiplier, 0.0f, 1.0f, "%.2f");
            ImGui::Separator();
            ImGui::SliderFloat("Human Error Chance", &Config::kbHumanErrorChance, 0.0f, 1.0f, "%.2f");
            ImGui::Unindent(8.0f);
            ImGui::Spacing();
        }

        ImGui::End();
        ImGui::PopStyleVar();
    }

}