#include "AeroHelp.h"
#include "Theme.h"

#include <fstream>
#include <regex>
#include <sstream>

namespace
{
//======================================================================================================================
std::string Trim(const std::string& s)
{
    size_t start = s.find_first_not_of(" \t\r");
    if (start == std::string::npos)
        return "";
    size_t end = s.find_last_not_of(" \t\r");
    return s.substr(start, end - start + 1);
}

//======================================================================================================================
std::vector<std::string> SplitCells(const std::string& line)
{
    // "| a | b | c |" gives a, b, c. Pipes in the description are escaped as \|.
    std::vector<std::string> cells;
    std::string cell;
    for (size_t i = 1 ; i < line.size() ; ++i)
    {
        if (line[i] == '\\' && i + 1 < line.size() && line[i + 1] == '|')
        {
            cell += '|';
            ++i;
        }
        else if (line[i] == '|')
        {
            cells.push_back(Trim(cell));
            cell.clear();
        }
        else
        {
            cell += line[i];
        }
    }
    return cells;
}

//======================================================================================================================
/// Expands names like positionX/Y/Z, colourR/G/B and controlPerChannelN into the attribute names
std::vector<std::string> Expand(const std::string& name)
{
    std::smatch m;
    static const std::regex xyz("(\\w+?)X/Y/Z(/W)?");
    static const std::regex rgb("(\\w+?)R/G/B");
    if (std::regex_match(name, m, xyz))
    {
        std::vector<std::string> names = {m[1].str() + "X", m[1].str() + "Y", m[1].str() + "Z"};
        if (m[2].matched)
            names.push_back(m[1].str() + "W");
        return names;
    }
    if (std::regex_match(name, m, rgb))
        return {m[1].str() + "R", m[1].str() + "G", m[1].str() + "B"};
    if (name.size() > 1 && name.back() == 'N')
    {
        // Channels 0 to 6 are read
        std::vector<std::string> names;
        for (int i = 0 ; i != 7 ; ++i)
            names.push_back(name.substr(0, name.size() - 1) + std::to_string(i));
        return names;
    }
    return {name};
}

//======================================================================================================================
std::vector<std::string> SplitDefaults(const std::string& defaults)
{
    std::vector<std::string> parts;
    std::stringstream ss(defaults);
    std::string part;
    while (std::getline(ss, part, ','))
        parts.push_back(Trim(part));
    return parts;
}
}

//======================================================================================================================
const SettingHelp* ElementHelp::GetSetting(const std::string& attribute) const
{
    for (const SettingHelp& setting : mSettings)
    {
        if (setting.mAttribute == attribute)
            return &setting;
    }
    return nullptr;
}

//======================================================================================================================
bool AeroHelp::Load()
{
    // The source tree's docs first, when running from data/, then the copy beside the program
    const char* places[] = {"../docs/AeroplaneXML.md", "docs/AeroplaneXML.md", "AeroplaneXML.md"};
    for (const char* place : places)
    {
        if (LoadFile(place))
            return true;
    }
    std::string installed = FindEditorResource("AeroplaneXML.md");
    return !installed.empty() && LoadFile(installed);
}

//======================================================================================================================
bool AeroHelp::LoadFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;

    mElements.clear();
    mPath = path;

    ElementHelp* element = nullptr;
    std::string group;
    bool inSettings = false;
    std::string intro;
    std::string line;
    static const std::regex range("\\s*`(\\w*?)(\\d+)` to `\\1(\\d+)`\\s*");
    static const std::regex codeName("`([^`]+)`");

    auto finishIntro = [&]()
    {
        if (element && element->mIntro.empty())
            element->mIntro = PlainText(Trim(intro));
        intro.clear();
    };

    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        if (line.compare(0, 3, "## ") == 0)
        {
            finishIntro();
            std::string path = Trim(line.substr(3));
            size_t slash = path.rfind('/');
            std::string name = Trim(slash == std::string::npos ? path : path.substr(slash + 1));
            element = &mElements[name];
            element->mName = name;
            element->mPath = path;
            group.clear();
            inSettings = false;
            continue;
        }
        if (!element)
            continue;

        if (line.compare(0, 9, "<details>") == 0 || line.compare(0, 4, "### ") == 0 || line.compare(0, 1, "|") == 0)
        {
            finishIntro();
            inSettings = true;
        }
        if (line.compare(0, 4, "### ") == 0)
        {
            group = Trim(line.substr(4));
            element->mGroups.push_back(group);
            continue;
        }
        if (!inSettings)
        {
            // Collect the introduction, without images and HTML
            if (line.compare(0, 2, "![") != 0 && line.compare(0, 1, "<") != 0)
                intro += line + "\n";
            continue;
        }
        if (line.compare(0, 3, "| `") != 0)
            continue;

        std::vector<std::string> cells = SplitCells(line);
        if (cells.size() < 4)
            continue;

        std::vector<std::string> docNames;
        std::smatch m;
        if (std::regex_match(cells[0], m, range))
        {
            for (int i = std::stoi(m[2].str()) ; i <= std::stoi(m[3].str()) ; ++i)
                docNames.push_back(m[1].str() + std::to_string(i));
        }
        else
        {
            for (std::sregex_iterator it(cells[0].begin(), cells[0].end(), codeName), end ; it != end ; ++it)
                docNames.push_back((*it)[1].str());
        }

        std::string description = PlainText(cells[3]);
        bool notUsed = description.compare(0, 8, "Not used") == 0;
        for (const std::string& docName : docNames)
        {
            std::vector<std::string> attributes = Expand(docName);
            std::vector<std::string> defaults = SplitDefaults(cells[1]);
            for (size_t i = 0 ; i != attributes.size() ; ++i)
            {
                SettingHelp setting;
                setting.mAttribute = attributes[i];
                setting.mDocName = docName;
                setting.mGroup = group;
                setting.mDefault = defaults.size() == attributes.size() ? defaults[i] : PlainText(cells[1]);
                setting.mUnits = PlainText(cells[2]);
                setting.mDescription = description;
                setting.mNotUsed = notUsed;
                element->mSettings.push_back(setting);
            }
        }
    }
    finishIntro();
    return !mElements.empty();
}

//======================================================================================================================
const ElementHelp* AeroHelp::GetElement(const std::string& name) const
{
    auto it = mElements.find(name);
    return it == mElements.end() ? nullptr : &it->second;
}

//======================================================================================================================
const SettingHelp* AeroHelp::GetSetting(const std::string& element, const std::string& attribute) const
{
    const ElementHelp* e = GetElement(element);
    return e ? e->GetSetting(attribute) : nullptr;
}

//======================================================================================================================
std::string AeroHelp::PlainText(const std::string& markdown)
{
    static const std::regex link("\\[([^\\]]*)\\]\\([^)]*\\)");
    static const std::regex bold("\\*\\*([^*]*)\\*\\*");
    std::string text = std::regex_replace(markdown, link, "$1");
    text = std::regex_replace(text, bold, "$1");
    std::string result;
    for (char c : text)
    {
        if (c != '`')
            result += c;
    }
    return result;
}
