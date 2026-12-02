#ifndef SUMMARYPANEL_H
#define SUMMARYPANEL_H

#include <map>
#include <string>

class Aeroplane;

//======================================================================================================================
/// Shows what follows from the aeroplane's parts: mass, centre of mass, inertia, size and the wing. These come
/// from PicaSim's own physics for the aeroplane, so they match the game.
class SummaryPanel
{
public:
    void Draw(const Aeroplane* aeroplane);

private:
    /// Which surfaces the user has said are, or aren't, part of the main wing, by name. Surfaces not in here use a
    /// guess.
    std::map<std::string, bool> mMainWingChoices;
};

#endif
