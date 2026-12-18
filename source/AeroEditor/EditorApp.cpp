#include "EditorApp.h"
#include "Aeroplane.h"
#include "AeroplanePhysics.h"
#include "AeroplaneGraphics.h"
#include "Environment.h"
#include "Parts.h"
#include "PartTemplates.h"
#include "Placement.h"

#include "Platform.h"
#include "../Platform/Window.h"
#include "../Framework/Graphics.h"

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl2.h"
#include "ImGuizmo.h"
#include "implot.h"
#include "Theme.h"
#include "Icons.h"
#include "PartIcons.h"

#include "tinyxml.h"
#include "stb_image_write.h"
#include "Texture.h"

#include <SDL.h>
#include <algorithm>
#include <cstring>
#include <set>

namespace
{
const char* OUTLINE_WINDOW = "Outline";
const char* DETAILS_WINDOW = "Details";
const char* HELP_WINDOW = "Help";
const char* VIEW_WINDOW = "View";
const char* SUMMARY_WINDOW = "Summary";
const char* CONTROLS_WINDOW = "Controls";
const char* ANALYSIS_WINDOW = "Analysis";
const char* TRIM_WINDOW = "Trim";
const char* GLIDE_WINDOW = "Glide Polar";
const char* PROBLEMS_WINDOW = "Problems";
const char* THUMBNAIL_WINDOW = "Make Thumbnail";

#define UNKNOWN_COLOUR (GetThemeColours().mWarning)
#define NOT_USED_COLOUR (GetThemeColours().mNotUsed)

//======================================================================================================================
bool EndsWith(const std::string& s, const std::string& suffix)
{
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

//======================================================================================================================
/// PicaSim's thumbnails have a bevel, so they look raised: the top and left edges are lighter and the bottom and
/// right edges darker, fading out over a few pixels, and meeting on the diagonals at the corners
const float BEVEL_WIDTH = 8.0f / 256.0f;  ///< As a fraction of the thumbnail's size
const float BEVEL_STRENGTH = 0.3f;        ///< How far towards white or black the very edge goes

//======================================================================================================================
void AddBevel(std::vector<unsigned char>& rgb, int size)
{
    const float width = size * BEVEL_WIDTH;
    for (int y = 0 ; y != size ; ++y)
    {
        for (int x = 0 ; x != size ; ++x)
        {
            const float toLight = std::min(x, y) + 0.5f;
            const float toDark = std::min(size - 1 - x, size - 1 - y) + 0.5f;
            const float distance = std::min(toLight, toDark);
            if (distance >= width)
                continue;
            const float amount = BEVEL_STRENGTH * (1.0f - distance / width);
            for (int c = 0 ; c != 3 ; ++c)
            {
                unsigned char& value = rgb[(y * size + x) * 3 + c];
                const float v = value;
                value = (unsigned char) lroundf(toLight < toDark ? v + (255.0f - v) * amount : v * (1.0f - amount));
            }
        }
    }
}

//======================================================================================================================
/// The bevel drawn over a picture on screen, near enough, for showing what a thumbnail will look like
void DrawBevel(const ImVec2& min, const ImVec2& max)
{
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const float width = (max.x - min.x) * BEVEL_WIDTH;
    const ImU32 light = IM_COL32(255, 255, 255, (int) (255 * BEVEL_STRENGTH));
    const ImU32 dark = IM_COL32(0, 0, 0, (int) (255 * BEVEL_STRENGTH));
    const ImU32 none = IM_COL32(0, 0, 0, 0);
    const ImU32 noLight = IM_COL32(255, 255, 255, 0);
    drawList->AddRectFilledMultiColor(min, ImVec2(max.x, min.y + width), light, light, noLight, noLight);
    drawList->AddRectFilledMultiColor(min, ImVec2(min.x + width, max.y), light, noLight, noLight, light);
    drawList->AddRectFilledMultiColor(ImVec2(min.x, max.y - width), max, none, none, dark, dark);
    drawList->AddRectFilledMultiColor(ImVec2(max.x - width, min.y), max, none, dark, dark, none);
}

//======================================================================================================================
/// Labelled full paths, one per row, wrapped if they're wider than the window when wrap is set
void DrawPaths(const char* id, const std::vector<std::pair<const char*, std::string>>& rows, bool wrap = true)
{
    if (!ImGui::BeginTable(id, 2, ImGuiTableFlags_SizingFixedFit))
        return;
    ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("path", ImGuiTableColumnFlags_WidthStretch);
    for (const auto& row : rows)
    {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextDisabled("%s", row.first);
        ImGui::TableNextColumn();
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        if (wrap)
            ImGui::TextWrapped("%s", row.second.c_str());
        else
            ImGui::TextUnformatted(row.second.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::EndTable();
}

//======================================================================================================================
std::string Lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {return (char) tolower(c);});
    return s;
}

//======================================================================================================================
void HelpTooltip(const SettingHelp* help)
{
    if (!help || !ImGui::BeginItemTooltip())
        return;
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
    ImGui::TextUnformatted(help->mDescription.c_str());
    if (!help->mDefault.empty())
        ImGui::TextDisabled("Default: %s %s", help->mDefault.c_str(), help->mUnits.c_str());
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
}

//======================================================================================================================
/// Reads XML text as TiXmlDocument::LoadFile would, converting line endings first
bool ParseLikeFile(const std::string& text, TiXmlDocument& doc)
{
    std::string lf;
    lf.reserve(text.size());
    for (size_t i = 0 ; i != text.size() ; ++i)
    {
        if (text[i] == '\r')
        {
            lf += '\n';
            if (i + 1 < text.size() && text[i + 1] == '\n')
                ++i;
        }
        else
        {
            lf += text[i];
        }
    }
    doc.Parse(lf.c_str());
    return !doc.Error();
}

//======================================================================================================================
class SilentLoadingScreen : public LoadingScreenHelper
{
public:
    void Update(const char*) OVERRIDE {}
};
}

//======================================================================================================================
EditorApp::EditorApp(EditorHost& host)
    : mHost(host), mView(host, mKeys), mBuiltChangeCount(0), mSelected(-1), mHelpSetting(nullptr), mQuit(false),
      mShowOpenWindow(false), mOpenSaveAsPopup(false),
      mAllowSavingSuppliedAeroplanes(false), mLayoutDone(false), mResetLayout(false), mFocusDetailsTab(0),
      mShowOutline(true), mShowDetails(true), mShowView(true), mShowSummary(true), mShowControls(true), mShowAnalysis(true), mShowTrim(true), mShowGlide(true), mShowHelp(true), mShowProblems(true), mDragging(false), mTestSetView(false), mTestYaw(0.0f), mTestPitch(0.0f), mShowKeyBindings(false), mProblemsChangeCount(0), mPendingAction(PENDING_NONE),
      mAfterSaveAction(PENDING_NONE), mOpenUnsavedPopup(false), mOpenMessagePopup(false), mFrameCount(0)
{
    mFilter[0] = 0;
    mNewName[0] = 0;
}

//======================================================================================================================
EditorApp::~EditorApp()
{
    if (mAeroplane)
        mAeroplane->Terminate();
}

//======================================================================================================================
Vector3 EditorApp::GetHoldPosition() const
{
    // Over the scenery's pilot spot, which is generally clear of hills and trees. The plain ground's is the middle.
    const Vector3& spot = mHost.GetSettings().mEnvironmentSettings.mObserverPosition;
    const float height = mAeroplaneHeight >= 0.0f ? mAeroplaneHeight : GetAutomaticHeight();
    return Vector3(spot.x, spot.y, Environment::GetTerrain().GetTerrainHeight(spot.x, spot.y, true) + height);
}

//======================================================================================================================
float EditorApp::GetAutomaticHeight() const
{
    // Clear of the ground
    float height = 3.0f;
    if (mAeroplane && mAeroplane->GetPhysics())
        height = std::max(height, mAeroplane->GetPhysics()->getAABBRadius() + 1.0f);
    return height;
}

//======================================================================================================================
void EditorApp::MoveToHoldPosition(const Vector3& oldPosition)
{
    if (mAeroplane)
        HoldAeroplane();
    const Vector3 position = GetHoldPosition();
    mView.ShiftView(position - oldPosition);
    // The view turns with the aeroplane, so it keeps looking at the same side of it
    const float turn = mAeroplaneAttitude.z - mViewHeading;
    if (turn != 0.0f)
        mView.TurnViewAbout(position, turn);
    mViewHeading = mAeroplaneAttitude.z;
    mView.SetHeading(mViewHeading);
    mView.SetKeepAboveGround(!mSceneryFile.empty());
}

//======================================================================================================================
void EditorApp::ShowScenery(const std::string& sceneryFile, const std::string& lightingFile)
{
    const Vector3 oldPosition = GetHoldPosition();
    if (mHost.SetScenery(sceneryFile, lightingFile))
    {
        mSceneryFile = sceneryFile;
        mLightingFile = lightingFile;
    }
    else
    {
        ShowMessage("Couldn't show that scenery or lighting, so the plain ground and default lighting are shown.");
        mSceneryFile.clear();
        mLightingFile.clear();
        mHost.SetScenery(mSceneryFile, mLightingFile);
    }
    ImGui::MarkIniSettingsDirty();
    MoveToHoldPosition(oldPosition);
}

//======================================================================================================================
void EditorApp::MakeSceneryLists()
{
    if (mSceneryListsMade)
        return;
    mSceneryListsMade = true;
    for (const std::string& base : {std::string("SystemSettings/"), Platform::GetUserSettingsPath()})
    {
        for (const std::string& file : FileSystem::ListDirectory(base + "Environment/"))
        {
            SceneryEntry entry;
            entry.mPath = base + "Environment/" + file;
            if (EndsWith(Lower(file), ".xml") && EditorHost::CanShowScenery(entry.mPath, &entry.mTitle))
            {
                if (entry.mTitle.empty())
                    entry.mTitle = file.substr(0, file.size() - 4);
                mSceneries.push_back(entry);
            }
        }
        for (const std::string& file : FileSystem::ListDirectory(base + "Lighting/"))
        {
            SceneryEntry entry;
            entry.mPath = base + "Lighting/" + file;
            LightingSettings lighting;
            if (EndsWith(Lower(file), ".xml") && lighting.LoadFromFile(entry.mPath))
            {
                entry.mTitle = lighting.mTitle.empty() ? file.substr(0, file.size() - 4) : lighting.mTitle;
                mLightings.push_back(entry);
            }
        }
    }
    auto byTitle = [](const SceneryEntry& a, const SceneryEntry& b) {return Lower(a.mTitle) < Lower(b.mTitle);};
    std::sort(mSceneries.begin(), mSceneries.end(), byTitle);
    std::sort(mLightings.begin(), mLightings.end(), byTitle);
}

//======================================================================================================================
void EditorApp::DrawSceneryMenus()
{
    const char* onlyForLooks = "It's only for looks. The analysis always uses standard sea level air with no wind, "
        "whatever is shown.";

    bool open = ImGui::BeginMenu("Scenery");
    ImGui::SetItemTooltip("The ground and surroundings in the 3D view, from PicaSim's sceneries. The aeroplane is "
        "shown over the pilot's spot. %s", onlyForLooks);
    if (open)
    {
        MakeSceneryLists();
        if (ImGui::MenuItem("Plain ground", nullptr, mSceneryFile.empty()) && !mSceneryFile.empty())
            ShowScenery("", mLightingFile);
        ImGui::Separator();
        for (const SceneryEntry& entry : mSceneries)
        {
            if (ImGui::MenuItem(entry.mTitle.c_str(), nullptr, mSceneryFile == entry.mPath) &&
                mSceneryFile != entry.mPath)
                ShowScenery(entry.mPath, mLightingFile);
            ImGui::SetItemTooltip("%s", AeroDocument::GetFullPath(entry.mPath).c_str());
        }
        if (mSceneries.empty())
            ImGui::TextDisabled("No sceneries found");
        ImGui::TextDisabled("Panoramic sceneries can't be shown, as they're pictures from one spot");
        ImGui::EndMenu();
    }

    open = ImGui::BeginMenu("Lighting");
    ImGui::SetItemTooltip("The sky and the light in the 3D view, from PicaSim's lighting. %s", onlyForLooks);
    if (open)
    {
        MakeSceneryLists();
        if (ImGui::MenuItem("Default", nullptr, mLightingFile.empty()) && !mLightingFile.empty())
            ShowScenery(mSceneryFile, "");
        ImGui::Separator();
        for (const SceneryEntry& entry : mLightings)
        {
            if (ImGui::MenuItem(entry.mTitle.c_str(), nullptr, mLightingFile == entry.mPath) &&
                mLightingFile != entry.mPath)
                ShowScenery(mSceneryFile, entry.mPath);
            ImGui::SetItemTooltip("%s", AeroDocument::GetFullPath(entry.mPath).c_str());
        }
        ImGui::EndMenu();
    }

    open = ImGui::BeginMenu("Aeroplane Position");
    ImGui::SetItemTooltip("How high the aeroplane is shown above the ground, and how it's turned. The smoke "
        "streams back from it however it's turned. %s", onlyForLooks);
    if (open)
    {
        bool automatic = mAeroplaneHeight < 0.0f;
        if (ImGui::Checkbox("Automatic", &automatic))
        {
            const Vector3 oldPosition = GetHoldPosition();
            mAeroplaneHeight = automatic ? -1.0f : GetAutomaticHeight();
            MoveToHoldPosition(oldPosition);
            ImGui::MarkIniSettingsDirty();
        }
        ImGui::SetItemTooltip("Clear of the ground: 3 m, or more for a big aeroplane");
        ImGui::BeginDisabled(automatic);
        float height = automatic ? GetAutomaticHeight() : mAeroplaneHeight;
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
        if (ImGui::SliderFloat("Height", &height, 0.0f, 20.0f, "%.1f m"))
        {
            const Vector3 oldPosition = GetHoldPosition();
            mAeroplaneHeight = std::max(height, 0.0f);
            MoveToHoldPosition(oldPosition);
            ImGui::MarkIniSettingsDirty();
        }
        ImGui::SetItemTooltip("The height of the aeroplane's centre above the ground. Ctrl+click to type a value.");
        ImGui::EndDisabled();

        ImGui::Separator();
        struct Angle
        {
            const char* mName;
            float*      mValue;
            float       mLimit;
            const char* mTooltip;
        };
        const Angle angles[] = {
            {"Roll", &mAeroplaneAttitude.x, 180.0f, "Positive is right wing down. Ctrl+click to type a value."},
            {"Pitch", &mAeroplaneAttitude.y, 90.0f, "Positive is nose up. Ctrl+click to type a value."},
            {"Yaw", &mAeroplaneAttitude.z, 180.0f, "Positive is nose to the left. The view turns with the aeroplane, "
                "and the Front, Left and other views are the aeroplane's. Ctrl+click to type a value."}};
        for (const Angle& angle : angles)
        {
            float value = *angle.mValue;
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
            if (ImGui::SliderFloat(angle.mName, &value, -angle.mLimit, angle.mLimit, "%.0f\xc2\xb0"))
            {
                const Vector3 oldPosition = GetHoldPosition();
                *angle.mValue = ClampToRange(value, -angle.mLimit, angle.mLimit);
                MoveToHoldPosition(oldPosition);
                ImGui::MarkIniSettingsDirty();
            }
            ImGui::SetItemTooltip("%s", angle.mTooltip);
        }
        if (ImGui::Button("Level"))
        {
            const Vector3 oldPosition = GetHoldPosition();
            mAeroplaneAttitude = Vector3(0, 0, 0);
            MoveToHoldPosition(oldPosition);
            ImGui::MarkIniSettingsDirty();
        }
        ImGui::SetItemTooltip("No roll, pitch or yaw");
        ImGui::EndMenu();
    }
}

//======================================================================================================================
Transform EditorApp::GetHoldTransform() const
{
    // Roll about the aeroplane's x axis, then pitch about its y axis, then yaw about the vertical
    const Vector3 a = mAeroplaneAttitude * (PI / 180.0f);
    const float cr = cosf(a.x), sr = sinf(a.x), cp = cosf(a.y), sp = sinf(a.y), cy = cosf(a.z), sy = sinf(a.z);
    auto turn = [&](Vector3 v)
    {
        v = Vector3(v.x, v.y * cr - v.z * sr, v.y * sr + v.z * cr);    // Right wing down
        v = Vector3(v.x * cp - v.z * sp, v.y, v.x * sp + v.z * cp);    // Nose up
        return Vector3(v.x * cy - v.y * sy, v.x * sy + v.y * cy, v.z); // Nose left
    };
    Transform tm;
    tm.SetIdentity();
    SetRowX(tm, turn(Vector3(1, 0, 0)));
    SetRowY(tm, turn(Vector3(0, 1, 0)));
    SetRowZ(tm, turn(Vector3(0, 0, 1)));
    tm.SetTrans(GetHoldPosition());
    return tm;
}

//======================================================================================================================
void EditorApp::HoldAeroplane()
{
    mAeroplane->SetTransform(GetHoldTransform(), Vector3(0, 0, 0), Vector3(0, 0, 0));
}

//======================================================================================================================
void EditorApp::PrepareGizmo(GizmoTarget& gizmo) const
{
    if (mSelected < 0 || !mAeroplane)
        return;
    const XmlText& xml = mDocument.GetAeroplane();
    const ElementHelp* help = mHelp.GetElement(xml.GetElement(mSelected).mName);
    if (!help)
        return;
    gizmo.mCanMove = help->GetSetting("positionX") != nullptr;
    gizmo.mCanRotate = help->GetSetting("rotationX") != nullptr;
    gizmo.mCanScale = help->GetSetting("extentsX") != nullptr;
    if (!gizmo.mCanMove)
        return;
    gizmo.mTM = GetPartTransform(xml, mSelected, mAeroplane->GetAeroplaneSettings().mSizeScale) *
        mAeroplane->GetTransform();
    gizmo.mStartTM = gizmo.mTM;
    gizmo.mFrame = mAeroplane->GetTransform();
}

//======================================================================================================================
void EditorApp::ApplyGizmo(const GizmoTarget& gizmo)
{
    if (gizmo.mStarted && !mDragging)
    {
        mDocument.BeginEdit();
        mDragging = true;
        // Scaling is from the size when the drag started
        if (gizmo.mCanScale && mSelected >= 0)
        {
            const XmlText& xml = mDocument.GetAeroplane();
            const ElementHelp* help = mHelp.GetElement(xml.GetElement(mSelected).mName);
            const char* names[3] = {"extentsX", "extentsY", "extentsZ"};
            float extents[3];
            for (int i = 0 ; i != 3 ; ++i)
            {
                const SettingHelp* setting = help ? help->GetSetting(names[i]) : nullptr;
                float defaultValue = setting ? (float) atof(setting->mDefault.c_str()) : 0.0f;
                extents[i] = GetEffectiveFloat(xml, mSelected, names[i], defaultValue);
            }
            mScaleStartExtents = Vector3(extents[0], extents[1], extents[2]);
        }
    }
    if (gizmo.mScaled && mDragging && mSelected >= 0)
    {
        XmlText& xml = mDocument.GetAeroplane();
        bool changed = SetEffectiveFloat(xml, mSelected, "extentsX", mScaleStartExtents.x * gizmo.mScale.x);
        changed = SetEffectiveFloat(xml, mSelected, "extentsY", mScaleStartExtents.y * gizmo.mScale.y) || changed;
        changed = SetEffectiveFloat(xml, mSelected, "extentsZ", mScaleStartExtents.z * gizmo.mScale.z) || changed;
        if (changed)
            mDocument.MarkChanged();
    }
    if (gizmo.mChanged && mDragging && mSelected >= 0 && mAeroplane)
    {
        XmlText& xml = mDocument.GetAeroplane();
        bool changed = false;
        float scale = mAeroplane->GetAeroplaneSettings().mSizeScale;

        // Back into the aeroplane's axes
        btTransform aeroplane = TransformToBulletTransform(mAeroplane->GetTransform());
        btTransform local = aeroplane.inverse() * TransformToBulletTransform(gizmo.mTM);
        btTransform startLocal = aeroplane.inverse() * TransformToBulletTransform(gizmo.mStartTM);

        if ((local.getOrigin() - startLocal.getOrigin()).length2() > 1e-12f)
        {
            Vector3 position = BulletVector3ToVector3(local.getOrigin()) / scale;
            changed = SetEffectiveFloat(xml, mSelected, "positionX", position.x) || changed;
            changed = SetEffectiveFloat(xml, mSelected, "positionY", position.y) || changed;
            changed = SetEffectiveFloat(xml, mSelected, "positionZ", position.z) || changed;
        }

        btQuaternion q1, q0;
        local.getBasis().getRotation(q1);
        startLocal.getBasis().getRotation(q0);
        if (gizmo.mCanRotate && fabsf(q1.dot(q0)) < 1.0f - 1e-9f)
        {
            // Keep the roll, pitch and yaw, and put the change into the angle-axis rotation, which comes first
            Transform orientation = BulletTransformToTransform(local);
            changed = SetPartOrientation(xml, mSelected, orientation) || changed;
        }
        if (changed)
            mDocument.MarkChanged();
    }
    if (gizmo.mEnded && mDragging)
    {
        mDocument.EndEdit();
        mDragging = false;
    }
}

//======================================================================================================================
void EditorApp::UpdateAeroplane()
{
    if (mBuiltChangeCount == mDocument.GetChangeCount())
        return;
    mBuiltChangeCount = mDocument.GetChangeCount();

    if (!mDocument.IsOpen())
    {
        if (mAeroplane)
        {
            mAeroplane->Terminate();
            mAeroplane.reset();
        }
        mBuildProblem.clear();
        return;
    }

    bool firstBuild = !mAeroplane;
    if (!BuildAeroplane(mDocument.GetAeroplane().GetText(), mBuildProblem))
        return;
    if (firstBuild)
        mView.Focus(mAeroplane->GetTransform().GetTrans(), mAeroplane->GetPhysics()->getAABBRadius() * 2.0f, true);
}

//======================================================================================================================
Aeroplane* EditorApp::BuildAeroplane(const std::string& text, std::string& problem)
{
    // Check that PicaSim will be able to read it, as it would otherwise fall back to the default aeroplane
    TiXmlDocument aeroplaneDoc;
    if (!ParseLikeFile(text, aeroplaneDoc))
    {
        problem = std::string("PicaSim can't read the aeroplane file: ") + aeroplaneDoc.ErrorDesc();
        return nullptr;
    }

    AeroplaneSettings as;
    if (mDocument.HasSettings())
    {
        TiXmlDocument settingsDoc;
        if (ParseLikeFile(mDocument.GetSettings().GetText(), settingsDoc))
            as.ReadFromDoc(settingsDoc, true);
    }
    as.mName = mDocument.GetAeroplaneName();
    if (mView.GetChosenModel() >= 0)
        as.mColourScheme = mView.GetChosenModel();

    if (mAeroplane)
        mAeroplane->Terminate();
    else
        mAeroplane = std::make_unique<Aeroplane>(mController);

    SilentLoadingScreen loadingScreen;
    Vector3 position = GetHoldPosition();
    mAeroplane->Init(as, &position, &loadingScreen, &text);
    HoldAeroplane();
    problem.clear();
    return mAeroplane.get();
}

//======================================================================================================================
int EditorApp::Run(const std::string& fileToOpen)
{
    InitImGui();

    // The scenery and lighting chosen last time, before the aeroplane is put over it, and the views that go with
    // how it was turned
    mViewHeading = mAeroplaneAttitude.z;
    mView.SetHeading(mViewHeading);
    if (!mSceneryFile.empty() || !mLightingFile.empty())
        ShowScenery(mSceneryFile, mLightingFile);

    if (!mHelp.Load())
        ShowMessage("Couldn't find docs/AeroplaneXML.md, so there won't be any descriptions of the settings.");

    if (!fileToOpen.empty())
        OpenFile(fileToOpen);
    else
        mShowOpenWindow = true;
    for (const auto& control : mTestControls)
    {
        if (control.first >= 0 && control.first < Controller::MAX_CHANNELS)
            mController.SetControl((Controller::Channel) control.first, control.second);
    }

    if (!mTestSelectName.empty())
    {
        const XmlText& xml = mDocument.GetAeroplane();
        for (int i = 0 ; i != xml.GetNumElements() && mSelected < 0 ; ++i)
        {
            const std::string* name = xml.GetElement(i).GetAttribute("name");
            if ((name && *name == mTestSelectName) || xml.GetElement(i).mName == mTestSelectName)
                mSelected = i;
        }
    }

    while (!mQuit)
    {
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            ImGui_ImplSDL2_ProcessEvent(&event);
            if (event.type == SDL_QUIT)
                RequestAction(PENDING_QUIT);
        }
        Frame();
    }

