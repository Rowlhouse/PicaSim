#ifndef PARTTEMPLATES_H
#define PARTTEMPLATES_H

#include "XmlText.h"

#include <string>

/// The settings a newly added part starts with: enough to place it, give it a sensible size for this aeroplane (from
/// the wingSpan and wingChord in Physics/Dynamics) and make it work, so a new wing is a wing rather than a 1 m cube.
/// name is left out if it's empty. Types the editor doesn't know get just the name.
XmlText::AttributeValues GetNewPartAttributes(const XmlText& xml, const std::string& type, const std::string& name);

/// Whether copy="..." works for this type of element (Wing and PropellerEngine)
bool CanCopy(const std::string& type);

/// Whether mirror="1" works for this type of element (Wing)
bool CanMirror(const std::string& type);

/// A name for the mirror image of a part, swapping Left and Right if the name has one of them, or empty if it doesn't
std::string GetMirroredName(const std::string& name);

#endif
