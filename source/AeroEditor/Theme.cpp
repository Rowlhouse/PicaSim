#include "Theme.h"

#include "implot.h"
#include "Icons.h"
#include "PartIcons.h"

#include "../Platform/Platform.h"

#include <cstdio>
#include <string>

namespace
{
ThemeColours gColours;
ImFont* gBoldFont = nullptr;
float   gBoldScale = 0.0f;   ///< Makes the semibold letters as tall as the regular ones, once measured

//======================================================================================================================
/// Keeps a measured ratio sensible, in case the measurement goes wrong
float ClampRatio(float ratio)
{
    return ratio < 0.8f ? 0.8f : (ratio > 1.5f ? 1.5f : ratio);
}

//======================================================================================================================
/// Adds one icon font to the font just added
void MergeIconFont(const char* name, const ImWchar* ranges, float size)
{
    std::string icons = FindEditorResource(name);
    if (icons.empty())
        return;
    ImFontConfig config;
    config.MergeMode = true;
    // Square, and a little lower, so they sit in line with the text
    config.GlyphMinAdvanceX = size;
    config.GlyphOffset = ImVec2(0.0f, size * 0.12f);
    ImGui::GetIO().Fonts->AddFontFromFileTTF(icons.c_str(), size * 0.95f, &config, ranges);
}

//======================================================================================================================
/// Adds the icons to the font just added: Lucide's, and our own for the parts of an aeroplane
void MergeIcons(float size)
{
    static const ImWchar lucide[] = {ICON_FIRST_CODEPOINT, ICON_LAST_CODEPOINT, 0};
    MergeIconFont("Icons.ttf", lucide, size);
    static const ImWchar parts[] = {PART_ICON_FIRST_CODEPOINT, PART_ICON_LAST_CODEPOINT, 0};
    MergeIconFont("PartIcons.ttf", parts, size);
}

//======================================================================================================================
ImVec4 Mix(const ImVec4& a, const ImVec4& b, float f)
{
    return ImVec4(a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, a.z + (b.z - a.z) * f, a.w + (b.w - a.w) * f);
}

//======================================================================================================================
ImVec4 Alpha(const ImVec4& c, float alpha)
{
    return ImVec4(c.x, c.y, c.z, alpha);
}

//======================================================================================================================
/// Spacing and shapes shared by the dark and light themes: a little roomier and rounder than ImGui's defaults
void SetShapes(ImGuiStyle& style)
{
    style.WindowPadding = ImVec2(10, 8);
    style.FramePadding = ImVec2(8, 4);
    style.CellPadding = ImVec2(6, 3);
    style.ItemSpacing = ImVec2(8, 6);
    style.ItemInnerSpacing = ImVec2(6, 4);
    style.IndentSpacing = 18;
    style.ScrollbarSize = 12;
    style.GrabMinSize = 10;

    style.WindowRounding = 4;
    style.ChildRounding = 4;
    style.FrameRounding = 4;
    style.PopupRounding = 4;
    style.ScrollbarRounding = 6;
    style.GrabRounding = 3;
    style.TabRounding = 4;

    style.WindowBorderSize = 1;
    style.ChildBorderSize = 1;
    style.PopupBorderSize = 1;
    style.FrameBorderSize = 0;
    style.TabBorderSize = 0;
    style.TabBarBorderSize = 1;
    style.TabBarOverlineSize = 2;
    style.DockingSeparatorSize = 2;
    style.SeparatorTextBorderSize = 2;
    style.SeparatorTextPadding = ImVec2(12, 3);
    style.WindowTitleAlign = ImVec2(0.0f, 0.5f);
}

//======================================================================================================================
/// The palette that a theme is made from
struct Palette
{
    ImVec4 mBackground;   ///< Panels
    ImVec4 mDeep;         ///< Behind the panels, and title and menu bars
    ImVec4 mFrame;        ///< Inputs, sliders and checkboxes
    ImVec4 mRaised;       ///< Buttons and headers
    ImVec4 mBorder;
    ImVec4 mText;
    ImVec4 mTextDim;
    ImVec4 mAccent;       ///< PicaSim's teal-blue
    ImVec4 mAccentBright; ///< For marks that need to stand out, such as checkmarks
    bool   mLight;
};

//======================================================================================================================
void SetColours(ImGuiStyle& style, const Palette& p)
{
    ImVec4* c = style.Colors;
    const ImVec4 accentSoft = Mix(p.mRaised, p.mAccent, 0.45f);
    const ImVec4 accentHover = Mix(p.mRaised, p.mAccent, 0.7f);

    c[ImGuiCol_Text] = p.mText;
    c[ImGuiCol_TextDisabled] = p.mTextDim;
    c[ImGuiCol_WindowBg] = p.mBackground;
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = Alpha(Mix(p.mBackground, p.mRaised, 0.3f), 0.98f);
    c[ImGuiCol_Border] = p.mBorder;
    c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_FrameBg] = p.mFrame;
    c[ImGuiCol_FrameBgHovered] = Mix(p.mFrame, p.mAccent, 0.18f);
    c[ImGuiCol_FrameBgActive] = Mix(p.mFrame, p.mAccent, 0.3f);
    c[ImGuiCol_TitleBg] = p.mDeep;
    c[ImGuiCol_TitleBgActive] = Mix(p.mDeep, p.mAccent, 0.25f);
    c[ImGuiCol_TitleBgCollapsed] = p.mDeep;
    c[ImGuiCol_MenuBarBg] = p.mDeep;
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = Mix(p.mBackground, p.mTextDim, 0.45f);
    c[ImGuiCol_ScrollbarGrabHovered] = Mix(p.mBackground, p.mTextDim, 0.65f);
    c[ImGuiCol_ScrollbarGrabActive] = p.mAccent;
    c[ImGuiCol_CheckMark] = p.mAccentBright;
    c[ImGuiCol_SliderGrab] = p.mAccent;
    c[ImGuiCol_SliderGrabActive] = p.mAccentBright;
    c[ImGuiCol_Button] = p.mRaised;
    c[ImGuiCol_ButtonHovered] = accentHover;
    c[ImGuiCol_ButtonActive] = p.mAccent;
    c[ImGuiCol_Header] = accentSoft;
    c[ImGuiCol_HeaderHovered] = accentHover;
    c[ImGuiCol_HeaderActive] = p.mAccent;
    c[ImGuiCol_Separator] = p.mBorder;
    c[ImGuiCol_SeparatorHovered] = accentHover;
    c[ImGuiCol_SeparatorActive] = p.mAccent;
    c[ImGuiCol_ResizeGrip] = Alpha(p.mAccent, 0.2f);
    c[ImGuiCol_ResizeGripHovered] = Alpha(p.mAccent, 0.6f);
    c[ImGuiCol_ResizeGripActive] = p.mAccent;
    c[ImGuiCol_InputTextCursor] = p.mText;
    c[ImGuiCol_Tab] = Mix(p.mDeep, p.mBackground, 0.4f);
    c[ImGuiCol_TabHovered] = accentHover;
    c[ImGuiCol_TabSelected] = p.mBackground;
    c[ImGuiCol_TabSelectedOverline] = p.mAccent;
    c[ImGuiCol_TabDimmed] = c[ImGuiCol_Tab];
    c[ImGuiCol_TabDimmedSelected] = p.mBackground;
    c[ImGuiCol_TabDimmedSelectedOverline] = Alpha(p.mAccent, 0.0f);
    c[ImGuiCol_DockingPreview] = Alpha(p.mAccent, 0.5f);
    c[ImGuiCol_DockingEmptyBg] = p.mDeep;
    c[ImGuiCol_PlotLines] = p.mAccent;
    c[ImGuiCol_PlotLinesHovered] = p.mAccentBright;
    c[ImGuiCol_PlotHistogram] = p.mAccent;
    c[ImGuiCol_PlotHistogramHovered] = p.mAccentBright;
    c[ImGuiCol_TableHeaderBg] = p.mRaised;
    c[ImGuiCol_TableBorderStrong] = p.mBorder;
    c[ImGuiCol_TableBorderLight] = Alpha(p.mBorder, p.mBorder.w * 0.5f);
    c[ImGuiCol_TableRowBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_TableRowBgAlt] = p.mLight ? ImVec4(0, 0, 0, 0.03f) : ImVec4(1, 1, 1, 0.03f);
    c[ImGuiCol_TextLink] = p.mAccentBright;
    c[ImGuiCol_TextSelectedBg] = Alpha(p.mAccent, 0.35f);
    c[ImGuiCol_TreeLines] = p.mBorder;
    c[ImGuiCol_DragDropTarget] = p.mAccentBright;
    c[ImGuiCol_DragDropTargetBg] = Alpha(p.mAccent, 0.2f);
    c[ImGuiCol_UnsavedMarker] = p.mText;
    c[ImGuiCol_NavCursor] = p.mAccentBright;
    c[ImGuiCol_NavWindowingHighlight] = ImVec4(1, 1, 1, 0.7f);
    c[ImGuiCol_NavWindowingDimBg] = ImVec4(0.2f, 0.2f, 0.2f, 0.2f);
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0.0f, 0.0f, 0.0f, p.mLight ? 0.25f : 0.45f);
}