    ShutdownImGui();
    return 0;
}

//======================================================================================================================
void EditorApp::InitImGui()
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    // Keep the layout in the user directory, not the data directory
    mIniPath = FileSystem::GetPrefPath() + "AeroEditor.ini";
    io.IniFilename = mIniPath.c_str();

    Window& window = Window::GetInstance();
    ImGui_ImplSDL2_InitForOpenGL(window.GetSDLWindow(), window.GetGLContext());
#if defined(PICASIM_MACOS)
    ImGui_ImplOpenGL3_Init("#version 120");
#else
    ImGui_ImplOpenGL3_Init("#version 130");
#endif

    ImGuiSettingsHandler handler;
    handler.TypeName = "AeroEditor";
    handler.TypeHash = ImHashStr("AeroEditor");
    handler.ReadOpenFn = SettingsReadOpen;
    handler.ReadLineFn = SettingsReadLine;
    handler.WriteAllFn = SettingsWriteAll;
    handler.UserData = this;
    ImGui::AddSettingsHandler(&handler);

    // Read the settings now rather than on the first frame, so the theme is right from the start
    ImGui::LoadIniSettingsFromDisk(io.IniFilename);
    for (int i = 0 ; i != NUM_THEMES && !mTestTheme.empty() ; ++i)
    {
        // The first word of the name, ignoring case, such as "dark" or "imgui"
        std::string name = GetThemeName((EditorTheme) i);
        name = name.substr(0, name.find(' '));
        bool same = name.size() == mTestTheme.size();
        for (size_t c = 0 ; same && c != name.size() ; ++c)
            same = tolower((unsigned char) name[c]) == tolower((unsigned char) mTestTheme[c]);
        if (same)
            mTheme = (EditorTheme) i;
    }

    float dpi = 96.0f;
    SDL_GetDisplayDPI(0, &dpi, nullptr, nullptr);
    mUiScale = std::min(std::max(dpi / 96.0f, 1.0f), 3.0f);
    LoadFonts(mUiScale);
    ApplyTheme(mTheme, mUiScale);
}

