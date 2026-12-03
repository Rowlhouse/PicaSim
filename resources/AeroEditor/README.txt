Files that only AeroEditor uses. They're copied next to the AeroEditor program when it's built, into a folder
called AeroEditorResources, rather than going in data/ (which is packaged into the mobile apps).

FontSemibold.ttf
    Source Sans 3 Semibold, version 3.052R, unchanged, from https://github.com/adobe-fonts/source-sans
    Licensed under the SIL Open Font License 1.1 (see FontSemibold-LICENSE.md). The regular weight that PicaSim
    uses is data/Fonts/FontRegular.ttf.

Icons.ttf
    The Lucide icon font, version 1.86.0, unchanged, from https://github.com/lucide-icons/lucide
    Licensed under the ISC License (see Icons-LICENSE.txt). The icons used are listed in
    source/AeroEditor/Icons.h, by their Lucide names.

PartIcons.ttf
    Icons for the parts of an aeroplane (wings, fuselages, engines and so on), drawn for AeroEditor and covered by
    PicaSim's own licence. They're drawn in resources/make_part_icons.py, which makes this font and
    source/AeroEditor/PartIcons.h, so change the icons there and run it again.
