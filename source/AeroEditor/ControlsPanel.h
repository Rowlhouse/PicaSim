#ifndef CONTROLSPANEL_H
#define CONTROLSPANEL_H

#include <string>
#include <vector>

class EditorController;
class XmlText;

//======================================================================================================================
/// Sliders for the control channels, which move the surfaces and engines in the 3D view, and a list of what each
/// channel drives, read from the file (allowing for copies and mirrors) as PicaSim reads it.
class ControlsPanel
{
public:
    /// Shows the panel's contents. Returns the element the user clicked on, or -1.
    int Draw(EditorController& controller, const XmlText& xml);

    /// Puts all the channels back to the middle
    static void CentreAll(EditorController& controller);

    /// The number of channels that the aeroplane settings can use (0 to 6)
    static const int NUM_CHANNELS = 7;

    struct Drive
    {
        int         mElement;
        int         mChannel;
        std::string mAttribute;
        float       mValue;
    };

    /// Everything in the file that a channel drives, in file order
    static std::vector<Drive> GetDrives(const XmlText& xml);

    static const char* GetChannelName(int channel);
};

#endif
