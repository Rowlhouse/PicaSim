#ifndef PARTS_H
#define PARTS_H

#include "Framework.h"

#include <vector>

class Aeroplane;
class XmlText;

//======================================================================================================================
/// A box around one part of the aeroplane, for selecting it in the 3D view. The box comes from PicaSim's own physics
/// for the part, so it's where the game puts it.
struct PartBox
{
    int       mElement;   ///< The element in the Aeroplane.xml that makes this part
    Transform mTM;        ///< The middle of the box, in world space
    Vector3   mHalfSize;  ///< Half the size along each of its axes
};

/// The boxes of the wings, fuselages, shapes, crash shapes, wheels and engines
std::vector<PartBox> CollectParts(const Aeroplane& aeroplane, const XmlText& xml);

/// Returns the element of the nearest part the ray hits, or -1
int PickPart(const std::vector<PartBox>& parts, const Vector3& rayStart, const Vector3& rayDirection);

/// Outlines the parts made by this element
void DrawPartOutlines(const std::vector<PartBox>& parts, int element, const Vector3& colour);

#endif
