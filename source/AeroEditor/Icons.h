#ifndef ICONS_H
#define ICONS_H

// Icons from the Lucide icon font (resources/AeroEditor/Icons.ttf), which is merged into the editor's fonts, so
// they can go straight into text, such as ICON_MOVE " Move". Each is named after what it shows in the editor, with
// its Lucide name alongside. Made from the font's codepoints.json.

#define ICON_FIRST_CODEPOINT 0xe0ac
#define ICON_LAST_CODEPOINT 0xe530

#define ICON_SELECT           "\xee\x87\x83" // mouse-pointer-2: The Select tool
#define ICON_MOVE             "\xee\x84\xa1" // move: The Move tool
#define ICON_ROTATE           "\xee\x8b\xaa" // rotate-3d: The Rotate tool
#define ICON_SCALE            "\xee\x8b\xab" // scale-3d: The Scale tool
#define ICON_LOCAL            "\xee\x8b\xbe" // axis-3d: Local axes
#define ICON_WORLD            "\xee\x83\xa8" // globe: World axes
#define ICON_MODEL            "\xee\x87\x9e" // plane: The 3D model, and Model elements
#define ICON_PARTS            "\xee\x8b\x90" // boxes: The physics parts
#define ICON_CENTRE_OF_MASS   "\xee\x82\xac" // crosshair: The centre of mass
#define ICON_SHADOW           "\xee\x8a\x99" // sun-dim: The shadow
#define ICON_MASS_BOX         "\xee\x94\xb0" // weight: The box with the same mass and inertia
#define ICON_SMOKE            "\xee\x86\xb0" // wind: Smoke
#define ICON_DEFAULT_VIEW     "\xee\x83\xb5" // house: The default view
#define ICON_FOLDER           "\xee\x83\x97" // folder: A section of the file
#define ICON_FOLDER_OPEN      "\xee\x89\x87" // folder-open: An open section, and opening files
#define ICON_SETTINGS         "\xee\x89\x85" // settings-2: General settings, such as Dynamics
#define ICON_SOUND            "\xee\x86\xab" // volume-2: Sounds, such as AirFlow
#define ICON_SAVE             "\xee\x85\x8d" // save: Saving
#define ICON_UNDO             "\xee\x8a\xa1" // undo-2: Undo
#define ICON_REDO             "\xee\x8a\xa0" // redo-2: Redo
#define ICON_RUN              "\xee\x84\xbc" // play: Running a calculation

#endif