//======================================================================================================================
void* EditorApp::SettingsReadOpen(ImGuiContext*, ImGuiSettingsHandler* handler, const char*)
{
    return handler->UserData;
}

//======================================================================================================================
void EditorApp::SettingsReadLine(ImGuiContext*, ImGuiSettingsHandler*, void* entry, const char* line)
{
    EditorApp* app = (EditorApp*) entry;
    int value;
    if (sscanf(line, "AllowSavingSuppliedAeroplanes=%d", &value) == 1)
        app->mAllowSavingSuppliedAeroplanes = value != 0;
    else if (strncmp(line, "Recent=", 7) == 0 && line[7])
        app->mRecentFiles.push_back(line + 7);
    else if (sscanf(line, "Theme=%d", &value) == 1)
        app->mTheme = (EditorTheme) std::min(std::max(value, 0), (int) NUM_THEMES - 1);
    else if (strncmp(line, "Scenery=", 8) == 0)
        app->mSceneryFile = line + 8;
    else if (strncmp(line, "Lighting=", 9) == 0)
        app->mLightingFile = line + 9;
    else if (sscanf(line, "AeroplaneHeight=%f", &app->mAeroplaneHeight) == 1)
    {
    }
    else if (sscanf(line, "AeroplaneAttitude=%f,%f,%f", &app->mAeroplaneAttitude.x, &app->mAeroplaneAttitude.y,
        &app->mAeroplaneAttitude.z) == 3)
    {
    }
    else if (!app->mView.ReadSetting(line) && !app->mAnalysis.ReadSetting(line) && !app->mGlide.ReadSetting(line))
        app->mKeys.ReadSetting(line);
}

//======================================================================================================================
void EditorApp::SettingsWriteAll(ImGuiContext*, ImGuiSettingsHandler* handler, ImGuiTextBuffer* buffer)
{
    EditorApp* app = (EditorApp*) handler->UserData;
    buffer->appendf("[%s][Options]\n", handler->TypeName);
    buffer->appendf("AllowSavingSuppliedAeroplanes=%d\n", app->mAllowSavingSuppliedAeroplanes ? 1 : 0);
    buffer->appendf("Theme=%d\n", (int) app->mTheme);
    buffer->appendf("Scenery=%s\n", app->mSceneryFile.c_str());
    buffer->appendf("Lighting=%s\n", app->mLightingFile.c_str());
    buffer->appendf("AeroplaneHeight=%g\n", app->mAeroplaneHeight);
    buffer->appendf("AeroplaneAttitude=%g,%g,%g\n", app->mAeroplaneAttitude.x, app->mAeroplaneAttitude.y,
        app->mAeroplaneAttitude.z);
    for (const std::string& path : app->mRecentFiles)
        buffer->appendf("Recent=%s\n", path.c_str());
    app->mView.WriteSettings(*buffer);
    app->mAnalysis.WriteSettings(*buffer);
    app->mGlide.WriteSettings(*buffer);
    app->mKeys.WriteSettings(*buffer);
    buffer->append("\n");
}

//======================================================================================================================
void EditorApp::ShutdownImGui()
{
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();
}

//======================================================================================================================
void EditorApp::Frame()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    ImGui::NewFrame();
    ImGuizmo::BeginFrame();

    // The selection can go out of range after undo, or edits elsewhere
    if (mSelected >= mDocument.GetAeroplane().GetNumElements())
        mSelected = -1;

    HandleShortcuts();
    CheckChangedOnDisk();
    DrawMenuBar();

    ImGuiID dockspaceID = ImGui::DockSpaceOverViewport();
    if (!mLayoutDone || mResetLayout)
    {
        SetUpDefaultLayout(dockspaceID, mResetLayout);
        mLayoutDone = true;
        mResetLayout = false;
    }

    UpdateAeroplane();
    if (mAeroplane)
    {
        // Run the aeroplane's updates, so the graphics follow the physics and the controls, then hold it still
        const float deltaTime = 1.0f / 60.0f;
        mHost.Update(deltaTime);
        RenderManager::GetInstance().Update(deltaTime, deltaTime);
        HoldAeroplane();
    }

    mHelpSetting = nullptr;
    DrawOutline();
    DrawDetails();
    mView.SetThumbnailFrame(mShowThumbnailWindow && mDocument.IsOpen());
    DrawView();
    DrawSummary();
    DrawControls();
    DrawAnalysis();
    DrawTrim();
    DrawGlide();
    DrawProblems();
    DrawHelp();
    DrawOpenWindow();
    DrawSaveAsPopup();
    DrawThumbnailWindow();
    DrawUnsavedPopup();
    DrawChangedOnDiskPopup();
    DrawMessagePopup();
    mKeys.DrawWindow(&mShowKeyBindings);
    UpdateWindowTitle();

    if (mTestSetView && mFrameCount == 5)
        mView.SetViewAngles(mTestYaw, mTestPitch);
    if (!mTestFocusWindow.empty() && mFrameCount == 5)
        ImGui::SetWindowFocus(mTestFocusWindow.c_str());

    ImGui::Render();
    int width, height;
    SDL_GL_GetDrawableSize(Window::GetInstance().GetSDLWindow(), &width, &height);
    glViewport(0, 0, width, height);
    glClearColor(0.1f, 0.1f, 0.12f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    if (!mTestScreenshotFile.empty() && ++mFrameCount == 150)
    {
        std::vector<unsigned char> pixels(width * height * 4);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        stbi_flip_vertically_on_write(1);
        stbi_write_png(mTestScreenshotFile.c_str(), width, height, 4, pixels.data(), width * 4);
        mQuit = true;
    }

    Window::GetInstance().SwapBuffers();
}

//======================================================================================================================
void EditorApp::SetTestOptions(const std::string& selectName, const std::string& focusWindow,
                               const std::string& screenshotFile)
{
    mTestSelectName = selectName;
    mTestFocusWindow = focusWindow;
    mTestScreenshotFile = screenshotFile;
}

//======================================================================================================================
void EditorApp::SetUpDefaultLayout(unsigned dockspaceID, bool force)
{
    // Only when there's no saved layout, unless asked. A saved layout may be from before some of the panels
    // existed, so give those a place.
    ImGuiDockNode* node = ImGui::DockBuilderGetNode(dockspaceID);
    if (!force && node && node->IsSplitNode())
    {
        DockNewWindows();
        return;
    }

    // Three columns:
    //   left:   the outline, with the problems below
    //   centre: the 3D view, with the analysis below
    //   right:  summary, controls and details as tabs (details in front), with the help below
    ImGui::DockBuilderRemoveNode(dockspaceID);
    ImGui::DockBuilderAddNode(dockspaceID, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockspaceID, ImGui::GetMainViewport()->WorkSize);
    ImGuiID left, rest, right, centre;
    ImGui::DockBuilderSplitNode(dockspaceID, ImGuiDir_Left, 0.18f, &left, &rest);
    ImGui::DockBuilderSplitNode(rest, ImGuiDir_Right, 0.25f, &right, &centre);
    ImGuiID leftTop, leftBottom, centreTop, centreBottom, rightTop, rightBottom;
    ImGui::DockBuilderSplitNode(left, ImGuiDir_Down, 0.28f, &leftBottom, &leftTop);
    ImGui::DockBuilderSplitNode(centre, ImGuiDir_Down, 0.42f, &centreBottom, &centreTop);
    ImGui::DockBuilderSplitNode(right, ImGuiDir_Down, 0.46f, &rightBottom, &rightTop);
    ImGui::DockBuilderDockWindow(OUTLINE_WINDOW, leftTop);
    ImGui::DockBuilderDockWindow(PROBLEMS_WINDOW, leftBottom);
    ImGui::DockBuilderDockWindow(VIEW_WINDOW, centreTop);
    ImGui::DockBuilderDockWindow(TRIM_WINDOW, centreBottom);
    ImGui::DockBuilderDockWindow(GLIDE_WINDOW, centreBottom);
    ImGui::DockBuilderDockWindow(ANALYSIS_WINDOW, centreBottom);
    ImGui::DockBuilderDockWindow(SUMMARY_WINDOW, rightTop);
    ImGui::DockBuilderDockWindow(CONTROLS_WINDOW, rightTop);
    ImGui::DockBuilderDockWindow(DETAILS_WINDOW, rightTop);
    ImGui::DockBuilderDockWindow(HELP_WINDOW, rightBottom);
    // The tabs go in this order, rather than the order the panels are drawn in, with the details in front
    const char* tabOrder[] = {SUMMARY_WINDOW, CONTROLS_WINDOW, DETAILS_WINDOW};
    for (int i = 0 ; i != 3 ; ++i)
    {
        if (ImGuiWindow* window = ImGui::FindWindowByName(tabOrder[i]))
            window->DockOrder = (short) i;
        if (ImGuiWindowSettings* settings = ImGui::FindWindowSettingsByID(ImHashStr(tabOrder[i])))
            settings->DockOrder = (short) i;
    }
    ImGui::DockBuilderFinish(dockspaceID);
    mFocusDetailsTab = 3;
}

//======================================================================================================================
void EditorApp::DockNewWindows()
{
    // Each panel and the one it goes with in the default layout, in order of preference
    struct Place
    {
        const char* mWindow;
        const char* mBeside[3];
    };
    static const Place places[] = {
        {OUTLINE_WINDOW,  {PROBLEMS_WINDOW, nullptr, nullptr}},
        {PROBLEMS_WINDOW, {OUTLINE_WINDOW, HELP_WINDOW, nullptr}},
        {VIEW_WINDOW,     {ANALYSIS_WINDOW, nullptr, nullptr}},
        {ANALYSIS_WINDOW, {TRIM_WINDOW, VIEW_WINDOW, nullptr}},
        {TRIM_WINDOW,     {ANALYSIS_WINDOW, VIEW_WINDOW, nullptr}},
        {GLIDE_WINDOW,    {ANALYSIS_WINDOW, TRIM_WINDOW, VIEW_WINDOW}},
        {SUMMARY_WINDOW,  {DETAILS_WINDOW, CONTROLS_WINDOW, HELP_WINDOW}},
        {CONTROLS_WINDOW, {DETAILS_WINDOW, SUMMARY_WINDOW, HELP_WINDOW}},
        {DETAILS_WINDOW,  {SUMMARY_WINDOW, CONTROLS_WINDOW, HELP_WINDOW}},
        {HELP_WINDOW,     {DETAILS_WINDOW, SUMMARY_WINDOW, CONTROLS_WINDOW}},
    };
    // The Problems window's title changes, but its identity comes from what follows ###
    auto getSettings = [](const char* name) -> ImGuiWindowSettings*
    {
        std::string id = std::string("###") + name;
        ImGuiWindowSettings* settings = ImGui::FindWindowSettingsByID(ImHashStr(id.c_str()));
        return settings ? settings : ImGui::FindWindowSettingsByID(ImHashStr(name));
    };
    for (const Place& place : places)
    {
        if (getSettings(place.mWindow))
            continue;
        for (const char* beside : place.mBeside)
        {
            ImGuiWindowSettings* settings = beside ? getSettings(beside) : nullptr;
            if (settings && settings->DockId != 0 && ImGui::DockBuilderGetNode(settings->DockId))
            {
                ImGui::DockBuilderDockWindow(place.mWindow, settings->DockId);
                break;
            }
        }
    }
}

