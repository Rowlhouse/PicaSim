#ifndef AERODOCUMENT_H
#define AERODOCUMENT_H

#include "XmlText.h"

#include <filesystem>
#include <string>
#include <vector>

//======================================================================================================================
/// An aeroplane being edited: its Aeroplane.xml and, usually, the aeroplane settings file that points to it. Both
/// are kept as text, so saving keeps their layout.
///
/// Make changes between BeginEdit and EndEdit, so that they can be undone.
class AeroDocument
{
public:
    AeroDocument();

    /// Opens an aeroplane settings file, or an Aeroplane.xml on its own. Paths are relative to the data
    /// directory, or absolute.
    bool Open(const std::string& path, std::string& error);
    void Close();

    bool IsOpen() const {return !mAeroplanePath.empty();}
    bool HasSettings() const {return !mSettingsPath.empty();}

    /// Writes both files back to where they came from
    bool Save(std::string& error);

    /// Saves a copy as a new aeroplane and carries on editing the copy. A user aeroplane goes in
    /// UserData/Aeroplanes/<name> with its settings in UserSettings/Aeroplane/<name>.xml, and a supplied one in
    /// SystemData/Aeroplanes/<name> and SystemSettings/Aeroplane/<name>.xml (relative to the data directory). The
    /// copy uses the same model, textures and aerofoils as the original.
    bool SaveAs(const std::string& name, bool supplied, std::string& error);

    bool IsModified() const;

    /// True if this is one of the aeroplanes supplied with PicaSim, rather than a user's own
    bool IsSystemAeroplane() const;

    const std::string& GetAeroplanePath() const {return mAeroplanePath;}
    const std::string& GetSettingsPath() const {return mSettingsPath;}

    /// What the settings file's mName gives, such as SystemData/Aeroplanes/ASW15
    std::string GetAeroplaneName() const;
    /// The title from the settings file, or the folder name
    std::string GetTitle() const;

    XmlText& GetAeroplane() {return mAeroplane;}
    const XmlText& GetAeroplane() const {return mAeroplane;}
    XmlText& GetSettings() {return mSettings;}
    const XmlText& GetSettings() const {return mSettings;}

    void BeginEdit();
    void EndEdit();
    /// True between BeginEdit and EndEdit, such as while a part is being dragged
    bool IsEditing() const {return !mEditStack.empty();}

    /// Checks whether something else has changed the open files since they were opened, saved or last checked, and
    /// gives the paths of those whose contents are now different. Each change is only reported once.
    bool CheckChangedOnDisk(std::vector<std::string>& paths);
    /// Replaces what's open with the files as they are now, as an edit that can be undone. If the settings now point
    /// to a different aeroplane, that's opened instead (which can't be undone), and reopened is set.
    bool ReloadFromDisk(std::string& error, bool& reopened);
    /// Carries on with what's open, which then shows as changed, so that saving replaces the changed files
    void IgnoreChangedOnDisk();

    bool CanUndo() const {return !mUndo.empty();}
    bool CanRedo() const {return !mRedo.empty();}
    void Undo();
    void Redo();

    /// Goes up whenever the contents change, so that views know to update
    unsigned GetChangeCount() const {return mChangeCount;}

    /// Lets views update during a long edit, such as dragging a part, before EndEdit
    void MarkChanged() {++mChangeCount;}

    /// The path the game would use for a file in the data directory, or in the user directory for UserData and
    /// UserSettings
    static std::string ResolvePath(const std::string& path);

    /// The full path of a file or folder, as ResolvePath finds it, with the platform's separators, for showing to
    /// the user. Paths starting UserData/ or UserSettings/ are in the user directory, even if they don't exist yet.
    static std::string GetFullPath(const std::string& path);

private:
    struct Snapshot
    {
        std::string mAeroplane;
        std::string mSettings;
    };

    Snapshot TakeSnapshot() const;
    void RestoreSnapshot(const Snapshot& snapshot);

    /// Notes when the files were last written and what's in them, after opening or saving them
    void RememberAeroplaneOnDisk();
    void RememberSettingsOnDisk();

    std::string mAeroplanePath;
    std::string mSettingsPath;
    XmlText     mAeroplane;
    XmlText     mSettings;
    std::string mSavedAeroplane;
    std::string mSavedSettings;

    // What's in the files, as last seen, and when they were written then, to notice changes made by something else
    std::string mDiskAeroplane;
    std::string mDiskSettings;
    std::filesystem::file_time_type mAeroplaneWriteTime;
    std::filesystem::file_time_type mSettingsWriteTime;

    std::vector<Snapshot> mUndo;
    std::vector<Snapshot> mRedo;
    std::vector<Snapshot> mEditStack;
    unsigned mChangeCount;
};

#endif
