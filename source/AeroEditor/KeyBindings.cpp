#include "Theme.h"
#include "KeyBindings.h"

#include "imgui_internal.h"

#include <cstdio>
#include <cstring>

namespace
{
struct ActionInfo
{
    const char*   mId;       ///< In the settings file
    const char*   mName;
    ImGuiKeyChord mDefault;
};

const ActionInfo ACTIONS[KeyBindings::NUM_ACTIONS] = {
    {"ToolSelect",  "Select tool",                           ImGuiKey_Q},
    {"ToolMove",    "Move tool",                             ImGuiKey_W},
    {"ToolRotate",  "Rotate tool",                           ImGuiKey_E},
    {"ToolScale",   "Scale tool",                            ImGuiKey_R},
    {"CycleTool",   "Next tool",                             ImGuiKey_Space},
    {"ToggleSpace", "Switch between local and world axes",   ImGuiMod_Ctrl | ImGuiKey_GraveAccent},
    {"Focus",       "Focus on the selection",                ImGuiKey_F},
    {"FlyForward",  "Move forwards (with right mouse button)", ImGuiKey_W},
    {"FlyBack",     "Move backwards (with right mouse button)", ImGuiKey_S},
    {"FlyLeft",     "Move left (with right mouse button)",    ImGuiKey_A},
    {"FlyRight",    "Move right (with right mouse button)",   ImGuiKey_D},
    {"FlyUp",       "Move up (with right mouse button)",      ImGuiKey_E},
    {"FlyDown",     "Move down (with right mouse button)",    ImGuiKey_Q},
    {"ViewDefault", "Default view",                          ImGuiMod_Alt | ImGuiKey_G},
    {"ViewFront",   "Look from the front",                   ImGuiMod_Alt | ImGuiKey_H},
    {"ViewBack",    "Look from behind",                      ImGuiMod_Alt | ImGuiMod_Shift | ImGuiKey_H},
    {"ViewLeft",    "Look from the left",                    ImGuiMod_Alt | ImGuiKey_K},
    {"ViewRight",   "Look from the right",                   ImGuiMod_Alt | ImGuiMod_Shift | ImGuiKey_K},
    {"ViewTop",     "Look from above",                       ImGuiMod_Alt | ImGuiKey_J},
    {"ViewBottom",  "Look from below",                       ImGuiMod_Alt | ImGuiMod_Shift | ImGuiKey_J},
    {"Undo",        "Undo",                                  ImGuiMod_Ctrl | ImGuiKey_Z},
    {"Redo",        "Redo",                                  ImGuiMod_Ctrl | ImGuiKey_Y},
    {"Save",        "Save",                                  ImGuiMod_Ctrl | ImGuiKey_S},
    {"Open",        "Open",                                  ImGuiMod_Ctrl | ImGuiKey_O},
    {"Duplicate",   "Duplicate the selection",               ImGuiMod_Ctrl | ImGuiKey_D},
    {"Delete",      "Delete the selection",                  ImGuiKey_Delete},
};

//======================================================================================================================
const float DEFAULT_TURN_RATE = 0.15f; // degrees per pixel
const float MIN_MOVE_SPEED = 1.0f / 32.0f;
const float MAX_MOVE_SPEED = 32.0f;

//======================================================================================================================
bool IsModifierKey(ImGuiKey key)
{
    return key == ImGuiKey_LeftCtrl || key == ImGuiKey_RightCtrl || key == ImGuiKey_LeftShift ||
        key == ImGuiKey_RightShift || key == ImGuiKey_LeftAlt || key == ImGuiKey_RightAlt ||
        key == ImGuiKey_LeftSuper || key == ImGuiKey_RightSuper || key == ImGuiMod_Ctrl || key == ImGuiMod_Shift ||
        key == ImGuiMod_Alt || key == ImGuiMod_Super;
}
}

