#ifndef THEME_H
#define THEME_H

#include "imgui.h"

#include <string>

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

/// The path to one of the editor's own files (its fonts and the settings reference), which are in
/// AeroEditorResources next to the program when it's built or installed. Empty if it isn't found.
std::string FindEditorResource(const char* name);

/// Loads the editor's fonts: PicaSim's regular font, and a semibold one for headings, both with the icons (Icons.h)
/// merged in. scale is the size multiplier for the screen's DPI.
void LoadFonts(float scale);

/// The semibold font, or null if it couldn't be loaded
ImFont* GetBoldFont();

/// Draws in the semibold font, at the same size as the text around it, until PopBoldFont. Does nothing if it
/// couldn't be loaded.
void PushBoldFont();
void PopBoldFont();

/// A section heading: SeparatorText in the semibold font
void Heading(const char* text);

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
