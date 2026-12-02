#ifndef THEME_H
#define THEME_H

#include "imgui.h"

//======================================================================================================================
/// The editor's look: colours, spacing and shapes for ImGui and ImPlot. The dark and light themes use PicaSim's own
/// teal-blue accent (from PicaStyle), so the editor looks like part of PicaSim. The original ImGui look is kept as
/// an option.
enum EditorTheme
{
    THEME_DARK,
    THEME_LIGHT,
    THEME_IMGUI,
    NUM_THEMES
};

const char* GetThemeName(EditorTheme theme);

/// Sets the style for the theme. scale is the size multiplier for the screen's DPI.
void ApplyTheme(EditorTheme theme, float scale);

/// Colours the editor uses for its own drawing, which suit the current theme
struct ThemeColours
{
    ImVec4 mPlotLine;        ///< The main curves
    ImVec4 mPlotReference;   ///< Curves to compare against
    ImVec4 mTrim;            ///< The trim angle marker
    ImVec4 mPlotZero;        ///< Zero lines
    ImVec4 mWarning;         ///< Problems and unknown settings
    ImVec4 mNotUsed;         ///< Settings that nothing reads
};
const ThemeColours& GetThemeColours();

#endif