//======================================================================================================================
KeyBindings::KeyBindings() : mCapturing(-1)
{
    ResetToDefaults();
}

//======================================================================================================================
void KeyBindings::ResetToDefaults()
{
    for (int i = 0 ; i != NUM_ACTIONS ; ++i)
        mChords[i] = GetDefault((Action) i);
    mLeftDragOrbits = false;
    mMouseSensitivity = 1.0f;
    mMoveSpeed = 1.0f;
}

//======================================================================================================================
float KeyBindings::GetTurnRate() const
{
    return DEFAULT_TURN_RATE * mMouseSensitivity;
}

//======================================================================================================================
void KeyBindings::SetMoveSpeed(float speed)
{
    mMoveSpeed = speed < MIN_MOVE_SPEED ? MIN_MOVE_SPEED : speed > MAX_MOVE_SPEED ? MAX_MOVE_SPEED : speed;
    // Snap to 1 when passing near it, so it's easy to get back to the usual speed
    if (mMoveSpeed > 0.95f && mMoveSpeed < 1.05f)
        mMoveSpeed = 1.0f;
}

//======================================================================================================================
ImGuiKeyChord KeyBindings::GetDefault(Action action)
{
    return ACTIONS[action].mDefault;
}

//======================================================================================================================
const char* KeyBindings::GetName(Action action) const
{
    return ACTIONS[action].mName;
}

//======================================================================================================================
const char* KeyBindings::GetKeysText(Action action) const
{
    if (mChords[action] == ImGuiKey_None)
        return "None";
    return ImGui::GetKeyChordName(mChords[action]);
}

//======================================================================================================================
bool KeyBindings::Pressed(Action action) const
{
    const ImGuiIO& io = ImGui::GetIO();
    ImGuiKeyChord chord = mChords[action];
    if (io.WantTextInput || chord == ImGuiKey_None || mCapturing >= 0)
        return false;
    ImGuiKey key = (ImGuiKey) (chord & ~ImGuiMod_Mask_);
    ImGuiKeyChord mods = chord & ImGuiMod_Mask_;
    return ImGui::IsKeyPressed(key, false) && io.KeyMods == mods;
}

//======================================================================================================================
bool KeyBindings::Down(Action action) const
{
    ImGuiKeyChord chord = mChords[action];
    if (ImGui::GetIO().WantTextInput || chord == ImGuiKey_None || mCapturing >= 0)
        return false;
    return ImGui::IsKeyDown((ImGuiKey) (chord & ~ImGuiMod_Mask_));
}