//======================================================================================================================
/// Graphs that sit on the panel, rather than in a box, with a plot area a shade apart from it
void SetPlotStyle(const Palette* p)
{
    ImPlotStyle& style = ImPlot::GetStyle();
    style = ImPlotStyle();
    if (!p)
    {
        ImPlot::StyleColorsAuto();
        return;
    }
    style.PlotPadding = ImVec2(6, 6);
    style.LabelPadding = ImVec2(4, 2);
    ImVec4* c = style.Colors;
    c[ImPlotCol_FrameBg] = ImVec4(0, 0, 0, 0);
    c[ImPlotCol_PlotBg] = p->mLight ? Mix(p->mBackground, ImVec4(1, 1, 1, 1), 0.6f) : Mix(p->mBackground, p->mDeep, 0.6f);
    c[ImPlotCol_PlotBorder] = p->mBorder;
    c[ImPlotCol_LegendBg] = Alpha(p->mBackground, 0.9f);
    c[ImPlotCol_LegendBorder] = p->mBorder;
    c[ImPlotCol_LegendText] = p->mText;
    c[ImPlotCol_TitleText] = p->mText;
    c[ImPlotCol_InlayText] = p->mText;
    c[ImPlotCol_AxisText] = p->mTextDim;
    c[ImPlotCol_AxisGrid] = Alpha(p->mTextDim, 0.18f);
    c[ImPlotCol_AxisTick] = Alpha(p->mTextDim, 0.4f);
    c[ImPlotCol_AxisBg] = ImVec4(0, 0, 0, 0);
    c[ImPlotCol_AxisBgHovered] = Alpha(p->mAccent, 0.15f);
    c[ImPlotCol_AxisBgActive] = Alpha(p->mAccent, 0.3f);
    c[ImPlotCol_Selection] = p->mAccentBright;
    c[ImPlotCol_Crosshairs] = p->mTextDim;
}
}

