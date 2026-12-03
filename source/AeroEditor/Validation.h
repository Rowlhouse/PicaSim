#ifndef VALIDATION_H
#define VALIDATION_H

#include <string>
#include <vector>

class AeroHelp;
class XmlText;

//======================================================================================================================
/// Something in an aeroplane file that's probably a mistake
struct Problem
{
    int         mElement;   ///< The element it's in, or -1
    std::string mMessage;
};

/// Looks for mistakes in an Aeroplane.xml: references to parts or files that don't exist, settings that PicaSim
/// doesn't read, and names used twice
std::vector<Problem> FindProblems(const XmlText& aeroplane, const AeroHelp& help);

#endif