//======================================================================================================================
void KeyBindings::DrawWindow(bool* open)
{
    if (!*open)
    {
        mCapturing = -1;
        return;
    }
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * 30, ImGui::GetFontSize() * 32), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Keyboard and Mouse", open, ImGuiWindowFlags_NoDocking))
    {
        ImGui::End();
        return;
    }

    // Waiting for a new key
    if (mCapturing >= 0)
    {
        const ImGuiIO& io = ImGui::GetIO();
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        {
            mCapturing = -1;
        }
        else
        {
            for (int k = ImGuiKey_NamedKey_BEGIN ; k < ImGuiKey_NamedKey_END ; ++k)
            {
                ImGuiKey key = (ImGuiKey) k;
                if (IsModifierKey(key) || (k >= ImGuiKey_MouseLeft && k <= ImGuiKey_MouseWheelY) ||
                    !ImGui::IsKeyPressed(key, false))
                    continue;
                mChords[mCapturing] = key | io.KeyMods;
                mCapturing = -1;
                break;
            }
        }
    }

    ImGui::TextWrapped("Click a key to change it, then press the new keys. Escape cancels.");
    ImGui::Spacing();
    if (ImGui::BeginTable("keys", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp))
    {
        ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableSetupColumn("Keys", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
        for (int i = 0 ; i != NUM_ACTIONS ; ++i)
        {
            ImGui::PushID(i);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(ACTIONS[i].mName);
            ImGui::TableNextColumn();
            const char* text = mCapturing == i ? "Press keys..." : GetKeysText((Action) i);
            if (ImGui::Button(text, ImVec2(-FLT_MIN, 0)))
                mCapturing = i;
            ImGui::TableNextColumn();
            ImGui::BeginDisabled(mChords[i] == GetDefault((Action) i));
            if (ImGui::SmallButton("Reset"))
                mChords[i] = GetDefault((Action) i);
            ImGui::EndDisabled();
            ImGui::PopID();
        }
        ImGui::EndTable();
    }

    Heading("Mouse in the 3D view");
    ImGui::Checkbox("Left drag orbits the aeroplane", &mLeftDragOrbits);
    ImGui::TextDisabled("Otherwise it moves and turns the camera, as in Unreal.");
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12);
    ImGui::SliderFloat("Mouse sensitivity", &mMouseSensitivity, 0.2f, 3.0f, "%.2f", ImGuiSliderFlags_Logarithmic);
    ImGui::SetItemTooltip("How fast dragging turns or orbits the camera");
    float moveSpeed = mMoveSpeed;
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12);
    if (ImGui::SliderFloat("Movement speed", &moveSpeed, MIN_MOVE_SPEED, MAX_MOVE_SPEED, "x%.2g",
        ImGuiSliderFlags_Logarithmic))
        SetMoveSpeed(moveSpeed);
    ImGui::SetItemTooltip("How fast the keys move the camera while the right button is held. Turning the wheel while "
        "holding the right button changes it too.");
    ImGui::Spacing();
    ImGui::TextWrapped("Alt + left drag orbits. Alt + right drag, or the wheel, zooms. Middle drag, or left and right "
        "together, pans. Right drag looks around. Hold the right button to move with the keys above, and turn the wheel "
        "while holding it to change the movement speed.");

    ImGui::Separator();
    if (ImGui::Button("Reset All to Defaults"))
        ResetToDefaults();
    ImGui::SetItemTooltip("Puts all the keys and mouse settings back as they were");
    ImGui::End();
}

//======================================================================================================================
bool KeyBindings::ReadSetting(const char* line)
{
    int value;
    float number;
    if (sscanf(line, "LeftDragOrbits=%d", &value) == 1)
    {
        mLeftDragOrbits = value != 0;
        return true;
    }
    if (sscanf(line, "MouseSensitivity=%f", &number) == 1)
    {
        mMouseSensitivity = number < 0.2f ? 0.2f : number > 3.0f ? 3.0f : number;
        return true;
    }
    if (sscanf(line, "MoveSpeed=%f", &number) == 1)
    {
        SetMoveSpeed(number);
        return true;
    }
    if (strncmp(line, "Key.", 4) != 0)
        return false;
    for (int i = 0 ; i != NUM_ACTIONS ; ++i)
    {
        size_t length = strlen(ACTIONS[i].mId);
        if (strncmp(line + 4, ACTIONS[i].mId, length) == 0 && line[4 + length] == '=' &&
            sscanf(line + 5 + length, "%d", &value) == 1)
        {
            mChords[i] = (ImGuiKeyChord) value;
            return true;
        }
    }
    return false;
}

//======================================================================================================================
void KeyBindings::WriteSettings(ImGuiTextBuffer& buffer) const
{
    buffer.appendf("LeftDragOrbits=%d\n", mLeftDragOrbits ? 1 : 0);
    buffer.appendf("MouseSensitivity=%g\n", mMouseSensitivity);
    buffer.appendf("MoveSpeed=%g\n", mMoveSpeed);
    // Only the keys that have been changed, so that new defaults take effect
    for (int i = 0 ; i != NUM_ACTIONS ; ++i)
    {
        if (mChords[i] != GetDefault((Action) i))
            buffer.appendf("Key.%s=%d\n", ACTIONS[i].mId, (int) mChords[i]);
    }
}
