#include "AeroDocument.h"

#include "Platform.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace
{
//======================================================================================================================
bool ReadTextFile(const std::string& path, std::string& text)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    text = ss.str();
    return true;
}

//======================================================================================================================
bool WriteTextFile(const std::string& path, const std::string& text)
{
    // Write to a temporary file first, so a failed write doesn't lose the original
    std::string temporary = path + ".saving";
    {
        std::ofstream out(temporary, std::ios::binary);
        if (!out)
            return false;
        out << text;
        if (!out)
            return false;
    }
    return FileSystem::RenameReplacing(temporary, path);
}

//======================================================================================================================
bool StartsWith(const std::string& s, const char* prefix)
{
    return s.compare(0, std::char_traits<char>::length(prefix), prefix) == 0;
}
}

//======================================================================================================================
AeroDocument::AeroDocument() : mChangeCount(0)
{
}

//======================================================================================================================
std::string AeroDocument::ResolvePath(const std::string& path)
{
    return FileSystem::FindPath(path);
}

//======================================================================================================================
std::string AeroDocument::GetFullPath(const std::string& path)
{
    // UserData and UserSettings are in the user directory, even for a file that isn't there yet
    std::string resolved = ResolvePath(path);
    if (resolved == path && (StartsWith(path, "UserData/") || StartsWith(path, "UserSettings/")))
        resolved = FileSystem::GetPrefPath() + path;
    std::error_code error;
    std::filesystem::path full = std::filesystem::absolute(std::filesystem::u8path(resolved), error);
    if (error)
        return resolved;
    return full.lexically_normal().make_preferred().u8string();
}

//======================================================================================================================
bool AeroDocument::Open(const std::string& path, std::string& error)
{
    std::string text;
    if (!ReadTextFile(ResolvePath(path), text))
    {
        error = "Couldn't read " + path;
        return false;
    }
    XmlText xml;
    if (!xml.Parse(text, error))
    {
        error = path + ": " + error;
        return false;
    }

    XmlText settings;
    std::string settingsPath;
    std::string aeroplanePath;
    int settingsElement = xml.FindChild(-1, "AeroplaneSettings");
    if (settingsElement >= 0)
    {
        const std::string* name = xml.GetElement(settingsElement).GetAttribute("mName");
        if (!name || name->empty())
        {
            error = path + " doesn't say which aeroplane it's for (mName)";
            return false;
        }
        settings = xml;
        settingsPath = path;
        aeroplanePath = *name + "/Aeroplane.xml";
        if (!ReadTextFile(ResolvePath(aeroplanePath), text))
        {
            error = "Couldn't read " + aeroplanePath + ", which " + path + " points to";
            return false;
        }
        if (!xml.Parse(text, error))
        {
            error = aeroplanePath + ": " + error;
            return false;
        }
    }
    else
    {
        aeroplanePath = path;
    }

    if (xml.FindChild(-1, "Physics") < 0)
    {
        error = aeroplanePath + " doesn't look like an Aeroplane.xml, as it has no Physics element";
        return false;
    }

    Close();
    mAeroplane = xml;
    mSettings = settings;
    mAeroplanePath = aeroplanePath;
    mSettingsPath = settingsPath;
    mSavedAeroplane = mAeroplane.GetText();
    mSavedSettings = mSettings.GetText();
    ++mChangeCount;
    return true;
}

//======================================================================================================================
void AeroDocument::Close()
{
    mAeroplane = XmlText();
    mSettings = XmlText();
    mAeroplanePath.clear();
    mSettingsPath.clear();
    mSavedAeroplane.clear();
    mSavedSettings.clear();
    mUndo.clear();
    mRedo.clear();
    mEditStack.clear();
    ++mChangeCount;
}

//======================================================================================================================
bool AeroDocument::Save(std::string& error)
{
    if (mAeroplane.GetText() != mSavedAeroplane)
    {
        if (!WriteTextFile(ResolvePath(mAeroplanePath), mAeroplane.GetText()))
        {
            error = "Couldn't write " + mAeroplanePath;
            return false;
        }
        mSavedAeroplane = mAeroplane.GetText();
    }
    if (HasSettings() && mSettings.GetText() != mSavedSettings)
    {
        if (!WriteTextFile(ResolvePath(mSettingsPath), mSettings.GetText()))
        {
            error = "Couldn't write " + mSettingsPath;
            return false;
        }
        mSavedSettings = mSettings.GetText();
    }
    return true;
}