//======================================================================================================================
void EditorApp::SetDefaultWindowSize()
{
    // For a panel that ends up floating with no saved size, rather than ImGui's small default
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.2f,
        viewport->WorkPos.y + viewport->WorkSize.y * 0.1f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x * 0.5f, viewport->WorkSize.y * 0.7f), ImGuiCond_FirstUseEver);
}

//======================================================================================================================
void EditorApp::HandleShortcuts()
{
    // Not while a dialog is waiting for an answer
    if (ImGui::GetTopMostPopupModal())
        return;
    if (mKeys.Pressed(KeyBindings::OPEN))
        RequestAction(PENDING_OPEN);
    if (mDocument.IsOpen() && mKeys.Pressed(KeyBindings::SAVE))
        SaveOrAskForName();
    // (Pressed ignores keys while typing, so text boxes keep their own undo)
    if (mKeys.Pressed(KeyBindings::UNDO))
        mDocument.Undo();
    if (mKeys.Pressed(KeyBindings::REDO) || (!ImGui::GetIO().WantTextInput &&
        ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z)))
        mDocument.Redo();
    if (mSelected >= 0 && !mDragging)
    {
        const XmlText& xml = mDocument.GetAeroplane();
        bool canChange = mSelected < xml.GetNumElements() && xml.GetElement(mSelected).mParent >= 0;
        if (canChange && mKeys.Pressed(KeyBindings::DUPLICATE))
            DuplicateElement(mSelected);
        else if (canChange && mKeys.Pressed(KeyBindings::DELETE_ELEMENT))
            DeleteElement(mSelected);
    }
}

//======================================================================================================================
void EditorApp::DuplicateElement(int element)
{
    XmlText& xml = mDocument.GetAeroplane();
    std::string elementName = xml.GetElement(element).mName;
    mDocument.BeginEdit();
    int copy = xml.DuplicateElement(element);
    if (copy >= 0)
    {
        const std::string* name = xml.GetElement(copy).GetAttribute("name");
        if (name && !name->empty())
            xml.SetAttribute(copy, "name", MakeUniqueName(elementName, *name));
        mSelected = copy;
    }
    mDocument.EndEdit();
}

//======================================================================================================================
void EditorApp::AddNewPart(int parent, int after, const std::string& type)
{
    XmlText& xml = mDocument.GetAeroplane();
    std::string name;
    const ElementHelp* help = mHelp.GetElement(type);
    if (help && help->GetSetting("name"))
        name = MakeUniqueName(type, type);
    XmlText::AttributeValues attributes = GetNewPartAttributes(xml, type, name);
    mDocument.BeginEdit();
    int added = after >= 0 ? xml.InsertElementAfter(after, type, attributes) : xml.AddElement(parent, type, attributes);
    mDocument.EndEdit();
    if (added >= 0)
        mSelected = added;
}

//======================================================================================================================
void EditorApp::AddCopy(int source, bool mirror)
{
    XmlText& xml = mDocument.GetAeroplane();
    std::string type = xml.GetElement(source).mName;
    std::string sourceName = *xml.GetElement(source).GetAttribute("name");
    std::string name = mirror ? GetMirroredName(sourceName) : "";
    if (name.empty())
        name = sourceName + (mirror ? "Mirror" : "Copy");
    XmlText::AttributeValues attributes;
    attributes.push_back(std::make_pair(std::string("name"), MakeUniqueName(type, name)));
    attributes.push_back(std::make_pair(std::string("copy"), sourceName));
    if (mirror)
        attributes.push_back(std::make_pair(std::string("mirror"), std::string("1")));
    mDocument.BeginEdit();
    int added = xml.InsertElementAfter(source, type, attributes);
    mDocument.EndEdit();
    if (added >= 0)
        mSelected = added;
}

//======================================================================================================================
void EditorApp::DeleteElement(int element)
{
    mDocument.BeginEdit();
    mDocument.GetAeroplane().RemoveElement(element);
    mDocument.EndEdit();
    mSelected = -1;
}

