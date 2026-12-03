#ifndef PLACEMENT_H
#define PLACEMENT_H

#include "Framework.h"

#include <string>

class XmlText;

/// Reading and writing an element's values as PicaSim uses them, allowing for copy and mirror. A Wing or
/// PropellerEngine with copy="X" takes any value it doesn't give itself from X (but not X's own copy). A Wing with
/// mirror="1" then has its y position and span, x and z rotation, y shadow, roll, yaw, and aileron and rudder
/// control (channels 0 and 2) flipped.
///
/// Setting a value changes whichever element it comes from, so moving a mirrored copy moves its source too, as it
/// would in the game.

/// The value PicaSim would use, or defaultValue if neither the element nor what it copies gives one
float GetEffectiveFloat(const XmlText& xml, int element, const std::string& attribute, float defaultValue);

/// Sets the value PicaSim would use, by changing the element it comes from. Returns false if nothing changed.
bool SetEffectiveFloat(XmlText& xml, int element, const std::string& attribute, float value);

/// The element that this one copies, or -1 if it doesn't copy one (or the one it names isn't there)
int GetCopySource(const XmlText& xml, int element);

/// The element whose attribute PicaSim would read for this element, and whether the value is flipped. If neither
/// gives it, that's the copied element, so setting it there changes both.
int GetValueSource(const XmlText& xml, int element, const std::string& attribute, bool& flipped);

/// The part's position and orientation in the aeroplane's axes, as Wing::Init works them out: the angle-axis
/// rotation, then roll, pitch and yaw, with mirroring applied. scale is the aeroplane's size scale.
Transform GetPartTransform(const XmlText& xml, int element, float scale);

/// Sets the part's orientation (in the aeroplane's axes), keeping its roll, pitch and yaw and putting the change
/// into its angle-axis rotation. Returns false if nothing changed.
bool SetPartOrientation(XmlText& xml, int element, const Transform& orientation);

/// A number written as briefly as possible, to 4 decimal places
std::string FormatNumber(float value);

#endif
