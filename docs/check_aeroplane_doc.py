"""Checks docs/AeroplaneXML.md against the code and the supplied aeroplanes and aerofoils.

Usage:
    python docs/check_aeroplane_doc.py

Reports:
- settings the reference describes that the code never reads (probably a typo in the reference)
- settings the supplied aeroplanes use that aren't described for their element
- settings read in the code for each described element that aren't described
Elements the reference doesn't describe yet are only counted.
Exits with 1 if anything is reported for a described element.
"""

import re
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DOC = ROOT / "docs" / "AeroplaneXML.md"
SOURCE = ROOT / "source" / "PicaSim"
AEROPLANES = ROOT / "data" / "SystemData" / "Aeroplanes"
AEROFOILS = ROOT / "data" / "SystemData" / "Aerofoils"

# The code that reads each element: a file, or the part of a file between two markers. Graphics
# settings for many elements are read in AeroplaneGraphics.cpp.
CODE_FOR_ELEMENT = {
    "Dynamics": [("AeroplanePhysics.cpp", 'FirstChild("Dynamics")', "localInertia")],
    "Wing": [("Wing.cpp", None, None), ("AeroplaneGraphics.cpp", "struct WingData", "void AeroplaneGraphics::Init")],
    "Fuselage": [("Fuselage.cpp", None, None), ("AeroplaneGraphics.cpp", 'Child("Fuselage"', "PropellerEngines")],
    "PropellerEngine": [("PropellerEngine.cpp", None, None), ("AeroplaneGraphics.cpp", "PropellerEngines", 'FirstChild("Geometry")')],
    "JetEngine": [("JetEngine.cpp", None, None)],
    "Wheel": [("Wheel.cpp", None, None)],
    "Shape": [("AeroplanePhysics.cpp", 'FirstChild("Geometry")', "A custom aircraft might have"),
              ("AeroplaneGraphics.cpp", 'FirstChild("Geometry")', "Init Crash Shapes")],
    "CrashShape": [("AeroplanePhysics.cpp", 'FirstChild("CrashShapes")', "mCrashObjects.push_back"),
                   ("AeroplaneGraphics.cpp", 'FirstChild("CrashShapes")', "Load 3DS model")],
    "Gyro": [("Gyro.cpp", None, None)],
    "Accelerometer": [("Accelerometer.cpp", None, None)],
    "ControlSurface": [("AeroplaneGraphics.cpp", 'Child("ControlSurface"', "mControlSurfaces.push_back")],
    "Model": [("AeroplaneGraphics.cpp", 'Child("Model"', "models.push_back"),
              ("Menus/SettingsMenu.cpp", 'Child("Model"', "modelNames.push_back")],
    "AirFlow": [("Aeroplane.cpp", 'Child("AirFlow"', "Optional vario")],
    "Aerofoil": [("AerofoilDefinition.cpp", "AerofoilDefinition::AerofoilDefinition", "if (useData)"),
                 ("AerofoilDefinition.cpp", "Generate the data", "std::sort(dataPoints")],
    "Data": [("AerofoilDefinition.cpp", "if (useData)", "Generate the data")],
}

# Elements in the files that aren't checked: Misc is described without a table (nothing reads it), and
# the only Graphics element with settings is in the TestWing, which isn't released and isn't read.
NOT_CHECKED = {"Misc", "Graphics"}

# Sections whose settings are read in a way this script can't follow (the settings file uses macros)
NOT_IN_CODE_CHECK = {"AeroplaneSettings"}

READ_CALL = re.compile(r'read\w*FromXML\(\s*\w+\s*,\s*"([^"]+)"')
FORMAT_NAME = re.compile(r'"(\w+)%d"')


def expand(name):
    """Expands documented names like positionX/Y/Z and controlPerChannelN into the attribute names."""
    m = re.fullmatch(r"(\w+?)X/Y/Z(/W)?", name)
    if m:
        return [m.group(1) + a for a in ("XYZW" if m.group(2) else "XYZ")]
    m = re.fullmatch(r"(\w+?)R/G/B", name)
    if m:
        return [m.group(1) + a for a in "RGB"]
    if name.endswith("N"):
        return [name[:-1] + str(i) for i in range(7)]  # channels 0 to 6 are read
    return [name]


