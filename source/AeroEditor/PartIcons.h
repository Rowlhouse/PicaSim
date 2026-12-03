#ifndef PART_ICONS_H
#define PART_ICONS_H

// Icons for the parts of an aeroplane, drawn for AeroEditor (resources/AeroEditor/PartIcons.ttf), and merged
// into the editor's fonts like those in Icons.h. Made by resources/make_part_icons.py, so change
// that rather than this.

#define PART_ICON_FIRST_CODEPOINT 0xf100
#define PART_ICON_LAST_CODEPOINT 0xf109

#define ICON_PART_WING             "\xef\x84\x80" // A Wing (any lifting surface): a section through it
#define ICON_PART_CONTROL_SURFACE  "\xef\x84\x81" // A ControlSurface: a section with its moving part turned down
#define ICON_PART_FUSELAGE         "\xef\x84\x82" // A Fuselage: from the side, with its fin
#define ICON_PART_PROPELLER        "\xef\x84\x83" // A PropellerEngine: a propeller from the front
#define ICON_PART_JET              "\xef\x84\x84" // A JetEngine: a nacelle from the side
#define ICON_PART_WHEEL            "\xef\x84\x85" // A Wheel: a wheel on its leg
#define ICON_PART_SHAPE            "\xef\x84\x86" // A Shape: a box
#define ICON_PART_CRASH_SHAPE      "\xef\x84\x87" // A CrashShape: a burst
#define ICON_PART_GYRO             "\xef\x84\x88" // A Gyro: a spinning disc in its frame
#define ICON_PART_ACCELEROMETER    "\xef\x84\x89" // An Accelerometer: a weight on a spring

#endif
