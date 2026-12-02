#ifndef PLACEMENT_H
#define PLACEMENT_H

#include <string>

class XmlText;

/// Reading and writing an element's values as PicaSim uses them, allowing for copy and mirror. A Wing or
/// PropellerEngine with copy="X" takes any value it doesn't give itself from X (but not X's own copy). A Wing with
/// mirror="1" then has its y position, x and z rotation, roll and yaw flipped.
///
/// Setting a value changes whichever element it comes from, so moving a mirrored copy moves its source too, as it
/// would in the game.

/// The value PicaSim would use, or defaultValue if neither the element nor what it copies gives one
float GetEffectiveFloat(const XmlText& xml, int element, const std::string& attribute, float defaultValue);

/// Sets the value PicaSim would use, by changing the element it comes from. Returns false if nothing changed.
bool SetEffectiveFloat(XmlText& xml, int element, const std::string& attribute, float value);

/// The element whose attribute PicaSim would read for this element, and whether the value is flipped
int GetValueSource(const XmlText& xml, int element, const std::string& attribute, bool& flipped);

/// A number written as briefly as possible, to 4 decimal places
std::string FormatNumber(float value);

#endif