//======================================================================================================================
void EditorApp::DrawMenuBar()
{
    if (!ImGui::BeginMainMenuBar())
        return;

    if (ImGui::BeginMenu("File"))
    {
        if (ImGui::MenuItem(ICON_FOLDER_OPEN "  Open...", "Ctrl+O"))
            RequestAction(PENDING_OPEN);
        if (ImGui::BeginMenu("Open Recent", !mRecentFiles.empty()))
        {
            // Shown by title where the aeroplane is known, with the file in the tooltip
            if (mAeroplanes.empty())
                RefreshAeroplaneList();
            std::string chosen;
            for (const std::string& path : mRecentFiles)
            {
                std::string label = path;
                for (const AeroplaneEntry& entry : mAeroplanes)
                {
                    if (entry.mPath == path)
                        label = entry.mTitle + (entry.mUser ? "  (user)" : "");
                }
                if (ImGui::MenuItem((label + "##" + path).c_str()))
                    chosen = path;
                if (ImGui::BeginItemTooltip())
                {
                    ImGui::TextUnformatted(AeroDocument::GetFullPath(path).c_str());
                    ImGui::EndTooltip();
                }
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Clear the List"))
            {
                mRecentFiles.clear();
                ImGui::MarkIniSettingsDirty();
            }
            ImGui::EndMenu();
            if (!chosen.empty())
                RequestAction(PENDING_OPEN, chosen);
        }
        ImGui::Separator();
        if (ImGui::MenuItem(ICON_SAVE "  Save", "Ctrl+S", false, mDocument.IsOpen()))
            SaveOrAskForName();
        if (ImGui::MenuItem("Save As...", nullptr, false, mDocument.IsOpen()))
            OpenSaveAs();
        ImGui::SetItemTooltip("Saves a copy as a new user or supplied aeroplane, and carries on editing the copy");
        if (ImGui::MenuItem("Make Thumbnail...", nullptr, false, mDocument.IsOpen()))
            OpenThumbnailWindow();
        ImGui::SetItemTooltip("Saves a picture from the 3D view to show when choosing the aeroplane in PicaSim");
        ImGui::Separator();
        if (ImGui::MenuItem("Close", nullptr, false, mDocument.IsOpen()))
            RequestAction(PENDING_CLOSE);
        ImGui::Separator();
        if (ImGui::MenuItem("Exit"))
            RequestAction(PENDING_QUIT);
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Edit"))
    {
        if (ImGui::MenuItem(ICON_UNDO "  Undo", "Ctrl+Z", false, mDocument.CanUndo()))
            mDocument.Undo();
        if (ImGui::MenuItem(ICON_REDO "  Redo", "Ctrl+Y", false, mDocument.CanRedo()))
            mDocument.Redo();
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("View"))
    {
        ImGui::MenuItem(OUTLINE_WINDOW, nullptr, &mShowOutline);
        ImGui::MenuItem(DETAILS_WINDOW, nullptr, &mShowDetails);
        ImGui::MenuItem(VIEW_WINDOW, nullptr, &mShowView);
        ImGui::MenuItem(SUMMARY_WINDOW, nullptr, &mShowSummary);
        ImGui::MenuItem(CONTROLS_WINDOW, nullptr, &mShowControls);
        ImGui::MenuItem(ANALYSIS_WINDOW, nullptr, &mShowAnalysis);
        ImGui::MenuItem(TRIM_WINDOW, nullptr, &mShowTrim);
        ImGui::MenuItem(GLIDE_WINDOW, nullptr, &mShowGlide);
        ImGui::MenuItem(HELP_WINDOW, nullptr, &mShowHelp);
        ImGui::MenuItem(PROBLEMS_WINDOW, nullptr, &mShowProblems);
        ImGui::Separator();
        if (ImGui::MenuItem("Reset to the Default Layout"))
        {
            mResetLayout = true;
            mShowOutline = mShowDetails = mShowView = mShowSummary = mShowControls = mShowAnalysis = mShowTrim = mShowGlide = mShowHelp = mShowProblems = true;
        }
        ImGui::SetItemTooltip("Shows every panel and puts each back in its usual place");
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Options"))
    {
        ImGui::MenuItem("Allow saving supplied aeroplanes", nullptr, &mAllowSavingSuppliedAeroplanes);
        ImGui::SetItemTooltip("Normally, saving a supplied aeroplane saves a copy as a user aeroplane instead.");
        ImGui::MenuItem("Keyboard and Mouse...", nullptr, &mShowKeyBindings);
        bool smooth = mView.GetSmoothEdges();
        if (ImGui::MenuItem("Smooth edges in the 3D view", nullptr, &smooth))
        {
            mView.SetSmoothEdges(smooth);
            ImGui::MarkIniSettingsDirty();
        }
        ImGui::SetItemTooltip("Draws the 3D view at twice the size and shrinks it, which smooths jagged edges. Turn it "
            "off if the view is slow.");
        if (ImGui::BeginMenu("Theme"))
        {
            for (int i = 0 ; i != NUM_THEMES ; ++i)
            {
                if (ImGui::MenuItem(GetThemeName((EditorTheme) i), nullptr, mTheme == i))
                {
                    mTheme = (EditorTheme) i;
                    ApplyTheme(mTheme, mUiScale);
                    ImGui::MarkIniSettingsDirty();
                }
            }
            ImGui::EndMenu();
        }
        ImGui::Separator();
        DrawSceneryMenus();
        ImGui::Separator();
        if (ImGui::MenuItem("Reset All to Defaults"))
        {
            if (!mSceneryFile.empty() || !mLightingFile.empty())
                ShowScenery("", "");
            const Vector3 oldPosition = GetHoldPosition();
            mAeroplaneHeight = -1.0f;
            mAeroplaneAttitude = Vector3(0, 0, 0);
            MoveToHoldPosition(oldPosition);
            mAllowSavingSuppliedAeroplanes = false;
            mView.ResetSettings();
            mKeys.ResetToDefaults();
            mAnalysis.ResetOptions();
            mGlide.ResetOptions();
            mTheme = THEME_LIGHT;
            ApplyTheme(mTheme, mUiScale);
        }
        ImGui::SetItemTooltip("Puts all the options, keys and mouse settings back as they were. The window layout is "
            "reset from the View menu.");
        ImGui::EndMenu();
    }

    if (mDocument.IsOpen())
    {
        ImGui::Separator();
        ImGui::TextDisabled("%s%s", AeroDocument::GetFullPath(mDocument.GetAeroplanePath()).c_str(),
            mDocument.IsModified() ? " (changed)" : "");
        if (ImGui::BeginItemTooltip())
        {
            ImGui::Text("Aeroplane: %s", AeroDocument::GetFullPath(mDocument.GetAeroplanePath()).c_str());
            if (mDocument.HasSettings())
                ImGui::Text("Settings: %s", AeroDocument::GetFullPath(mDocument.GetSettingsPath()).c_str());
            ImGui::EndTooltip();
        }
    }
    ImGui::EndMainMenuBar();
}

//======================================================================================================================
const char* EditorApp::GetIcon(int element) const
{
    const XmlText::Element& e = mDocument.GetAeroplane().GetElement(element);
    const std::string& kind = e.mName;
    if (kind == "Wing")
        return ICON_PART_WING;
    if (kind == "Fuselage")
        return ICON_PART_FUSELAGE;
    if (kind == "PropellerEngine")
        return ICON_PART_PROPELLER;
    if (kind == "JetEngine")
        return ICON_PART_JET;
    if (kind == "Wheel")
        return ICON_PART_WHEEL;
    if (kind == "Shape")
        return ICON_PART_SHAPE;
    if (kind == "CrashShape")
        return ICON_PART_CRASH_SHAPE;
    if (kind == "Gyro")
        return ICON_PART_GYRO;
    if (kind == "Accelerometer")
        return ICON_PART_ACCELEROMETER;
    if (kind == "Model")
        return ICON_MODEL;
    if (kind == "ControlSurface")
        return ICON_PART_CONTROL_SURFACE;
    if (kind == "AirFlow")
        return ICON_SOUND;
    if (kind == "Dynamics")
        return ICON_SETTINGS;
    return ICON_FOLDER;
}

//======================================================================================================================
std::string EditorApp::GetLabel(int element) const
{
    const XmlText::Element& e = mDocument.GetAeroplane().GetElement(element);
    std::string label = e.mName;
    const std::string* name = e.GetAttribute("name");
    if (name && !name->empty())
        label += "  " + *name;
    // Say which parts are copies, as they can't be copied themselves and take their settings from elsewhere
    const std::string* copy = e.GetAttribute("copy");
    const std::string* mirror = e.GetAttribute("mirror");
    bool mirrored = e.mName == "Wing" && mirror && (*mirror == "1" || *mirror == "true");
    if (copy && !copy->empty())
        label += (mirrored ? "  (mirror of " : "  (copy of ") + *copy + ")";
    else if (mirrored)
        label += "  (mirrored)";
    return label;
}

//======================================================================================================================
void EditorApp::DrawOutline()
{
    if (!mShowOutline)
        return;
    SetDefaultWindowSize();
    if (ImGui::Begin(OUTLINE_WINDOW, &mShowOutline, ImGuiWindowFlags_HorizontalScrollbar))
    {
        if (!mDocument.IsOpen())
        {
            ImGui::TextDisabled("Nothing open");
        }
        else
        {
            for (int root : mDocument.GetAeroplane().GetRoots())
                DrawOutlineNode(root);
        }
    }
    ImGui::End();
}

//======================================================================================================================
void EditorApp::DrawOutlineNode(int element)
{
    const XmlText::Element& e = mDocument.GetAeroplane().GetElement(element);
    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick |
        ImGuiTreeNodeFlags_SpanAvailWidth;
    if (e.mChildren.empty())
        flags |= ImGuiTreeNodeFlags_Leaf;
    if (element == mSelected)
        flags |= ImGuiTreeNodeFlags_Selected;
    if (e.mDepth < 2)
        flags |= ImGuiTreeNodeFlags_DefaultOpen;

    // The ID is the element's position among its siblings, so the tree stays open across edits
    ImGui::PushID(element);
    bool open = ImGui::TreeNodeEx("##node", flags, "%s  %s", GetIcon(element), GetLabel(element).c_str());
    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
        mSelected = element;
    if (ImGui::BeginPopupContextItem())
    {
        mSelected = element;
        DrawElementMenu(element);
        ImGui::EndPopup();
    }
    if (open)
    {
        // Copy the children, as the menu may change the document
        std::vector<int> children = e.mChildren;
        for (int child : children)
        {
            if (child < mDocument.GetAeroplane().GetNumElements())
                DrawOutlineNode(child);
        }
        ImGui::TreePop();
    }
    ImGui::PopID();
}

//======================================================================================================================
void EditorApp::DrawElementMenu(int element)
{
    XmlText& xml = mDocument.GetAeroplane();
    // (Copied, as adding a part changes the document's elements)
    const std::string elementName = xml.GetElement(element).mName;
    const int parent = xml.GetElement(element).mParent;
    const std::string* sourceName = xml.GetElement(element).GetAttribute("name");
    const bool hasName = sourceName && !sourceName->empty();
    const bool isCopy = xml.GetElement(element).GetAttribute("copy") != nullptr;

    // A section (such as Aerodynamics) gets new parts inside it, and a part gets a new part of its own kind after it
    std::vector<std::string> childTypes = GetChildTypes(elementName);
    if (!childTypes.empty())
    {
        if (ImGui::BeginMenu("Add new"))
        {
            for (const std::string& type : childTypes)
            {
                if (ImGui::MenuItem(type.c_str()))
                    AddNewPart(element, -1, type);
            }
            ImGui::EndMenu();
        }
    }
    else if (parent >= 0)
    {
        std::vector<std::string> siblingTypes = GetChildTypes(xml.GetElement(parent).mName);
        if (std::find(siblingTypes.begin(), siblingTypes.end(), elementName) != siblingTypes.end())
        {
            if (ImGui::MenuItem(("Add new " + elementName).c_str()))
                AddNewPart(-1, element, elementName);
            ImGui::SetItemTooltip("Adds a new %s after this one, with the usual settings filled in.",
                elementName.c_str());
        }
    }

    // Copies and mirrors take everything they don't give themselves from this part, so they start with just a name
    if (CanCopy(elementName))
    {
        // PicaSim only follows copy one step, so a copy of a copy wouldn't get this part's own settings
        const char* why = !hasName ? "This needs a name before it can be copied." :
            isCopy ? "This is itself a copy, and copies only go one step. Copy the part it copies, or use Duplicate." :
            nullptr;
        if (ImGui::MenuItem("Add copy", nullptr, false, hasName && !isCopy))
            AddCopy(element, false);
        ImGui::SetItemTooltip("%s", why ? why : "Adds a part that takes all its settings from this one, apart from any "
            "you give it yourself. Changing this part changes the copy too.");
        if (CanMirror(elementName))
        {
            if (ImGui::MenuItem("Add mirror", nullptr, false, hasName && !isCopy))
                AddCopy(element, true);
            ImGui::SetItemTooltip("%s", why ? why : "Adds a mirror image of this part, on the other side, that takes "
                "all its settings from this one. Changing this part changes the mirror too.");
        }
    }
    if (ImGui::MenuItem("Duplicate", mKeys.GetKeysText(KeyBindings::DUPLICATE), false, parent >= 0))
        DuplicateElement(element);
    ImGui::SetItemTooltip("Adds a separate part with all the same settings written out.");
    if (ImGui::MenuItem("Delete", mKeys.GetKeysText(KeyBindings::DELETE_ELEMENT), false, parent >= 0))
        DeleteElement(element);
}

//======================================================================================================================
std::vector<std::string> EditorApp::GetChildTypes(const std::string& parentName) const
{
    // The reference's sections are named like "Physics / Aerodynamics / Wing", which says where each kind goes
    std::vector<std::string> types;
    static const char* elements[] = {"Wing", "Fuselage", "PropellerEngine", "JetEngine", "Wheel", "Shape",
        "CrashShape", "Gyro", "Accelerometer", "Model", "ControlSurface", "AirFlow"};
    for (const char* type : elements)
    {
        const ElementHelp* help = mHelp.GetElement(type);
        if (!help)
            continue;
        std::string path = help->mPath;
        size_t last = path.rfind('/');
        if (last == std::string::npos)
            continue;
        std::string parentPath = path.substr(0, last);
        size_t previous = parentPath.rfind('/');
        std::string parent = parentPath.substr(previous == std::string::npos ? 0 : previous + 1);
        while (!parent.empty() && parent.front() == ' ')
            parent.erase(parent.begin());
        while (!parent.empty() && parent.back() == ' ')
            parent.pop_back();
        if (parent == parentName)
            types.push_back(type);
    }
    return types;
}

//======================================================================================================================
std::string EditorApp::MakeUniqueName(const std::string& elementName, const std::string& base) const
{
    std::set<std::string> names;
    const XmlText& xml = mDocument.GetAeroplane();
    for (const XmlText::Element& e : xml.GetElements())
    {
        const std::string* name = e.GetAttribute("name");
        if (e.mName == elementName && name)
            names.insert(*name);
    }
    if (!names.count(base))
        return base;
    // Strip any number already on the end
    std::string stem = base;
    while (!stem.empty() && isdigit((unsigned char) stem.back()))
        stem.pop_back();
    for (int i = 2 ; ; ++i)
    {
        std::string candidate = stem + std::to_string(i);
        if (!names.count(candidate))
            return candidate;
    }
}

//======================================================================================================================
void EditorApp::DrawDetails()
{
    if (!mShowDetails)
        return;
    SetDefaultWindowSize();
    // The details are the tab in front in the default layout. Panels are only docked a frame or two after the
    // layout is built, so wait for that.
    if (mFocusDetailsTab > 0 && --mFocusDetailsTab == 0)
        ImGui::SetNextWindowFocus();
    if (!ImGui::Begin(DETAILS_WINDOW, &mShowDetails) || !mDocument.IsOpen())
    {
        if (!mDocument.IsOpen())
            ImGui::TextDisabled("Nothing open");
        ImGui::End();
        return;
    }
    if (mSelected < 0)
    {
        ImGui::TextDisabled("Select something in the outline");
        ImGui::End();
        return;
    }

    XmlText& xml = mDocument.GetAeroplane();
    const XmlText::Element element = xml.GetElement(mSelected);
    const ElementHelp* elementHelp = mHelp.GetElement(element.mName);

    PushBoldFont();
    ImGui::Text("%s  %s", GetIcon(mSelected), GetLabel(mSelected).c_str());
    PopBoldFont();
    if (elementHelp)
        ImGui::TextDisabled("%s", elementHelp->mPath.c_str());
    ImGui::Spacing();

    // The setting names and units get the room they need (within reason), and the values the rest
    const std::string* copyName = element.GetAttribute("copy");
    int copySource = -1;
    if (copyName && !copyName->empty())
    {
        for (int i = 0 ; i != xml.GetNumElements() && copySource < 0 ; ++i)
        {
            const std::string* name = xml.GetElement(i).GetAttribute("name");
            if (i != mSelected && xml.GetElement(i).mName == element.mName && name && *name == *copyName)
                copySource = i;
        }
    }
    const ImGuiStyle& style = ImGui::GetStyle();
    float nameWidth = ImGui::CalcTextSize("Setting").x;
    float unitsWidth = ImGui::CalcTextSize("Units").x;
    for (int e : {mSelected, copySource})
    {
        if (e < 0)
            continue;
        for (const XmlText::Attribute& attribute : xml.GetElement(e).mAttributes)
        {
            // The names line up across both tables, but only this element's own settings show their units
            nameWidth = std::max(nameWidth, ImGui::CalcTextSize(attribute.mName.c_str()).x);
            const SettingHelp* help = elementHelp ? elementHelp->GetSetting(attribute.mName) : nullptr;
            if (help && e == mSelected)
                unitsWidth = std::max(unitsWidth, ImGui::CalcTextSize(help->mUnits.c_str()).x);
        }
    }
    const float available = ImGui::GetContentRegionAvail().x;
    nameWidth = std::min(nameWidth + style.CellPadding.x * 2.0f, available * 0.4f);
    unitsWidth = std::min(unitsWidth + style.CellPadding.x * 2.0f, available * 0.2f);

    const ImGuiTableFlags tableFlags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV |
        ImGuiTableFlags_SizingFixedFit;
    if (ImGui::BeginTable("details", 4, tableFlags))
    {
        ImGui::TableSetupColumn("Setting", ImGuiTableColumnFlags_WidthFixed, nameWidth);
        ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Units", ImGuiTableColumnFlags_WidthFixed, unitsWidth);
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFrameHeight());
        ImGui::TableHeadersRow();

        std::string toRemove;
        for (size_t i = 0 ; i != element.mAttributes.size() ; ++i)
        {
            const XmlText::Attribute& attribute = element.mAttributes[i];
            const SettingHelp* help = elementHelp ? elementHelp->GetSetting(attribute.mName) : nullptr;
            ImGui::PushID((int) i);
            ImGui::TableNextRow();

            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            if (elementHelp && !help)
                ImGui::TextColored(UNKNOWN_COLOUR, "%s", attribute.mName.c_str());
            else if (help && help->mNotUsed)
                ImGui::TextColored(NOT_USED_COLOUR, "%s", attribute.mName.c_str());
            else
                ImGui::TextUnformatted(attribute.mName.c_str());
            if (ImGui::IsItemHovered())
            {
                mHelpSetting = help;
                mHelpAttribute = attribute.mName;
            }
            if (elementHelp && !help)
                ImGui::SetItemTooltip("This isn't in the reference, so PicaSim probably doesn't read it");
            else
                HelpTooltip(help);

            ImGui::TableNextColumn();
            char buffer[1024];
            strncpy(buffer, attribute.mValue.c_str(), sizeof(buffer) - 1);
            buffer[sizeof(buffer) - 1] = 0;
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::InputText("##value", buffer, sizeof(buffer));
            if (ImGui::IsItemHovered() || ImGui::IsItemActive())
            {
                mHelpSetting = help;
                mHelpAttribute = attribute.mName;
            }
            if (ImGui::IsItemDeactivatedAfterEdit())
            {
                mDocument.BeginEdit();
                xml.SetAttribute(mSelected, attribute.mName, buffer);
                mDocument.EndEdit();
            }

            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            if (help)
                ImGui::TextDisabled("%s", help->mUnits.c_str());

            ImGui::TableNextColumn();
            if (ImGui::SmallButton("x"))
                toRemove = attribute.mName;
            ImGui::SetItemTooltip("Remove this setting, so the default is used");
            ImGui::PopID();
        }
        ImGui::EndTable();

        if (!toRemove.empty())
        {
            mDocument.BeginEdit();
            xml.RemoveAttribute(mSelected, toRemove);
            mDocument.EndEdit();
        }
    }

    // Settings that come from the element this one copies
    const std::string* copy = element.GetAttribute("copy");
    int source = -1;
    if (copy && !copy->empty())
    {
        for (int i = 0 ; i != xml.GetNumElements() && source < 0 ; ++i)
        {
            const std::string* name = xml.GetElement(i).GetAttribute("name");
            if (i != mSelected && xml.GetElement(i).mName == element.mName && name && *name == *copy)
                source = i;
        }
    }
    if (source >= 0)
    {
        bool mirrored = element.mName == "Wing" && element.GetAttribute("mirror") &&
            (*element.GetAttribute("mirror") == "1" || *element.GetAttribute("mirror") == "true");
        ImGui::Spacing();
        Heading(("From " + *copy + (mirrored ? ", mirrored" : "")).c_str());
        const XmlText::Element sourceElement = xml.GetElement(source);
        if (ImGui::BeginTable("inheritedDetails", 3, tableFlags))
        {
            ImGui::TableSetupColumn("Setting", ImGuiTableColumnFlags_WidthFixed, nameWidth);
            ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
            std::string toOverride;
            for (size_t i = 0 ; i != sourceElement.mAttributes.size() ; ++i)
            {
                const XmlText::Attribute& attribute = sourceElement.mAttributes[i];
                if (attribute.mName == "name" || element.FindAttribute(attribute.mName) >= 0)
                    continue;
                const SettingHelp* help = elementHelp ? elementHelp->GetSetting(attribute.mName) : nullptr;
                ImGui::PushID((int) i);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::AlignTextToFramePadding();
                ImGui::TextColored(NOT_USED_COLOUR, "%s", attribute.mName.c_str());
                if (ImGui::IsItemHovered())
                {
                    mHelpSetting = help;
                    mHelpAttribute = attribute.mName;
                }
                HelpTooltip(help);

                // Show the value as this element uses it, which mirroring may flip
                bool flipped;
                GetValueSource(xml, mSelected, attribute.mName, flipped);
                std::string value = attribute.mValue;
                if (flipped)
                    value = FormatNumber(-(float) atof(value.c_str()));
                ImGui::TableNextColumn();
                char buffer[1024];
                strncpy(buffer, value.c_str(), sizeof(buffer) - 1);
                buffer[sizeof(buffer) - 1] = 0;
                ImGui::SetNextItemWidth(-FLT_MIN);
                ImGui::InputText("##value", buffer, sizeof(buffer));
                ImGui::SetItemTooltip("Changing this changes %s too", copy->c_str());
                if (ImGui::IsItemDeactivatedAfterEdit())
                {
                    mDocument.BeginEdit();
                    if (flipped)
                        SetEffectiveFloat(xml, mSelected, attribute.mName, (float) atof(buffer));
                    else
                        xml.SetAttribute(source, attribute.mName, buffer);
                    mDocument.EndEdit();
                }
                ImGui::TableNextColumn();
                if (ImGui::SmallButton("Override"))
                    toOverride = attribute.mName;
                ImGui::SetItemTooltip("Give this element its own value, so changing it doesn't change %s", copy->c_str());
                ImGui::PopID();
            }
            ImGui::EndTable();
            if (!toOverride.empty())
            {
                // Store the raw value, as mirroring applies to this element's own values too
                const std::string* raw = xml.GetElement(source).GetAttribute(toOverride);
                std::string value = raw ? *raw : "";
                mDocument.BeginEdit();
                xml.SetAttribute(mSelected, toOverride, value);
                mDocument.EndEdit();
            }
        }
    }

    // Settings that could be added
    if (elementHelp)
    {
        ImGui::Spacing();
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::BeginCombo("##add", "Add a setting...", ImGuiComboFlags_HeightLarge))
        {
            std::string group = "-";
            for (const SettingHelp& setting : elementHelp->mSettings)
            {
                if (element.FindAttribute(setting.mAttribute) >= 0 || setting.mNotUsed)
                    continue;
                if (setting.mGroup != group)
                {
                    group = setting.mGroup;
                    if (!group.empty())
                        Heading(group.c_str());
                }
                if (ImGui::Selectable(setting.mAttribute.c_str()))
                {
                    mDocument.BeginEdit();
                    xml.SetAttribute(mSelected, setting.mAttribute, setting.mDefault);
                    mDocument.EndEdit();
                }
                if (ImGui::IsItemHovered())
                {
                    mHelpSetting = &setting;
                    mHelpAttribute = setting.mAttribute;
                }
                HelpTooltip(&setting);
            }
            ImGui::EndCombo();
        }
    }
    ImGui::End();
}

//======================================================================================================================
void EditorApp::DrawHelp()
{
    if (!mShowHelp)
        return;
    SetDefaultWindowSize();
    if (ImGui::Begin(HELP_WINDOW, &mShowHelp))
    {
        const ElementHelp* elementHelp = nullptr;
        if (mDocument.IsOpen() && mSelected >= 0)
            elementHelp = mHelp.GetElement(mDocument.GetAeroplane().GetElement(mSelected).mName);

        ImGui::PushTextWrapPos(0.0f);
        if (mHelpSetting)
        {
            ImGui::Text("%s", mHelpSetting->mAttribute.c_str());
            if (!mHelpSetting->mDefault.empty() || !mHelpSetting->mUnits.empty())
                ImGui::TextDisabled("Default %s %s", mHelpSetting->mDefault.empty() ? "none" :
                    mHelpSetting->mDefault.c_str(), mHelpSetting->mUnits.c_str());
            ImGui::TextUnformatted(mHelpSetting->mDescription.c_str());
        }
        else if (!mHelpAttribute.empty() && elementHelp && !elementHelp->GetSetting(mHelpAttribute))
        {
            ImGui::TextUnformatted("Point at a setting to see what it does.");
        }
        else if (elementHelp)
        {
            ImGui::Text("%s", elementHelp->mName.c_str());
            ImGui::TextUnformatted(elementHelp->mIntro.c_str());
        }
        else if (!mHelp.IsLoaded())
        {
            ImGui::TextDisabled("The reference (docs/AeroplaneXML.md) wasn't found.");
        }
        else
        {
            ImGui::TextDisabled("Select something in the outline, and point at a setting to see what it does.");
        }
        ImGui::PopTextWrapPos();
        mHelpAttribute.clear();
    }
    ImGui::End();
}

//======================================================================================================================
void EditorApp::DrawView()
{
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(4, 4));
    if (!mShowView)
    {
        ImGui::PopStyleVar();
        return;
    }
    SetDefaultWindowSize();
    bool visible = ImGui::Begin(VIEW_WINDOW, &mShowView);
    ImGui::PopStyleVar();
    if (visible)
    {
        if (!mBuildProblem.empty())
            ImGui::TextColored(UNKNOWN_COLOUR, "%s", mBuildProblem.c_str());
        if (mAeroplane && mAeroplane->GetPhysics())
        {
            float size = mAeroplane->GetPhysics()->getAABBRadius() * 2.0f;
            float airflowSpeed = std::max(mAeroplane->GetAeroplaneSettings().mLaunchSpeed, 8.0f);
            std::vector<PartBox> parts = CollectParts(*mAeroplane, mDocument.GetAeroplane());
            int clicked = -2;
            GizmoTarget gizmo;
            PrepareGizmo(gizmo);
            // The box with the same mass and inertia, along the principal axes at the centre of mass
            const AeroplanePhysics& physics = *mAeroplane->GetPhysics();
            const float mass = physics.GetMass();
            const Vector3 inertia = physics.GetInertiaLocal();
            if (mass > 0.0f)
            {
                Vector3 half(sqrtf(std::max(1.5f * (inertia.y + inertia.z - inertia.x) / mass, 0.0f)),
                    sqrtf(std::max(1.5f * (inertia.x + inertia.z - inertia.y) / mass, 0.0f)),
                    sqrtf(std::max(1.5f * (inertia.x + inertia.y - inertia.z) / mass, 0.0f)));
                mView.SetInertiaBox(physics.GetCoMTransform(), half);
            }
            // Nothing of the aeroplane is drawn (not even its shadow) if neither the model nor the parts are shown
            mAeroplane->GetGraphics()->SetVisible(mView.GetShowsAeroplane());
            std::vector<std::string> models = GetModelNames();
            mView.SetModels(models, models.empty() ? 0 :
                mAeroplane->GetAeroplaneSettings().mColourScheme % (int) models.size());
            mView.SetAirflowDirection(-GetHoldTransform().RowX());
            if (mView.Draw(mAeroplane->GetTransform().GetTrans(), size, airflowSpeed, parts, mSelected, clicked,
                gizmo))
                mBuiltChangeCount = mDocument.GetChangeCount() - 1;
            ApplyGizmo(gizmo);
            if (clicked != -2 && !mDragging)
                mSelected = clicked;
        }
        else
        {
            ImGui::TextDisabled("Nothing open");
        }
    }
    ImGui::End();
}

