#ifndef AEROEDITOR_TESTS_H
#define AEROEDITOR_TESTS_H

/// Checks XmlText against tinyxml on every supplied aeroplane, aerofoil and aeroplane settings file, including after
/// edits. Run from the data directory. Returns 0 if everything passes.
int RunXmlTests();

/// Lists the problems Validation finds in every supplied aeroplane. Run from the data directory.
int ReportProblems();

#endif
