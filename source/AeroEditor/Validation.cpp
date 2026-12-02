#include "Validation.h"
#include "AeroDocument.h"
#include "AeroHelp.h"
#include "XmlText.h"

#include "Platform.h"

#include <map>
#include <set>

namespace
{
//======================================================================================================================
bool FileExists(const std::string& path)
{
    return FileSystem::Exists(AeroDocument::ResolvePath(path));
}

//======================================================================================================================
/// A sound file can be missing if the Mono version exists, as PicaSim falls back to that
bool SoundExists(const std::string& path)
{
    if (FileExists(path))
        return true;
    size_t stereo = path.find("Stereo");
    if (stereo == std::string::npos)
        return false;
    std::string mono = path;
    mono.replace(stereo, 6, "Mono");
    return FileExists(mono);
}
}

//======================================================================================================================
std::vector<Problem> FindProblems(const XmlText& xml, const AeroHelp& help)
{
    std::vector<Problem> problems;

    // The names of each kind of part
    std::map<std::string, std::set<std::string>> names;
    std::map<std::string, std::map<std::string, int>> nameCounts;
    for (const XmlText::Element& e : xml.GetElements())
    {
        const std::string* name = e.GetAttribute("name");
        if (name && !name->empty())
        {
            names[e.mName].insert(*name);
            ++nameCounts[e.mName][*name];
        }
    }

    auto exists = [&](const std::vector<const char*>& kinds, const std::string& name)
    {
        for (const char* kind : kinds)
        {
            if (names[kind].count(name))
                return true;
        }
        return false;
    };

    for (int i = 0 ; i != xml.GetNumElements() ; ++i)
    {
        const XmlText::Element& e = xml.GetElement(i);
        auto add = [&](const std::string& message) {problems.push_back({i, message});};
        auto checkReference = [&](const char* attribute, const std::vector<const char*>& kinds, const char* what)
        {
            const std::string* value = e.GetAttribute(attribute);
            if (value && !value->empty() && !exists(kinds, *value))
                add(std::string(attribute) + " is \"" + *value + "\", but there's no " + what + " with that name");
        };

        // Settings that aren't in the reference
        const ElementHelp* elementHelp = help.GetElement(e.mName);
        // (Sections like Misc are described as a whole, without a list of settings)
        if (elementHelp && !elementHelp->mSettings.empty())
        {
            for (const XmlText::Attribute& a : e.mAttributes)
            {
                if (!elementHelp->GetSetting(a.mName))
                    add(a.mName + " isn't in the reference, so PicaSim probably doesn't read it");
            }
        }

        // Names used twice, for the kinds of part that other elements refer to by name
        static const std::set<std::string> referenced = {"Wing", "PropellerEngine", "JetEngine", "Wheel", "Gyro",
            "Accelerometer"};
        const std::string* name = e.GetAttribute("name");
        if (name && !name->empty() && referenced.count(e.mName) && nameCounts[e.mName][*name] > 1)
            add("There's more than one " + e.mName + " called \"" + *name + "\"");

        // References to other parts
        const std::vector<const char*> engines = {"PropellerEngine", "JetEngine"};
        if (e.mName == "Wing" || e.mName == "PropellerEngine" || e.mName == "JetEngine")
            checkReference("copy", {e.mName.c_str()}, e.mName.c_str());
        if (e.mName == "Wing")
        {
            for (int w = 1 ; w <= 4 ; ++w)
                checkReference(("washFromWingName" + std::to_string(w)).c_str(), {"Wing"}, "Wing");
            checkReference("washFromEngineName", engines, "engine");
            const std::string* aerofoil = e.GetAttribute("aerofoil");
            if (aerofoil && !aerofoil->empty() && !FileExists(*aerofoil + ".xml"))
                add("The aerofoil " + *aerofoil + ".xml can't be found, so a plain symmetric section will be used");
        }
        if (e.mName == "CrashShape")
            checkReference("engineName", engines, "engine");
        if (e.mName == "PropellerEngine")
        {
            for (int g = 0 ; g <= 3 ; ++g)
                checkReference(("gyroName" + std::to_string(g)).c_str(), {"Gyro"}, "Gyro");
        }
        if (e.mName == "ControlSurface")
            checkReference("source", {"Wing", "PropellerEngine", "JetEngine", "Wheel"}, "Wing, engine or Wheel");

        // Files
        if (e.mName == "Model")
        {
            const std::string* model = e.GetAttribute("model3DS");
            if (model && !model->empty() && !FileExists(*model))
                add("The model " + *model + " can't be found");
        }
        const char* soundAttributes[] = {"audioFile", "file"};
        for (const char* attribute : soundAttributes)
        {
            const std::string* sound = e.GetAttribute(attribute);
            if (sound && !sound->empty() && !SoundExists(*sound))
                add("The sound " + *sound + " can't be found");
        }
    }
    return problems;
}