//======================================================================================================================
void EditorApp::DrawSummary()
{
    if (!mShowSummary)
        return;
    SetDefaultWindowSize();
    if (ImGui::Begin(SUMMARY_WINDOW, &mShowSummary))
        mSummary.Draw(mAeroplane.get());
    ImGui::End();
}

//======================================================================================================================
void EditorApp::DrawControls()
{
    if (!mShowControls)
        return;
    SetDefaultWindowSize();
    if (ImGui::Begin(CONTROLS_WINDOW, &mShowControls))
    {
        if (mDocument.IsOpen())
        {
            int clicked = mControls.Draw(mController, mDocument.GetAeroplane());
            if (clicked >= 0)
                mSelected = clicked;
        }
        else
        {
            ImGui::TextDisabled("Nothing open");
        }
    }
    ImGui::End();
}

//======================================================================================================================
void EditorApp::DrawAnalysis()
{
    if (!mShowAnalysis)
        return;
    SetDefaultWindowSize();
    if (ImGui::Begin(ANALYSIS_WINDOW, &mShowAnalysis))
    {
        // The wind tunnel moves the aeroplane, so put it back afterwards
        if (mAnalysis.Draw(mAeroplane.get(), mSummary, mDocument.GetChangeCount(), mController) && mAeroplane)
            HoldAeroplane();
    }
    ImGui::End();
}

//======================================================================================================================
void EditorApp::DrawTrim()
{
    if (!mShowTrim)
        return;
    SetDefaultWindowSize();
    if (ImGui::Begin(TRIM_WINDOW, &mShowTrim))
    {
        BuildAeroplaneFunction build = [this](const std::string& text) -> Aeroplane*
        {
            std::string problem;
            return BuildAeroplane(text, problem);
        };
        // Finding a trim rebuilds the aeroplane from trial versions, so build it from the document again afterwards
        if (mTrim.Draw(mDocument, mAeroplane.get(), mSummary, mController, build, mSelected))
        {
            mBuiltChangeCount = mDocument.GetChangeCount() + 1;
            UpdateAeroplane();
        }
    }
    ImGui::End();
}

//======================================================================================================================
void EditorApp::DrawGlide()
{
    if (!mShowGlide)
        return;
    SetDefaultWindowSize();
    if (ImGui::Begin(GLIDE_WINDOW, &mShowGlide))
    {
        // Working out the polar moves the aeroplane, so put it back afterwards
        if (mGlide.Draw(mAeroplane.get(), mSummary, mDocument.GetChangeCount(), mController) && mAeroplane)
            HoldAeroplane();
    }
    ImGui::End();
}

//======================================================================================================================
void EditorApp::DrawProblems()
{
    if (mProblemsChangeCount != mDocument.GetChangeCount())
    {
        mProblemsChangeCount = mDocument.GetChangeCount();
        mProblems.clear();
        if (mDocument.IsOpen())
            mProblems = FindProblems(mDocument.GetAeroplane(), mHelp);
    }
    if (!mShowProblems)
        return;

    // The count is in the title, but the window keeps the same identity
    std::string title = std::string(PROBLEMS_WINDOW) + (mProblems.empty() ? "" :
        " (" + std::to_string(mProblems.size()) + ")") + "###" + PROBLEMS_WINDOW;
    SetDefaultWindowSize();
    if (ImGui::Begin(title.c_str(), &mShowProblems))
    {
        if (!mDocument.IsOpen())
            ImGui::TextDisabled("Nothing open");
        else if (mProblems.empty())
            ImGui::TextDisabled("No problems found");
        for (size_t i = 0 ; i != mProblems.size() ; ++i)
        {
            const Problem& problem = mProblems[i];
            ImGui::PushID((int) i);
            std::string label = (problem.mElement >= 0 ? GetLabel(problem.mElement) + ": " : std::string()) +
                problem.mMessage;
            if (ImGui::Selectable(label.c_str(), problem.mElement == mSelected && problem.mElement >= 0))
                mSelected = problem.mElement;
            ImGui::PopID();
        }
    }
    ImGui::End();
}

