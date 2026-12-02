#ifndef AEROHELP_H
#define AEROHELP_H

#include <map>
#include <string>
#include <vector>

//======================================================================================================================
/// The description of one setting, from the tables in docs/AeroplaneXML.md
struct SettingHelp
{
    std::string mAttribute;   ///< The attribute name, such as positionX
    std::string mDocName;     ///< As the table gives it, such as positionX/Y/Z
    std::string mGroup;       ///< The table's heading, such as "Position, size and mass"
    std::string mDefault;     ///< Empty if there's no default
    std::string mUnits;
    std::string mDescription; ///< Plain text, without Markdown
    bool        mNotUsed;
};

//======================================================================================================================
/// The description of one element, such as Wing
struct ElementHelp
{
    std::string mName;        ///< Such as Wing
    std::string mPath;        ///< Such as "Physics / Aerodynamics / Wing"
    std::string mIntro;       ///< The paragraphs before the settings, as plain text
    std::vector<std::string> mGroups;
    std::vector<SettingHelp> mSettings;

    const SettingHelp* GetSetting(const std::string& attribute) const;
};

//======================================================================================================================
/// The aeroplane file reference, read from docs/AeroplaneXML.md so that the editor's help matches it
class AeroHelp
{
public:
    /// Looks for the reference in the usual places. Returns false if it can't be found.
    bool Load();
    bool LoadFile(const std::string& path);

    bool IsLoaded() const {return !mElements.empty();}
    const std::string& GetPath() const {return mPath;}

    const ElementHelp* GetElement(const std::string& name) const;
    const SettingHelp* GetSetting(const std::string& element, const std::string& attribute) const;

    /// Converts Markdown to plain text: removes backticks, emphasis and link targets
    static std::string PlainText(const std::string& markdown);

private:
    std::string mPath;
    std::map<std::string, ElementHelp> mElements;
};

#endif