//======================================================================================================================
bool AeroDocument::SaveAs(const std::string& name, bool supplied, std::string& error)
{
    if (name.empty() || name.find_first_of("/\\:*?\"<>|") != std::string::npos || name[0] == '.')
    {
        error = "The name can't be empty, start with '.', or contain any of / \\ : * ? \" < > |";
        return false;
    }

    // Where the data and settings go: the user's own folders, or beside the supplied aeroplanes
    std::string dataRoot = supplied ? std::string("SystemData/") : Platform::GetUserDataPath();
    std::string settingsRoot = supplied ? std::string("SystemSettings/") : Platform::GetUserSettingsPath();
    std::string aeroplaneName = (supplied ? "SystemData/Aeroplanes/" : "UserData/Aeroplanes/") + name;
    std::string folder = dataRoot + "Aeroplanes/" + name;
    std::string settingsPath = settingsRoot + "Aeroplane/" + name + ".xml";
    if (FileSystem::Exists(folder + "/Aeroplane.xml") || FileSystem::Exists(settingsPath))
    {
        error = std::string("There's already ") + (supplied ? "a supplied" : "a user") + " aeroplane called " + name;
        return false;
    }

    FileSystem::MakeDirectory(dataRoot);
    FileSystem::MakeDirectory(dataRoot + "Aeroplanes");
    FileSystem::MakeDirectory(folder);
    FileSystem::MakeDirectory(settingsRoot);
    FileSystem::MakeDirectory(settingsRoot + "Aeroplane");

    if (!WriteTextFile(folder + "/Aeroplane.xml", mAeroplane.GetText()))
    {
        error = "Couldn't write " + folder + "/Aeroplane.xml";
        return false;
    }

    // The settings point at the copy, and a user aeroplane is shown in the User tab
    XmlText settings = mSettings;
    int root = settings.FindChild(-1, "AeroplaneSettings");
    if (root < 0)
    {
        std::string parseError;
        settings.Parse("<AeroplaneSettings\n/>\n", parseError);
        root = settings.FindChild(-1, "AeroplaneSettings");
    }
    settings.SetAttribute(root, "mName", aeroplaneName);
    settings.SetAttribute(root, "mTitle", name);
    const std::string* type = settings.GetElement(root).GetAttribute("mType");
    unsigned typeBits = type ? (unsigned) strtoul(type->c_str(), nullptr, 10) : 0;
    settings.SetAttribute(root, "mType", std::to_string(supplied ? (typeBits & ~4u) : (typeBits | 4u)));
    if (!WriteTextFile(settingsPath, settings.GetText()))
    {
        error = "Couldn't write " + settingsPath;
        return false;
    }

    mAeroplanePath = aeroplaneName + "/Aeroplane.xml";
    mSettingsPath = settingsPath;
    mSettings = settings;
    mSavedAeroplane = mAeroplane.GetText();
    mSavedSettings = mSettings.GetText();
    ++mChangeCount;
    return true;
}

//======================================================================================================================
bool AeroDocument::IsModified() const
{
    return mAeroplane.GetText() != mSavedAeroplane || mSettings.GetText() != mSavedSettings;
}

//======================================================================================================================
bool AeroDocument::IsSystemAeroplane() const
{
    return StartsWith(mAeroplanePath, "SystemData/") || StartsWith(mSettingsPath, "SystemSettings/");
}

//======================================================================================================================
std::string AeroDocument::GetAeroplaneName() const
{
    const std::string suffix = "/Aeroplane.xml";
    if (mAeroplanePath.size() > suffix.size() &&
        mAeroplanePath.compare(mAeroplanePath.size() - suffix.size(), suffix.size(), suffix) == 0)
        return mAeroplanePath.substr(0, mAeroplanePath.size() - suffix.size());
    return mAeroplanePath;
}

//======================================================================================================================
std::string AeroDocument::GetTitle() const
{
    int root = mSettings.FindChild(-1, "AeroplaneSettings");
    if (root >= 0)
    {
        const std::string* title = mSettings.GetElement(root).GetAttribute("mTitle");
        if (title && !title->empty())
            return *title;
    }
    std::string name = GetAeroplaneName();
    size_t slash = name.find_last_of("/\\");
    return slash == std::string::npos ? name : name.substr(slash + 1);
}

//======================================================================================================================
AeroDocument::Snapshot AeroDocument::TakeSnapshot() const
{
    Snapshot snapshot;
    snapshot.mAeroplane = mAeroplane.GetText();
    snapshot.mSettings = mSettings.GetText();
    return snapshot;
}

//======================================================================================================================
void AeroDocument::RestoreSnapshot(const Snapshot& snapshot)
{
    std::string error;
    mAeroplane.Parse(snapshot.mAeroplane, error);
    mSettings.Parse(snapshot.mSettings, error);
    ++mChangeCount;
}

//======================================================================================================================
void AeroDocument::BeginEdit()
{
    mEditStack.push_back(TakeSnapshot());
}

//======================================================================================================================
void AeroDocument::EndEdit()
{
    if (mEditStack.empty())
        return;
    Snapshot before = mEditStack.back();
    mEditStack.pop_back();
    // Nested edits are undone as part of the outermost one
    if (!mEditStack.empty())
        return;
    if (before.mAeroplane == mAeroplane.GetText() && before.mSettings == mSettings.GetText())
        return;
    mUndo.push_back(before);
    mRedo.clear();
    ++mChangeCount;
}

//======================================================================================================================
void AeroDocument::Undo()
{
    if (mUndo.empty())
        return;
    mRedo.push_back(TakeSnapshot());
    RestoreSnapshot(mUndo.back());
    mUndo.pop_back();
}

//======================================================================================================================
void AeroDocument::Redo()
{
    if (mRedo.empty())
        return;
    mUndo.push_back(TakeSnapshot());
    RestoreSnapshot(mRedo.back());
    mRedo.pop_back();
}