//======================================================================================================================
void EditorApp::RefreshAeroplaneList()
{
    mAeroplanes.clear();
    struct Folder
    {
        std::string mPath;
        bool mUser;
    };
    Folder folders[] = {{"SystemSettings/Aeroplane/", false}, {Platform::GetUserSettingsPath() + "Aeroplane/", true}};
    for (const Folder& folder : folders)
    {
        for (const std::string& file : FileSystem::ListDirectory(folder.mPath))
        {
            if (!EndsWith(Lower(file), ".xml"))
                continue;
            AeroplaneEntry entry;
            entry.mPath = folder.mPath + file;
            entry.mUser = folder.mUser;
            entry.mTitle = file.substr(0, file.size() - 4);

            FILE* f = fopen(entry.mPath.c_str(), "rb");
            if (f)
            {
                std::string text;
                char chunk[4096];
                size_t n;
                while ((n = fread(chunk, 1, sizeof(chunk), f)) > 0)
                    text.append(chunk, n);
                fclose(f);
                XmlText xml;
                std::string error;
                if (xml.Parse(text, error))
                {
                    int root = xml.FindChild(-1, "AeroplaneSettings");
                    if (root >= 0)
                    {
                        const std::string* title = xml.GetElement(root).GetAttribute("mTitle");
                        const std::string* name = xml.GetElement(root).GetAttribute("mName");
                        if (title && !title->empty())
                            entry.mTitle = *title;
                        if (name)
                            entry.mName = *name;
                    }
                }
            }
            mAeroplanes.push_back(entry);
        }
    }
    std::sort(mAeroplanes.begin(), mAeroplanes.end(), [](const AeroplaneEntry& a, const AeroplaneEntry& b)
    {
        if (a.mUser != b.mUser)
            return b.mUser;
        return Lower(a.mTitle) < Lower(b.mTitle);
    });
}

