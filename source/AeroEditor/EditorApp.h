#ifndef EDITORAPP_H
#define EDITORAPP_H

#include "AeroDocument.h"
#include "AeroHelp.h"
#include "EditorHost.h"
#include "EditorView.h"
#include "KeyBindings.h"
#include "SummaryPanel.h"
#include "ControlsPanel.h"
#include "AnalysisPanel.h"
#include "TrimPanel.h"
#include "GlidePanel.h"
#include "Theme.h"
#include "Validation.h"
#include "Placement.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

struct SettingHelp;
struct ImGuiContext;
struct ImGuiSettingsHandler;
struct ImGuiTextBuffer;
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
    /// Looks at the aeroplane from this direction, for screenshots
    /// Uses this theme, rather than the saved one, for screenshots
    void SetTestTheme(const std::string& name) {mTestTheme = name;}
    /// Finds a trim once the file is open, for screenshots
    void SetTestTrim(float speed, TrimMethod method) {mTrim.RequestFind(speed, method);}
    void SetTestView(float yaw, float pitch) {mTestSetView = true; mTestYaw = yaw; mTestPitch = pitch;}
    /// Sets a channel once the file is open, for screenshots
    void SetTestControl(int channel, float value) {mTestControls.push_back(std::make_pair(channel, value));}
    void SetTestOptions(const std::string& selectName, const std::string& focusWindow,
                        const std::string& screenshotFile);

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
    // Keeps the options in AeroEditor.ini, with ImGui's layout
    static void* SettingsReadOpen(ImGuiContext*, ImGuiSettingsHandler* handler, const char* name);
    static void SettingsReadLine(ImGuiContext*, ImGuiSettingsHandler* handler, void* entry, const char* line);
    static void SettingsWriteAll(ImGuiContext*, ImGuiSettingsHandler* handler, ImGuiTextBuffer* buffer);
    void ShutdownImGui();

    void Frame();
    void SetUpDefaultLayout(unsigned dockspaceID, bool force);
    /// Docks any panel that the saved layout doesn't know about beside the panel it goes with
    void DockNewWindows();
    /// A usable size and position for a panel that's floating with nothing saved
    void SetDefaultWindowSize();
    void HandleShortcuts();
    void DrawMenuBar();
    void DrawOutline();
    void DrawOutlineNode(int element);
    void DrawElementMenu(int element);
    void DrawDetails();
    void DrawHelp();
    void DrawView();
    void DrawSummary();
    void DrawControls();
    void DrawAnalysis();
    void DrawTrim();
    void DrawGlide();
    void DrawProblems();
    void DrawOpenWindow();
    void DrawSaveAsPopup();
    /// Opens the Make Thumbnail window, or brings it to the front
    void OpenThumbnailWindow();
    void DrawThumbnailWindow();
    /// Where the thumbnail goes, as the settings refer to it
    std::string GetThumbnailFile() const;
    /// Takes the thumbnail and saves it, and points the aeroplane's settings at it if asked
    bool SaveThumbnail(std::string& message);
    /// Loads the aeroplane's current thumbnail, to show beside the new one
    void LoadCurrentThumbnail();
    void DrawUnsavedPopup();
    void DrawMessagePopup();
    /// Every so often, checks whether something else has changed the open files, and if so asks what to do
    void CheckChangedOnDisk();
    void DrawChangedOnDiskPopup();
    /// Starts afresh after opening an aeroplane
    void ResetAfterOpening();

    void RequestAction(PendingAction action, const std::string& path = "");
    void DoAction(PendingAction action, const std::string& path);
    void OpenFile(const std::string& path);
    /// Saves, or asks for a name for a copy if this is a supplied aeroplane. Returns true if it saved.
    bool SaveOrAskForName();
    /// Shows Save As, with the name filled in
    void OpenSaveAs();
    /// Remembers a file in Open Recent
    void AddRecentFile(const std::string& path);
    /// The names of the aeroplane's 3D models, from its Graphics/Model elements
    std::vector<std::string> GetModelNames() const;
    void RefreshAeroplaneList();
    void ShowMessage(const std::string& message);
    void UpdateWindowTitle();
    /// Builds the aeroplane again from the document, if it has changed
    void UpdateAeroplane();
    /// (Re)builds the live aeroplane from the text of an Aeroplane.xml, with the document's settings. Returns null,
    /// with a description in problem, if PicaSim couldn't read it.
    Aeroplane* BuildAeroplane(const std::string& text, std::string& problem);
    /// Where the aeroplane is shown: above the scenery's pilot spot, at the chosen height
    Vector3 GetHoldPosition() const;
    /// Where the aeroplane is shown, turned as chosen
    Transform GetHoldTransform() const;
    /// The height above the ground that's used when it's automatic
    float GetAutomaticHeight() const;
    /// Moves the aeroplane, and the view with it, to the hold position, after something it depends on has changed.
    /// oldPosition is where it was.
    void MoveToHoldPosition(const Vector3& oldPosition);
    /// Shows a scenery and lighting (or the plain ground and default lighting, if empty), and remembers them
    void ShowScenery(const std::string& sceneryFile, const std::string& lightingFile);
    /// Finds the sceneries and lightings that can be shown, the first time they're needed
    void MakeSceneryLists();
    /// The Scenery, Lighting and Aeroplane Height menus
    void DrawSceneryMenus();
    /// Puts the aeroplane back where it's shown, level and still
    void HoldAeroplane();
    /// Sets up the manipulator for the selected element, if it has a position that can be moved
    void PrepareGizmo(GizmoTarget& gizmo) const;
    /// Makes the changes from dragging the manipulator
    void ApplyGizmo(const GizmoTarget& gizmo);
    Vector3 mScaleStartExtents = Vector3(1, 1, 1); ///< The selected part's extents when scaling started
    void DuplicateElement(int element);
    /// Adds a new part with its usual settings filled in, inside parent or, if after isn't -1, straight after it
    void AddNewPart(int parent, int after, const std::string& type);
    /// Adds a part, straight after source, that copies (and if asked, mirrors) source
    void AddCopy(int source, bool mirror);
    void DeleteElement(int element);

    /// The kinds of element that can go inside an element with this name, from the reference
    std::vector<std::string> GetChildTypes(const std::string& parentName) const;
    std::string GetLabel(int element) const;
    /// The icon for an element, by its kind: folders for sections, and a picture for each kind of part
    const char* GetIcon(int element) const;
    std::string MakeUniqueName(const std::string& elementName, const std::string& base) const;

    EditorHost&  mHost;
    KeyBindings  mKeys;
    EditorView   mView;
    SummaryPanel mSummary;
    ControlsPanel mControls;
    AnalysisPanel mAnalysis;
    TrimPanel mTrim;
    GlidePanel mGlide;
    EditorController mController;
    std::unique_ptr<Aeroplane> mAeroplane;
    unsigned     mBuiltChangeCount;
    std::string  mBuildProblem;
    std::vector<Problem> mProblems;
    unsigned     mProblemsChangeCount;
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
    bool mResetLayout;
    EditorTheme mTheme = THEME_LIGHT;
    float mUiScale = 1.0f;     ///< For the screen's DPI
    std::string mTestTheme;
    int  mFocusDetailsTab; ///< Frames until the details are brought to the front, after building the default layout
    bool mShowOutline;
    bool mShowDetails;
    bool mShowView;
    bool mShowSummary;
    bool mShowControls;
    bool mShowAnalysis;
    bool mShowTrim;
    bool mShowGlide;
    bool mShowHelp;
    bool mShowProblems;
    bool mDragging;
    bool mShowKeyBindings;
    PendingAction mPendingAction;
    std::string   mPendingPath;
    PendingAction mAfterSaveAction;
    std::string   mAfterSavePath;
    bool          mOpenUnsavedPopup;

    std::vector<AeroplaneEntry> mAeroplanes;
    char mFilter[128];
    char mNewName[128];
    bool mSaveAsSupplied = false;     ///< Save As makes a supplied aeroplane, rather than a user one
    std::string mSuppliedSavePath;    ///< A supplied aeroplane made with Save As, which can then be saved
    int  mOpenSelection = -1;         ///< The aeroplane chosen in the Open window
    std::vector<std::string> mRecentFiles; ///< Most recent first

    /// The scenery and lighting shown in the 3D view, which are only for looks. Empty for the plain ground and
    /// the default lighting.
    std::string mSceneryFile;
    std::string mLightingFile;
    float mAeroplaneHeight = -1.0f;   ///< The height of the aeroplane above the ground, or below 0 for automatic
    /// How the aeroplane is turned, in degrees: roll (right wing down), pitch (nose up) and yaw (nose left)
    Vector3 mAeroplaneAttitude = Vector3(0, 0, 0);
    float mViewHeading = 0.0f;        ///< The yaw the view was last turned to match
    struct SceneryEntry
    {
        std::string mTitle;
        std::string mPath;
    };
    std::vector<SceneryEntry> mSceneries;
    std::vector<SceneryEntry> mLightings;
    bool mSceneryListsMade = false;

    bool mShowThumbnailWindow = false;
    char mThumbnailName[128] = {};
    bool mThumbnailSupplied = false;          ///< Beside the supplied thumbnails, rather than the user's
    bool mThumbnailUseForAeroplane = true;    ///< Point the aeroplane's settings at the new thumbnail
    std::unique_ptr<class Texture> mCurrentThumbnail;
    std::string mCurrentThumbnailFile;        ///< The file mCurrentThumbnail was loaded from
    static constexpr int THUMBNAIL_SIZE = 256; ///< The size of PicaSim's thumbnails
    std::string mMessage;
    bool mOpenMessagePopup;
    uint64_t mNextDiskCheckTicks = 0;         ///< When to next check the open files for changes, from SDL_GetTicks64
    std::vector<std::string> mChangedOnDisk;  ///< The open files that something else has changed
    bool mOpenChangedOnDiskPopup = false;
    std::string mIniPath;
    std::string mLastTitle;

    std::string mTestSelectName;
    std::string mTestFocusWindow;
    std::string mTestScreenshotFile;
    bool  mTestSetView;
    float mTestYaw;
    float mTestPitch;
    std::vector<std::pair<int, float>> mTestControls;
    int         mFrameCount;
};

#endif