//======================================================================================================================
/// One of the editor's own files: next to the program when it's built or installed, or in the source tree when run
/// from the data directory
std::string FindEditorResource(const char* name)
{
    std::string beside = FileSystem::JoinPath(FileSystem::JoinPath(FileSystem::GetBasePath(), "AeroEditorResources"),
        name);
    if (FileSystem::Exists(beside))
        return beside;
    std::string source = std::string("../resources/AeroEditor/") + name;
    if (FileSystem::Exists(source))
        return source;
    return "";
}

//======================================================================================================================
void LoadFonts(float scale)
{
    ImFontAtlas* fonts = ImGui::GetIO().Fonts;
    const float size = 16.0f * scale;
    if (fonts->AddFontFromFileTTF("Fonts/FontRegular.ttf", size))
        MergeIcons(size);
    else
        fonts->AddFontDefault();

    std::string bold = FindEditorResource("FontSemibold.ttf");
    gBoldFont = bold.empty() ? nullptr : fonts->AddFontFromFileTTF(bold.c_str(), size);
    if (gBoldFont)
        MergeIcons(size);
}

//======================================================================================================================
ImFont* GetBoldFont()
{
    return gBoldFont;
}

//======================================================================================================================
void PushBoldFont()
{
    // The size given explicitly, as the font's own would be used otherwise
    if (!gBoldFont)
        return;
    // Source Sans 3 has different vertical metrics from the Source Sans Pro of FontRegular.ttf, so the same size
    // gives smaller letters. Measure the height of a capital H in each, once, and make up the difference.
    const float size = ImGui::GetFontSize();
    if (gBoldScale <= 0.0f)
    {
        ImFontGlyph* regular = ImGui::GetFont()->GetFontBaked(size)->FindGlyph('H');
        ImFontGlyph* bold = gBoldFont->GetFontBaked(size)->FindGlyph('H');
        float regularHeight = regular ? regular->Y1 - regular->Y0 : 0.0f;
        float boldHeight = bold ? bold->Y1 - bold->Y0 : 0.0f;
        gBoldScale = regularHeight > 0.0f && boldHeight > 0.0f ? ClampRatio(regularHeight / boldHeight) : 1.0f;
    }
    ImGui::PushFont(gBoldFont, size * gBoldScale);
}