//======================================================================================================================
void EditorApp::DrawOpenWindow()
{
    const char* title = "Open an Aeroplane";
    if (mShowOpenWindow && !ImGui::IsPopupOpen(title))
    {
        if (mAeroplanes.empty())
            RefreshAeroplaneList();
        mOpenSelection = -1;
        ImGui::OpenPopup(title);
    }
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 44, ImGui::GetFontSize() * 30), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    bool open = true;
    std::string toOpen;
    if (ImGui::BeginPopupModal(title, &open))
    {
        const ImGuiStyle& style = ImGui::GetStyle();
        // Where the aeroplanes are listed from
        DrawPaths("folders", {
            {"Supplied", AeroDocument::GetFullPath("SystemSettings/Aeroplane/")},
            {"User", AeroDocument::GetFullPath(Platform::GetUserSettingsPath() + "Aeroplane/")}});
        ImGui::SetNextItemWidth(-ImGui::GetFontSize() * 6);
        if (ImGui::IsWindowAppearing())
            ImGui::SetKeyboardFocusHere();
        ImGui::InputTextWithHint("##filter", "Search", mFilter, sizeof(mFilter));
        ImGui::SameLine();
        if (ImGui::Button("Refresh"))
        {
            RefreshAeroplaneList();
            mOpenSelection = -1;
        }

        std::string filter = Lower(mFilter);
        if (ImGui::BeginTable("aeroplanes", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY |
            ImGuiTableFlags_SizingStretchProp, ImVec2(0, -(ImGui::GetFrameHeight() + style.ItemSpacing.y * 2.0f))))
        {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("Aeroplane", ImGuiTableColumnFlags_WidthStretch, 2.0f);
            ImGui::TableSetupColumn("Where", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableHeadersRow();
            for (int i = 0 ; i != (int) mAeroplanes.size() ; ++i)
            {
                const AeroplaneEntry& entry = mAeroplanes[i];
                if (!filter.empty() && Lower(entry.mTitle).find(filter) == std::string::npos &&
                    Lower(entry.mPath).find(filter) == std::string::npos)
                    continue;
                ImGui::PushID(i);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                // A click chooses it, and a double click opens it
                if (ImGui::Selectable(entry.mTitle.c_str(), i == mOpenSelection,
                    ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick))
                {
                    mOpenSelection = i;
                    if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                        toOpen = entry.mPath;
                }
                if (ImGui::BeginItemTooltip())
                {
                    ImGui::TextUnformatted(AeroDocument::GetFullPath(entry.mPath).c_str());
                    ImGui::TextUnformatted(entry.mName.c_str());
                    ImGui::EndTooltip();
                }
                ImGui::TableNextColumn();
                ImGui::TextDisabled("%s", entry.mUser ? "User" : "Supplied");
                ImGui::PopID();
            }
            ImGui::EndTable();
        }

        // A hint on the left, and the buttons on the right
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("Double-click an aeroplane, or choose one and press Open");
        const float openWidth = ImGui::CalcTextSize("Open").x + style.FramePadding.x * 2.0f;
        const float cancelWidth = ImGui::CalcTextSize("Cancel").x + style.FramePadding.x * 2.0f;
        ImGui::SameLine(ImGui::GetContentRegionMax().x - openWidth - cancelWidth - style.ItemSpacing.x);
        if (ImGui::Button("Cancel"))
            open = false;
        ImGui::SameLine();
        bool canOpen = mOpenSelection >= 0 && mOpenSelection < (int) mAeroplanes.size();
        ImGui::BeginDisabled(!canOpen);
        if (ImGui::Button("Open") || (canOpen && ImGui::IsKeyPressed(ImGuiKey_Enter) && !ImGui::GetIO().WantTextInput))
            toOpen = mAeroplanes[mOpenSelection].mPath;
        ImGui::EndDisabled();

        if (!toOpen.empty() || !open)
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (!open || !toOpen.empty())
        mShowOpenWindow = false;
    // After the dialog has gone, in case there are unsaved changes to ask about
    if (!toOpen.empty())
        RequestAction(PENDING_OPEN, toOpen);
}

//======================================================================================================================
void EditorApp::RequestAction(PendingAction action, const std::string& path)
{
    if (action == PENDING_OPEN && path.empty())
    {
        mShowOpenWindow = true;
        RefreshAeroplaneList();
        return;
    }
    if (mDocument.IsOpen() && mDocument.IsModified())
    {
        mPendingAction = action;
        mPendingPath = path;
        mOpenUnsavedPopup = true;
        return;
    }
    DoAction(action, path);
}

//======================================================================================================================
void EditorApp::DoAction(PendingAction action, const std::string& path)
{
    switch (action)
    {
    case PENDING_OPEN:
        OpenFile(path);
        break;
    case PENDING_CLOSE:
        mDocument.Close();
        mSelected = -1;
        break;
    case PENDING_QUIT:
        mQuit = true;
        break;
    default:
        break;
    }
}

//======================================================================================================================
void EditorApp::OpenFile(const std::string& path)
{
    std::string error;
    if (mDocument.Open(path, error))
    {
        ResetAfterOpening();
        mShowOpenWindow = false;
        AddRecentFile(path);
    }
    else
    {
        ShowMessage(error);
    }
}

//======================================================================================================================
void EditorApp::ResetAfterOpening()
{
    mSelected = -1;
    ControlsPanel::CentreAll(mController);
    mAnalysis.Reset();
    mTrim.Reset();
    mGlide.Reset();
    mView.ResetChosenModel();
}

//======================================================================================================================
void EditorApp::OpenSaveAs()
{
    strncpy(mNewName, mDocument.GetTitle().c_str(), sizeof(mNewName) - 1);
    mNewName[sizeof(mNewName) - 1] = 0;
    mSaveAsSupplied = false;
    mOpenSaveAsPopup = true;
}

//======================================================================================================================
void EditorApp::AddRecentFile(const std::string& givenPath)
{
    // With forward slashes, so the same file is only listed once, and matches the list of aeroplanes
    std::string path = givenPath;
    std::replace(path.begin(), path.end(), '\\', '/');
    mRecentFiles.erase(std::remove(mRecentFiles.begin(), mRecentFiles.end(), path), mRecentFiles.end());
    mRecentFiles.insert(mRecentFiles.begin(), path);
    if (mRecentFiles.size() > 10)
        mRecentFiles.resize(10);
    ImGui::MarkIniSettingsDirty();
}

//======================================================================================================================
std::vector<std::string> EditorApp::GetModelNames() const
{
    std::vector<std::string> names;
    const XmlText& xml = mDocument.GetAeroplane();
    int graphics = xml.FindChild(-1, "Graphics");
    if (graphics < 0)
        return names;
    for (int child : xml.GetElement(graphics).mChildren)
    {
        const XmlText::Element& e = xml.GetElement(child);
        if (e.mName != "Model")
            continue;
        const std::string* name = e.GetAttribute("name");
        names.push_back(name && !name->empty() ? *name : "Model " + std::to_string(names.size() + 1));
    }
    return names;
}

//======================================================================================================================
bool EditorApp::SaveOrAskForName()
{
    // A supplied aeroplane is saved as a copy, unless that's allowed or it was made here with Save As
    if (mDocument.IsSystemAeroplane() && !mAllowSavingSuppliedAeroplanes &&
        mDocument.GetAeroplanePath() != mSuppliedSavePath)
    {
        OpenSaveAs();
        return false;
    }
    std::string error;
    if (!mDocument.Save(error))
    {
        ShowMessage(error);
        return false;
    }
    return true;
}

//======================================================================================================================
void EditorApp::OpenThumbnailWindow()
{
    if (mShowThumbnailWindow)
    {
        ImGui::SetWindowFocus(THUMBNAIL_WINDOW);
        return;
    }
    mShowThumbnailWindow = true;

    // Named after the settings file, as PicaSim's own thumbnails are, and kept with the supplied thumbnails for a
    // supplied aeroplane
    std::string name = mDocument.GetAeroplaneName();
    const std::string& settingsPath = mDocument.GetSettingsPath();
    if (mDocument.HasSettings())
    {
        size_t slash = settingsPath.find_last_of("/\\");
        name = settingsPath.substr(slash == std::string::npos ? 0 : slash + 1);
        if (EndsWith(Lower(name), ".xml"))
            name.resize(name.size() - 4);
    }
    snprintf(mThumbnailName, sizeof(mThumbnailName), "%s", name.c_str());
    mThumbnailSupplied = settingsPath.compare(0, 15, "SystemSettings/") == 0;
    mThumbnailUseForAeroplane = mDocument.HasSettings();
}

//======================================================================================================================
std::string EditorApp::GetThumbnailFile() const
{
    return std::string(mThumbnailSupplied ? "SystemSettings/" : "UserSettings/") + "Thumbnails/" + mThumbnailName +
        ".jpg";
}

//======================================================================================================================
void EditorApp::LoadCurrentThumbnail()
{
    std::string file;
    const XmlText& settings = mDocument.GetSettings();
    int root = settings.FindChild(-1, "AeroplaneSettings");
    if (root >= 0)
    {
        if (const std::string* thumbnail = settings.GetElement(root).GetAttribute("mThumbnail"))
            file = *thumbnail;
    }
    if (file == mCurrentThumbnailFile)
        return;
    mCurrentThumbnailFile = file;
    mCurrentThumbnail.reset();
    const std::string path = AeroDocument::GetFullPath(file);
    if (file.empty() || !FileSystem::Exists(path))
        return;
    auto texture = std::make_unique<Texture>();
    if (texture->LoadFromFile(path.c_str()))
    {
        texture->Upload();
        mCurrentThumbnail = std::move(texture);
    }
}

//======================================================================================================================
bool EditorApp::SaveThumbnail(std::string& message)
{
    const std::string name = mThumbnailName;
    if (name.empty() || name.find_first_of("/\\:*?\"<>|") != std::string::npos || name[0] == '.')
    {
        message = "The name can't be empty, start with '.', or contain any of / \\ : * ? \" < > |";
        return false;
    }

    std::vector<unsigned char> rgb;
    if (!mView.CaptureThumbnail(THUMBNAIL_SIZE, rgb))
    {
        message = "The 3D view needs to be showing to take a thumbnail";
        return false;
    }

    AddBevel(rgb, THUMBNAIL_SIZE);

    const std::string file = GetThumbnailFile();
    if (!mThumbnailSupplied)
    {
        FileSystem::MakeDirectory(Platform::GetUserSettingsPath());
        FileSystem::MakeDirectory(Platform::GetUserSettingsPath() + "Thumbnails");
    }
    const std::string path = AeroDocument::GetFullPath(file);
    if (!stbi_write_jpg(path.c_str(), THUMBNAIL_SIZE, THUMBNAIL_SIZE, 3, rgb.data(), 90))
    {
        message = "Couldn't write " + path;
        return false;
    }
    message = "Saved the thumbnail to " + path + ".";
    // Show the new one as the current one
    mCurrentThumbnailFile = "\n";

    if (mThumbnailUseForAeroplane && mDocument.HasSettings())
    {
        XmlText& settings = mDocument.GetSettings();
        int root = settings.FindChild(-1, "AeroplaneSettings");
        const std::string* current = root >= 0 ? settings.GetElement(root).GetAttribute("mThumbnail") : nullptr;
        if (root >= 0 && (!current || *current != file))
        {
            mDocument.BeginEdit();
            settings.SetAttribute(root, "mThumbnail", file);
            mDocument.EndEdit();
            message += " The aeroplane's settings now use it, so save the aeroplane to keep that.";
        }
    }
    return true;
}

//======================================================================================================================
void EditorApp::DrawThumbnailWindow()
{
    if (!mShowThumbnailWindow)
        return;
    if (!mDocument.IsOpen())
    {
        mShowThumbnailWindow = false;
        return;
    }

    const float em = ImGui::GetFontSize();
    ImGui::SetNextWindowSize(ImVec2(em * 30.0f, 0.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin(THUMBNAIL_WINDOW, &mShowThumbnailWindow))
    {
        ImGui::End();
        return;
    }

    ImGui::TextWrapped("Arrange the 3D view so the aeroplane sits nicely inside the square, then save. Orbit, pan "
        "and zoom as usual, and choose the scenery, lighting and how the aeroplane is held from the Options menu. "
        "Smoke is included if it's shown. The thumbnail is %d pixels square, with a bevel, like PicaSim's others.",
        THUMBNAIL_SIZE);
    ImGui::Spacing();

    // What the new one will look like, beside the current one
    const float previewSize = em * 8.0f;
    ImVec2 uv0, uv1;
    if (mView.GetThumbnailFrameUVs(uv0, uv1))
    {
        ImGui::BeginGroup();
        ImGui::TextDisabled("New");
        ImGui::Image(mView.GetViewTexture(), ImVec2(previewSize, previewSize), uv0, uv1);
        DrawBevel(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        ImGui::EndGroup();
    }
    LoadCurrentThumbnail();
    if (mCurrentThumbnail)
    {
        ImGui::SameLine(0.0f, em);
        ImGui::BeginGroup();
        ImGui::TextDisabled("Current");
        ImGui::Image((ImTextureID) (intptr_t) mCurrentThumbnail->mHWID, ImVec2(previewSize, previewSize));
        ImGui::EndGroup();
    }
    ImGui::Spacing();

    ImGui::SetNextItemWidth(em * 15.0f);
    ImGui::InputText("Name", mThumbnailName, sizeof(mThumbnailName));
    int supplied = mThumbnailSupplied ? 1 : 0;
    ImGui::RadioButton("A user thumbnail", &supplied, 0);
    ImGui::SameLine();
    ImGui::RadioButton("A supplied thumbnail", &supplied, 1);
    mThumbnailSupplied = supplied != 0;
    const std::string file = GetThumbnailFile();
    const std::string path = AeroDocument::GetFullPath(file);
    DrawPaths("thumbnail", {{"File", path}});

    ImGui::BeginDisabled(!mDocument.HasSettings());
    ImGui::Checkbox("Use it as this aeroplane's thumbnail", &mThumbnailUseForAeroplane);
    ImGui::EndDisabled();
    ImGui::SetItemTooltip(mDocument.HasSettings() ?
        "Points the aeroplane's settings at it. Save the aeroplane to keep that." :
        "This aeroplane has no settings file to point at it");

    const bool exists = FileSystem::Exists(path);
    if (exists)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, UNKNOWN_COLOUR);
        ImGui::TextWrapped("There's already a thumbnail called %s, which saving replaces.", mThumbnailName);
        ImGui::PopStyleColor();
    }
    ImGui::Spacing();
    if (ImGui::Button(exists ? "Replace" : "Save"))
    {
        std::string message;
        if (SaveThumbnail(message))
            mShowThumbnailWindow = false;
        ShowMessage(message);
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel"))
        mShowThumbnailWindow = false;
    ImGui::End();
}

//======================================================================================================================
void EditorApp::DrawSaveAsPopup()
{
    const char* title = "Save As";
    if (mOpenSaveAsPopup)
    {
        ImGui::OpenPopup(title);
        mOpenSaveAsPopup = false;
    }
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;

    // Where it would go, with the dialog wide enough for those paths to fit on a line, where they can
    std::string aeroplanePath, settingsPath;
    if (mSaveAsSupplied)
    {
        aeroplanePath = AeroDocument::GetFullPath(std::string("SystemData/Aeroplanes/") + mNewName + "/Aeroplane.xml");
        settingsPath = AeroDocument::GetFullPath(std::string("SystemSettings/Aeroplane/") + mNewName + ".xml");
    }
    else
    {
        aeroplanePath = AeroDocument::GetFullPath(Platform::GetUserDataPath() + "Aeroplanes/" + mNewName +
            "/Aeroplane.xml");
        settingsPath = AeroDocument::GetFullPath(Platform::GetUserSettingsPath() + "Aeroplane/" + mNewName + ".xml");
    }
    const ImGuiStyle& style = ImGui::GetStyle();
    const float pathsWidth = ImGui::CalcTextSize("Aeroplane").x + style.CellPadding.x * 4.0f +
        std::max(ImGui::CalcTextSize(aeroplanePath.c_str()).x, ImGui::CalcTextSize(settingsPath.c_str()).x);
    const float width = std::min(std::max(ImGui::GetFontSize() * 30, pathsWidth),
        ImGui::GetMainViewport()->WorkSize.x * 0.8f);
    ImGui::Dummy(ImVec2(width, 0.0f));
    ImGui::PushTextWrapPos(width);
    if (mDocument.IsSystemAeroplane() && !mAllowSavingSuppliedAeroplanes &&
        mDocument.GetAeroplanePath() != mSuppliedSavePath)
        ImGui::TextUnformatted("This aeroplane is supplied with PicaSim, so your changes are saved as a new "
            "aeroplane. It uses the same model and aerofoils.");
    else
        ImGui::TextUnformatted("This saves a copy as a new aeroplane, and carries on editing the copy. It uses the "
            "same model and aerofoils.");
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
    if (ImGui::IsWindowAppearing())
        ImGui::SetKeyboardFocusHere();
    ImGui::SetNextItemWidth(width * 0.6f);
    bool enter = ImGui::InputText("Name", mNewName, sizeof(mNewName), ImGuiInputTextFlags_EnterReturnsTrue);

    ImGui::Spacing();
    int supplied = mSaveAsSupplied ? 1 : 0;
    ImGui::RadioButton("A user aeroplane", &supplied, 0);
    ImGui::SameLine();
    ImGui::RadioButton("A supplied aeroplane", &supplied, 1);
    mSaveAsSupplied = supplied != 0;
    ImGui::PushTextWrapPos(width);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    if (mSaveAsSupplied)
        ImGui::TextUnformatted("Beside the aeroplanes that come with PicaSim. For adding an aeroplane to PicaSim "
            "itself.");
    else
        ImGui::TextUnformatted("In your own folder, and it shows in the User tab. This is the usual choice.");
    ImGui::PopStyleColor();
    ImGui::PopTextWrapPos();
    // Not wrapped, as the dialog is sized to fit them, and wrapping would upset its first size
    DrawPaths("where", {{"Aeroplane", aeroplanePath}, {"Settings", settingsPath}}, false);

    ImGui::Spacing();
    if (ImGui::Button("Save") || enter)
    {
        std::string error;
        if (mDocument.SaveAs(mNewName, mSaveAsSupplied, error))
        {
            mAeroplanes.clear();
            if (mSaveAsSupplied)
                mSuppliedSavePath = mDocument.GetAeroplanePath();
            AddRecentFile(mDocument.HasSettings() ? mDocument.GetSettingsPath() : mDocument.GetAeroplanePath());
            ImGui::CloseCurrentPopup();
            if (mAfterSaveAction != PENDING_NONE)
            {
                DoAction(mAfterSaveAction, mAfterSavePath);
                mAfterSaveAction = PENDING_NONE;
            }
        }
        else
        {
            ShowMessage(error);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel"))
    {
        mAfterSaveAction = PENDING_NONE;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

//======================================================================================================================
void EditorApp::DrawUnsavedPopup()
{
    const char* title = "Unsaved Changes";
    if (mOpenUnsavedPopup)
    {
        ImGui::OpenPopup(title);
        mOpenUnsavedPopup = false;
    }
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;

    ImGui::Text("Save the changes to %s?", mDocument.GetTitle().c_str());
    ImGui::Spacing();
    if (ImGui::Button("Save"))
    {
        ImGui::CloseCurrentPopup();
        if (SaveOrAskForName())
        {
            DoAction(mPendingAction, mPendingPath);
        }
        else
        {
            // Carry on once it's been saved as a user aeroplane
            mAfterSaveAction = mPendingAction;
            mAfterSavePath = mPendingPath;
        }
        mPendingAction = PENDING_NONE;
    }
    ImGui::SameLine();
    if (ImGui::Button("Don't Save"))
    {
        ImGui::CloseCurrentPopup();
        DoAction(mPendingAction, mPendingPath);
        mPendingAction = PENDING_NONE;
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel"))
    {
        ImGui::CloseCurrentPopup();
        mPendingAction = PENDING_NONE;
    }
    ImGui::EndPopup();
}

//======================================================================================================================
void EditorApp::CheckChangedOnDisk()
{
    // Once a second, and not while a part is being dragged or something else is being asked
    const uint64_t now = SDL_GetTicks64();
    if (!mDocument.IsOpen() || mDocument.IsEditing() || now < mNextDiskCheckTicks || mOpenChangedOnDiskPopup ||
        mOpenUnsavedPopup || mOpenMessagePopup || mOpenSaveAsPopup ||
        ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId))
        return;
    mNextDiskCheckTicks = now + 1000;
    if (mDocument.CheckChangedOnDisk(mChangedOnDisk))
        mOpenChangedOnDiskPopup = true;
}

//======================================================================================================================
void EditorApp::DrawChangedOnDiskPopup()
{
    const char* title = "Changed Outside AeroEditor";
    if (mOpenChangedOnDiskPopup)
    {
        ImGui::OpenPopup(title);
        mOpenChangedOnDiskPopup = false;
    }
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;

    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 32);
    ImGui::TextUnformatted(mChangedOnDisk.size() == 1 ? "Another program has changed this file:" :
        "Another program has changed these files:");
    for (const std::string& path : mChangedOnDisk)
        ImGui::BulletText("%s", AeroDocument::GetFullPath(path).c_str());
    ImGui::Spacing();
    if (mDocument.IsModified())
        ImGui::TextUnformatted("You also have changes here that haven't been saved.");
    ImGui::TextUnformatted("Reload: use the changed version. Undo goes back to this one.");
    ImGui::TextUnformatted("Ignore: keep this version. Saving it will replace the changed file.");
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
    if (ImGui::Button("Reload"))
    {
        ImGui::CloseCurrentPopup();
        std::string error;
        bool reopened = false;
        if (mDocument.ReloadFromDisk(error, reopened))
        {
            // The settings now point to a different aeroplane, so it's as if that was opened
            if (reopened)
                ResetAfterOpening();
        }
        else
        {
            ShowMessage("Couldn't reload it: " + error);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Ignore"))
    {
        ImGui::CloseCurrentPopup();
        mDocument.IgnoreChangedOnDisk();
    }
    ImGui::EndPopup();
}

//======================================================================================================================
void EditorApp::ShowMessage(const std::string& message)
{
    mMessage = message;
    mOpenMessagePopup = true;
}

//======================================================================================================================
void EditorApp::DrawMessagePopup()
{
    const char* title = "AeroEditor";
    if (mOpenMessagePopup)
    {
        ImGui::OpenPopup(title);
        mOpenMessagePopup = false;
    }
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 28);
    ImGui::TextUnformatted(mMessage.c_str());
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
    if (ImGui::Button("OK"))
        ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

//======================================================================================================================
void EditorApp::UpdateWindowTitle()
{
    std::string title = "AeroEditor";
    if (mDocument.IsOpen())
        title = mDocument.GetTitle() + (mDocument.IsModified() ? " *" : "") + " - AeroEditor";
    if (title != mLastTitle)
    {
        Window::GetInstance().SetTitle(title.c_str());
        mLastTitle = title;
    }
}
