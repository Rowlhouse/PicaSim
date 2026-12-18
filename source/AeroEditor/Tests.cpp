#include "Tests.h"
#include "AeroDocument.h"
#include "XmlText.h"
#include "AeroHelp.h"
#include "Validation.h"

#include "tinyxml.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace
{
//======================================================================================================================
struct SimpleElement
{
    std::string mName;
    std::vector<std::pair<std::string, std::string>> mAttributes;
};

//======================================================================================================================
void CollectTinyXml(const TiXmlNode* node, std::vector<SimpleElement>& elements)
{
    for (const TiXmlNode* child = node->FirstChild() ; child ; child = child->NextSibling())
    {
        const TiXmlElement* element = child->ToElement();
        if (!element)
            continue;
        SimpleElement simple;
        simple.mName = element->Value();
        for (const TiXmlAttribute* a = element->FirstAttribute() ; a ; a = a->Next())
            simple.mAttributes.push_back(std::make_pair(std::string(a->Name()), std::string(a->Value())));
        elements.push_back(simple);
        CollectTinyXml(element, elements);
    }
}

//======================================================================================================================
std::vector<SimpleElement> ParseWithTinyXml(const std::string& text, bool& ok)
{
    // Convert line endings as TiXmlDocument::LoadFile does
    std::string lf;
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
    TiXmlDocument doc;
    doc.Parse(lf.c_str());
    ok = !doc.Error();
    std::vector<SimpleElement> elements;
    CollectTinyXml(&doc, elements);
    return elements;
}

//======================================================================================================================
std::vector<SimpleElement> FromXmlText(const XmlText& xml)
{
    std::vector<SimpleElement> elements;
    for (const XmlText::Element& e : xml.GetElements())
    {
        SimpleElement simple;
        simple.mName = e.mName;
        for (const XmlText::Attribute& a : e.mAttributes)
            simple.mAttributes.push_back(std::make_pair(a.mName, a.mValue));
        elements.push_back(simple);
    }
    return elements;
}

//======================================================================================================================
/// Returns a description of the first difference, or an empty string
std::string Compare(const std::vector<SimpleElement>& a, const std::vector<SimpleElement>& b)
{
    if (a.size() != b.size())
        return "element counts differ (" + std::to_string(a.size()) + " and " + std::to_string(b.size()) + ")";
    for (size_t i = 0 ; i != a.size() ; ++i)
    {
        if (a[i].mName != b[i].mName)
            return "element " + std::to_string(i) + " is <" + a[i].mName + "> and <" + b[i].mName + ">";
        if (a[i].mAttributes != b[i].mAttributes)
            return "attributes of element " + std::to_string(i) + " <" + a[i].mName + "> differ";
    }
    return "";
}

//======================================================================================================================
class FileTester
{
public:
    FileTester(const std::string& file, const std::string& text) : mFile(file), mOriginal(text), mFailures(0) {}

    void Fail(const std::string& what)
    {
        printf("FAIL %s: %s\n", mFile.c_str(), what.c_str());
        ++mFailures;
    }

    /// Checks that tinyxml reads the edited text the same way XmlText does
    void CheckAgainstTinyXml(const XmlText& xml, const char* step)
    {
        bool ok;
        std::vector<SimpleElement> tiny = ParseWithTinyXml(xml.GetText(), ok);
        if (!ok)
        {
            Fail(std::string(step) + ": tinyxml can't read the result");
            return;
        }
        std::string difference = Compare(tiny, FromXmlText(xml));
        if (!difference.empty())
            Fail(std::string(step) + ": " + difference);
    }

    void CheckUnchanged(const XmlText& xml, const char* step)
    {
        if (xml.GetText() != mOriginal)
            Fail(std::string(step) + ": the text isn't back to the original");
    }

    int Run()
    {
        XmlText xml;
        std::string error;
        bool tinyOk;
        std::vector<SimpleElement> tiny = ParseWithTinyXml(mOriginal, tinyOk);
        if (!xml.Parse(mOriginal, error))
        {
            if (tinyOk)
                Fail("XmlText can't read it but tinyxml can: " + error);
            return mFailures;
        }
        if (!tinyOk)
        {
            // Neither can be expected to agree with a file tinyxml rejects
            printf("NOTE %s: tinyxml can't read this file\n", mFile.c_str());
            return mFailures;
        }
        std::string difference = Compare(tiny, FromXmlText(xml));
        if (!difference.empty())
        {
            Fail("reading: " + difference);
            return mFailures;
        }

        // Setting every attribute to its own value changes nothing
        for (int e = 0 ; e != xml.GetNumElements() ; ++e)
        {
            std::vector<XmlText::Attribute> attributes = xml.GetElement(e).mAttributes;
            for (const XmlText::Attribute& a : attributes)
            {
                if (xml.SetAttribute(e, a.mName, a.mValue))
                    Fail("setting " + a.mName + " to its own value changed the text");
            }
        }
        CheckUnchanged(xml, "setting unchanged values");

        // Change a value, then change it back
        for (int e = 0 ; e != xml.GetNumElements() ; ++e)
        {
            if (xml.GetElement(e).mAttributes.empty())
                continue;
            XmlText::Attribute a = xml.GetElement(e).mAttributes[0];
            std::string raw = mOriginal.substr(a.mValueStart, a.mValueEnd - a.mValueStart);
            xml.SetAttribute(e, a.mName, "12.5 & <more>");
            CheckAgainstTinyXml(xml, "changing a value");
            if (*xml.GetElement(e).GetAttribute(a.mName) != "12.5 & <more>")
                Fail("changing a value: it reads back differently");
            xml.SetAttribute(e, a.mName, a.mValue);
            if (raw == XmlText::EncodeEntities(a.mValue, a.mQuote ? a.mQuote : '"') && a.mQuote)
                CheckUnchanged(xml, "changing a value back");
            xml.Parse(mOriginal, error);
        }

        // Add an attribute to each element, then remove it
        for (int e = 0 ; e != xml.GetNumElements() ; ++e)
        {
            xml.SetAttribute(e, "testAttribute", "1");
            CheckAgainstTinyXml(xml, "adding an attribute");
            xml.RemoveAttribute(e, "testAttribute");
            CheckUnchanged(xml, "removing an added attribute");
            xml.Parse(mOriginal, error);
        }

        // Remove each attribute of the first few elements
        for (int e = 0 ; e != xml.GetNumElements() && e < 6 ; ++e)
        {
            std::vector<XmlText::Attribute> attributes = xml.GetElement(e).mAttributes;
            for (const XmlText::Attribute& a : attributes)
            {
                xml.RemoveAttribute(e, a.mName);
                CheckAgainstTinyXml(xml, "removing an attribute");
                if (xml.GetElement(e).GetAttribute(a.mName))
                    Fail("removing " + a.mName + ": it's still there");
                xml.Parse(mOriginal, error);
            }
        }

        // Duplicate and remove every element
        for (int e = 0 ; e != xml.GetNumElements() ; ++e)
        {
            int count = xml.GetNumElements();
            int copy = xml.DuplicateElement(e);
            CheckAgainstTinyXml(xml, "duplicating an element");
            if (copy < 0 || xml.GetElement(copy).mName != xml.GetElement(e).mName)
            {
                Fail("duplicating <" + xml.GetElement(e).mName + "> didn't give a copy");
            }
            else
            {
                xml.RemoveElement(copy);
                CheckAgainstTinyXml(xml, "removing a copied element");
                if (xml.GetNumElements() != count)
                    Fail("removing a copied element: the element count is wrong");
            }
            xml.Parse(mOriginal, error);
        }

        // Add a new element to each element, and at the top level
        for (int e = -1 ; e != xml.GetNumElements() ; ++e)
        {
            int count = xml.GetNumElements();
            int added = xml.AddElement(e, "TestElement", {{"name", "Test"}, {"mass", "0.5"}});
            CheckAgainstTinyXml(xml, "adding an element");
            if (added < 0 || xml.GetElement(added).mName != "TestElement" ||
                xml.GetElement(added).mParent != e || xml.GetNumElements() != count + 1)
            {
                Fail("adding an element: it isn't where it should be");
            }
            else
            {
                xml.RemoveElement(added);
                CheckAgainstTinyXml(xml, "removing an added element");
            }
            xml.Parse(mOriginal, error);
        }

        // Add a new element straight after each element
        for (int e = 0 ; e != xml.GetNumElements() ; ++e)
        {
            int count = xml.GetNumElements();
            int parent = xml.GetElement(e).mParent;
            int added = xml.InsertElementAfter(e, "TestElement", {{"name", "Test"}, {"mass", "0.5"}});
            CheckAgainstTinyXml(xml, "inserting an element");
            std::vector<int> siblings = parent >= 0 ? xml.GetElement(parent).mChildren : xml.GetRoots();
            auto it = std::find(siblings.begin(), siblings.end(), e);
            if (added < 0 || xml.GetElement(added).mName != "TestElement" || xml.GetElement(added).mParent != parent ||
                xml.GetNumElements() != count + 1 || it == siblings.end() || it + 1 == siblings.end() || it[1] != added)
            {
                Fail("inserting an element after <" + xml.GetElement(e).mName + ">: it isn't where it should be");
            }
            else
            {
                xml.RemoveElement(added);
                CheckAgainstTinyXml(xml, "removing an inserted element");
            }
            xml.Parse(mOriginal, error);
        }
        return mFailures;
    }

private:
    std::string mFile;
    std::string mOriginal;
    int mFailures;
};

//======================================================================================================================
bool ReadFile(const std::string& file, std::string& text)
{
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    text = ss.str();
    return true;
}

//======================================================================================================================
/// Writes the file as another program would, and moves its time on, as file times can be coarse
void WriteAsAnotherProgram(const std::filesystem::path& path, const std::string& text)
{
    std::filesystem::file_time_type before = std::filesystem::last_write_time(path);
    {
        std::ofstream out(path, std::ios::binary);
        out << text;
    }
    std::filesystem::last_write_time(path, before + std::chrono::seconds(2));
}

//======================================================================================================================
/// Checks that AeroDocument notices when something else changes the file it has open, and reloads or ignores it.
/// Returns the number of failures.
int TestChangedOnDisk()
{
    namespace fs = std::filesystem;
    int failures = 0;
    auto expect = [&](bool ok, const char* what)
    {
        if (!ok)
        {
            printf("FAIL changes on disk: %s\n", what);
            ++failures;
        }
    };

    std::error_code ec;
    const fs::path folder = fs::temp_directory_path(ec) / "AeroEditorChangedOnDiskTest";
    fs::remove_all(folder, ec);
    fs::create_directories(folder, ec);
    const fs::path file = folder / "Aeroplane.xml";
    std::string original;
    if (!ReadFile("SystemData/Aeroplanes/Jackdaw/Aeroplane.xml", original) ||
        !fs::copy_file("SystemData/Aeroplanes/Jackdaw/Aeroplane.xml", file, ec))
    {
        printf("FAIL changes on disk: couldn't set up the test in %s\n", folder.u8string().c_str());
        return 1;
    }

    AeroDocument document;
    std::string error;
    expect(document.Open(file.u8string(), error), "opening the copy");
    std::vector<std::string> changed;
    expect(!document.CheckChangedOnDisk(changed), "a change reported before anything changed");

    // Another program changes it, and it's reported once
    std::string theirs = original;
    theirs.insert(theirs.find("<Physics>"), "<!-- Changed by another program -->\n");
    WriteAsAnotherProgram(file, theirs);
    expect(document.CheckChangedOnDisk(changed) && changed.size() == 1, "the change wasn't reported");
    expect(!document.CheckChangedOnDisk(changed), "the change was reported twice");

    // Reloading gives their version, which can be undone
    bool reopened = true;
    expect(document.ReloadFromDisk(error, reopened) && !reopened, "reloading");
    expect(document.GetAeroplane().GetText() == theirs, "reloading didn't give the changed version");
    expect(!document.IsModified(), "modified after reloading");
    document.Undo();
    expect(document.GetAeroplane().GetText() == original, "undo didn't go back to the version before reloading");
    document.Redo();

    // Writing it without changing it isn't reported
    WriteAsAnotherProgram(file, theirs);
    expect(!document.CheckChangedOnDisk(changed), "rewriting it unchanged was reported");

    // Ignoring a change leaves the open version, which then shows as changed, and saving puts it back
    std::string theirsAgain = theirs;
    theirsAgain.insert(theirsAgain.find("<Physics>"), "<!-- Changed again -->\n");
    WriteAsAnotherProgram(file, theirsAgain);
    expect(document.CheckChangedOnDisk(changed), "the second change wasn't reported");
    document.IgnoreChangedOnDisk();
    expect(document.GetAeroplane().GetText() == theirs, "ignoring changed what's open");
    expect(document.IsModified(), "not modified after ignoring a change");
    expect(document.Save(error), "saving");
    std::string saved;
    expect(ReadFile(file.u8string(), saved) && saved == theirs, "saving didn't put back the open version");
    expect(!document.CheckChangedOnDisk(changed), "saving was reported as a change by another program");

    document.Close();
    fs::remove_all(folder, ec);
    printf("Tested noticing changes on disk: %d failures\n", failures);
    return failures;
}
}