def documented():
    """Returns ({element: set of attribute names}, set of names described as not used) from the
    reference's tables."""
    result = defaultdict(set)
    unused = set()
    element = None
    for line in DOC.read_text(encoding="utf-8").splitlines():
        m = re.match(r"^## (.*)$", line)
        if m:
            element = m.group(1).split("/")[-1].strip()
            continue
        if element and line.startswith("| `"):
            first = line.split("|")[1]
            names = re.findall(r"`([^`]+)`", first)
            # "a1 to a4" ranges
            r = re.fullmatch(r"\s*`(\w*?)(\d+)` to `\1(\d+)`\s*", first)
            if r:
                names = [r.group(1) + str(i) for i in range(int(r.group(2)), int(r.group(3)) + 1)]
            for n in names:
                result[element].update(expand(n))
                if line.split("|")[4].strip().startswith("Not used"):
                    unused.update(expand(n))
    return result, unused


def code_names(element):
    names = set()
    for file, start, end in CODE_FOR_ELEMENT[element]:
        text = (SOURCE / file).read_text(encoding="utf-8", errors="replace")
        if start:
            a = text.index(start)
            text = text[a:text.index(end, a)]
        names.update(READ_CALL.findall(text))
        names.update(n + "N" for n in FORMAT_NAME.findall(text))
    return names


def all_code_names():
    names = set()
    for path in SOURCE.rglob("*.cpp"):
        text = path.read_text(encoding="utf-8", errors="replace")
        names.update(READ_CALL.findall(text))
        names.update(n + "N" for n in FORMAT_NAME.findall(text))
    return names


def data_names():
    """Returns {element: {attribute: [files]}} from the supplied aeroplanes and aerofoils."""
    result = defaultdict(lambda: defaultdict(list))
    paths = sorted(AEROPLANES.glob("*/Aeroplane.xml")) + sorted(AEROFOILS.glob("*/*.xml"))
    for path in paths:
        text = re.sub(r"(?s)<!--.*?-->", "", path.read_text(encoding="utf-8", errors="replace"))
        for m in re.finditer(r"<([A-Za-z]\w*)\b([^>]*)>", text):
            for attr in re.findall(r"([\w.]+)\s*=", m.group(2)):
                result[m.group(1)][attr].append(path.parent.name if path.name == "Aeroplane.xml" else path.stem)
    return result


def is_read(attr, code):
    """Whether a documented attribute is read by code that reads the given names (allowing for vectors and %d)."""
    if attr in code:
        return True
    if attr[-1] in "XYZWRGB" and attr[:-1] in code:
        return True
    m = re.fullmatch(r"(\w*?)\d+", attr)
    return bool(m and (m.group(1) + "N") in code)


def main():
    doc, unused = documented()
    problems = 0

    code_everywhere = all_code_names()
    for element, attrs in sorted(doc.items()):
        if element in NOT_IN_CODE_CHECK:
            continue
        missing = sorted(a for a in attrs if a not in unused and not is_read(a, code_everywhere))
        if missing:
            problems += len(missing)
            print("%s: described but never read by the code: %s" % (element, ", ".join(missing)))

    for element in sorted(CODE_FOR_ELEMENT):
        attrs = doc.get(element, set())
        undocumented = []
        for name in sorted(code_names(element)):
            if name.endswith("N"):
                ok = any(a.startswith(name[:-1]) for a in attrs)
            else:
                ok = name in attrs or (name + "X") in attrs or (name + "R") in attrs
            if not ok:
                undocumented.append(name)
        if undocumented:
            problems += len(undocumented)
            print("%s: read by the code but not described: %s" % (element, ", ".join(undocumented)))

    for element, attrs in sorted(data_names().items()):
        if element in NOT_CHECKED:
            continue
        if element not in doc:
            print("%s: not described yet (%d settings used by the supplied aeroplanes)" % (element, len(attrs)))
            continue
        for attr, planes in sorted(attrs.items()):
            if attr not in doc[element]:
                problems += 1
                print("%s: %s is used by %s but not described" % (element, attr, ", ".join(sorted(set(planes))[:4])))

    print("No problems found" if problems == 0 else "%d problems found" % problems)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
