#ifndef EDITORAPP_H
#define EDITORAPP_H

#include "AeroDocument.h"
#include "AeroHelp.h"
#include "EditorHost.h"
#include "EditorView.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

struct SettingHelp;
struct ElementHelp;
class Aeroplane;

//======================================================================================================================
/// The editor's window: menus, panels and the aeroplane being edited
class EditorApp
{
public:
    explicit EditorApp(EditorHost& host);
    ~EditorApp();

    /// Runs until the user quits. Needs the window and OpenGL to be set up.
    int Run(const std::string& fileToOpen);

    /// For checking the editor: selects the element with this name (or element type) once the file is open, and
    /// saves a picture of the window to screenshotFile after a few frames, then quits.
    void SetTestOptions(const std::string& selectName, const std::string& screenshotFile);

private:
    struct AeroplaneEntry
    {
        std::string mPath;   ///< The settings file
        std::string mTitle;
        std::string mName;   ///< Where its Aeroplane.xml is
        bool        mUser;
    };

    enum PendingAction
    {
        PENDING_NONE,
        PENDING_OPEN,
        PENDING_CLOSE,
        PENDING_QUIT
    };

    void InitImGui();
    void ShutdownImGui();

    void Frame();
    void SetUpDefaultLayout(unsigned dockspaceID);
    void HandleShortcuts();
    void DrawMenuBar();
    void DrawOutline();
    void DrawOutlineNode(int element);
    void DrawElementMenu(int element);
    void DrawDetails();
    void DrawHelp();
    void DrawView();
    void DrawOpenWindow();
    void DrawSaveAsPopup();
    void DrawUnsavedPopup();
    void DrawMessagePopup();

    void RequestAction(PendingAction action, const std::string& path = "");
    void DoAction(PendingAction action, const std::string& path);
    void OpenFile(const std::string& path);
    /// Saves, or asks for a name for a user copy if this is a supplied aeroplane. Returns true if it saved.
    bool SaveOrAskForName();
    void RefreshAeroplaneList();
    void ShowMessage(const std::string& message);
    void UpdateWindowTitle();
    /// Builds the aeroplane again from the document, if it has changed
    void UpdateAeroplane();
    /// Where the aeroplane is shown, above the ground
    Vector3 GetHoldPosition() const;
    /// Puts the aeroplane back where it's shown, level and still
    void HoldAeroplane();

    /// The kinds of element that can go inside an element with this name, from the reference
    std::vector<std::string> GetChildTypes(const std::string& parentName) const;
    std::string GetLabel(int element) const;
    std::string MakeUniqueName(const std::string& elementName, const std::string& base) const;

    EditorHost&  mHost;
    EditorView   mView;
    EditorController mController;
    std::unique_ptr<Aeroplane> mAeroplane;
    unsigned     mBuiltChangeCount;
    std::string  mBuildProblem;
    AeroDocument mDocument;
    AeroHelp     mHelp;
    int          mSelected;
    const SettingHelp* mHelpSetting;
    std::string  mHelpAttribute;

    bool mQuit;
    bool mShowOpenWindow;
    bool mOpenSaveAsPopup;
    bool mAllowSavingSuppliedAeroplanes;
    bool mLayoutDone;
    PendingAction mPendingAction;
    std::string   mPendingPath;
    PendingAction mAfterSaveAction;
    std::string   mAfterSavePath;
    bool          mOpenUnsavedPopup;

    std::vector<AeroplaneEntry> mAeroplanes;
    char mFilter[128];
    char mNewName[128];
    std::string mMessage;
    bool mOpenMessagePopup;
    std::string mIniPath;
    std::string mLastTitle;

    std::string mTestSelectName;
    std::string mTestScreenshotFile;
    int         mFrameCount;
};

#endif