//======================================================================================================================
int RunXmlTests()
{
    namespace fs = std::filesystem;
    std::vector<std::string> files;
    const char* folders[] = {"SystemData/Aeroplanes", "SystemData/Aerofoils", "SystemSettings/Aeroplane"};
    for (const char* folder : folders)
    {
        std::error_code ec;
        for (fs::recursive_directory_iterator it(folder, ec), end ; it != end ; it.increment(ec))
        {
            if (it->is_regular_file() && it->path().extension() == ".xml")
                files.push_back(it->path().generic_string());
        }
    }
    if (files.empty())
    {
        printf("No files found - run this from the data directory\n");
        return 1;
    }

    int failures = 0;
    for (const std::string& file : files)
    {
        std::string text;
        if (!ReadFile(file, text))
        {
            printf("FAIL %s: can't read it\n", file.c_str());
            ++failures;
            continue;
        }
        failures += FileTester(file, text).Run();
    }
    printf("Tested %d files: %d failures\n", (int) files.size(), failures);
    failures += TestChangedOnDisk();
    return failures == 0 ? 0 : 1;
}

//======================================================================================================================
int ReportProblems()
{
    namespace fs = std::filesystem;
    AeroHelp help;
    if (!help.Load())
    {
        printf("Couldn't find docs/AeroplaneXML.md\n");
        return 1;
    }
    std::vector<std::string> files;
    std::error_code ec;
    for (fs::directory_iterator it("SystemData/Aeroplanes", ec), end ; it != end ; it.increment(ec))
    {
        std::string file = it->path().generic_string() + "/Aeroplane.xml";
        if (fs::exists(file))
            files.push_back(file);
    }
    int total = 0;
    for (const std::string& file : files)
    {
        std::string text, error;
        XmlText xml;
        if (!ReadFile(file, text) || !xml.Parse(text, error))
        {
            printf("%s: can't read it %s\n", file.c_str(), error.c_str());
            continue;
        }
        for (const Problem& problem : FindProblems(xml, help))
        {
            std::string where;
            if (problem.mElement >= 0)
            {
                const XmlText::Element& e = xml.GetElement(problem.mElement);
                const std::string* name = e.GetAttribute("name");
                where = e.mName + (name ? " " + *name : std::string()) + ": ";
            }
            printf("%s: %s%s\n", file.c_str(), where.c_str(), problem.mMessage.c_str());
            ++total;
        }
    }
    printf("%d aeroplanes, %d problems\n", (int) files.size(), total);
    return 0;
}