//======================================================================================================================
void PopBoldFont()
{
    if (gBoldFont)
        ImGui::PopFont();
}

//======================================================================================================================
void Heading(const char* text)
{
    PushBoldFont();
    ImGui::SeparatorText(text);
    PopBoldFont();
}

//======================================================================================================================
const char* GetThemeName(EditorTheme theme)
{
    switch (theme)
    {
    case THEME_DARK: return "Dark";
    case THEME_LIGHT: return "Light";
    case THEME_IMGUI: return "ImGui classic";
    default: return "";
    }
}

//======================================================================================================================
void ApplyTheme(EditorTheme theme, float scale)
{
    ImGuiStyle& style = ImGui::GetStyle();
    style = ImGuiStyle();

    // PicaSim's accent, from PicaStyle
    const ImVec4 accent(0.29f, 0.56f, 0.72f, 1.0f);
    Palette dark;
    dark.mBackground = ImVec4(0.135f, 0.150f, 0.172f, 1.0f);
    dark.mDeep = ImVec4(0.095f, 0.106f, 0.122f, 1.0f);
    dark.mFrame = ImVec4(0.190f, 0.212f, 0.240f, 1.0f);
    dark.mRaised = ImVec4(0.215f, 0.240f, 0.272f, 1.0f);
    dark.mBorder = ImVec4(0.30f, 0.33f, 0.37f, 0.65f);
    dark.mText = ImVec4(0.90f, 0.92f, 0.94f, 1.0f);
    dark.mTextDim = ImVec4(0.55f, 0.59f, 0.64f, 1.0f);
    dark.mAccent = accent;
    dark.mAccentBright = ImVec4(0.45f, 0.72f, 0.88f, 1.0f);
    dark.mLight = false;

    // Like PicaSim's own menus: blue-greys
    Palette light;
    light.mBackground = ImVec4(0.925f, 0.935f, 0.950f, 1.0f);
    light.mDeep = ImVec4(0.780f, 0.815f, 0.860f, 1.0f);
    light.mFrame = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
    light.mRaised = ImVec4(0.835f, 0.855f, 0.885f, 1.0f);
    light.mBorder = ImVec4(0.62f, 0.66f, 0.72f, 0.7f);
    light.mText = ImVec4(0.10f, 0.12f, 0.15f, 1.0f);
    light.mTextDim = ImVec4(0.42f, 0.45f, 0.50f, 1.0f);
    light.mAccent = accent;
    light.mAccentBright = ImVec4(0.16f, 0.44f, 0.62f, 1.0f);
    light.mLight = true;

    const Palette* palette = nullptr;
    if (theme == THEME_DARK)
        palette = &dark;
    else if (theme == THEME_LIGHT)
        palette = &light;

    if (palette)
    {
        SetShapes(style);
        SetColours(style, *palette);
    }
    else
    {
        ImGui::StyleColorsDark();
        style.WindowRounding = 2.0f;
        style.FrameRounding = 2.0f;
    }
    SetPlotStyle(palette);
    style.ScaleAllSizes(scale);

    // The editor's own colours
    const bool lightTheme = theme == THEME_LIGHT;
    gColours.mPlotLine = palette ? (lightTheme ? light.mAccentBright : dark.mAccentBright) : ImVec4(0.3f, 0.6f, 1.0f, 1.0f);
    gColours.mPlotReference = lightTheme ? ImVec4(0.45f, 0.48f, 0.52f, 0.7f) : ImVec4(0.6f, 0.6f, 0.6f, 0.6f);
    gColours.mTrim = lightTheme ? ImVec4(0.85f, 0.45f, 0.0f, 0.8f) : ImVec4(1.0f, 0.8f, 0.2f, 0.6f);
    gColours.mPlotZero = lightTheme ? ImVec4(0.0f, 0.0f, 0.0f, 0.3f) : ImVec4(1.0f, 1.0f, 1.0f, 0.3f);
    gColours.mWarning = lightTheme ? ImVec4(0.80f, 0.40f, 0.0f, 1.0f) : ImVec4(1.0f, 0.65f, 0.3f, 1.0f);
    gColours.mNotUsed = lightTheme ? ImVec4(0.50f, 0.52f, 0.55f, 1.0f) : ImVec4(0.6f, 0.6f, 0.6f, 1.0f);
}

//======================================================================================================================
const ThemeColours& GetThemeColours()
{
    return gColours;
}
