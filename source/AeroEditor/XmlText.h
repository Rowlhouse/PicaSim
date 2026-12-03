#ifndef XMLTEXT_H
#define XMLTEXT_H

#include <string>
#include <vector>
#include <utility>

//======================================================================================================================
/// An XML file kept as its original text. Edits change only the text they need to, so saving an unedited file gives
/// an identical file, and an edited one keeps its layout, comments and blank lines.
///
/// Elements are referred to by their index in document order. Edits that add or remove elements change the indices
/// of the elements after them.
class XmlText
{
public:
    struct Attribute
    {
        std::string mName;
        std::string mValue;      ///< With entities decoded
        size_t      mStart;      ///< Start of the name
        size_t      mValueStart; ///< Start of the value text, inside the quotes
        size_t      mValueEnd;   ///< End of the value text, before the closing quote
        size_t      mEnd;        ///< Just after the closing quote
        char        mQuote;      ///< The quote character, or 0 if the value isn't quoted
    };

    struct Element
    {
        std::string mName;
        std::vector<Attribute> mAttributes;
        std::vector<int> mChildren;
        int    mParent;          ///< -1 for elements at the top level
        int    mDepth;
        size_t mStart;           ///< The '<' of the start tag
        size_t mTagEnd;          ///< Just after the start tag's '>'
        size_t mAttributesEnd;   ///< Where the start tag's '/>' or '>' begins
        size_t mContentEnd;      ///< The '<' of the end tag, or mTagEnd for an empty element
        size_t mEnd;             ///< Just after the end tag, or after '/>'
        bool   mSelfClosing;

        /// Returns the attribute's index, or -1
        int FindAttribute(const std::string& name) const;
        /// Returns the attribute's value, or null
        const std::string* GetAttribute(const std::string& name) const;
    };

    /// Replaces the contents with this text. Returns false, with a description of the first problem, if it couldn't
    /// be understood. Problems that tinyxml tolerates, such as unquoted values or mismatched end tags, are accepted.
    bool Parse(const std::string& text, std::string& error);

    const std::string& GetText() const {return mText;}
    const std::vector<Element>& GetElements() const {return mElements;}
    const Element& GetElement(int index) const {return mElements[index];}
    int GetNumElements() const {return (int) mElements.size();}

    /// The elements at the top level, in order
    std::vector<int> GetRoots() const;

    /// Returns the index of the first child of parent (or root, if parent is -1) with this name, or -1
    int FindChild(int parent, const std::string& name) const;

    /// Sets an attribute's value, adding it after the last attribute if it isn't there. Returns false if nothing
    /// changed.
    bool SetAttribute(int element, const std::string& name, const std::string& value);

    /// Removes an attribute, along with the space before it, so a line of its own goes too. Returns false if it
    /// wasn't there.
    bool RemoveAttribute(int element, const std::string& name);

    /// Inserts a copy of an element's text straight after it, and returns the index of the copy
    int DuplicateElement(int element);

    typedef std::vector<std::pair<std::string, std::string>> AttributeValues;

    /// Adds a new element as the last child of parent (or at the end, if parent is -1), laid out like the supplied
    /// files with one attribute per line, and returns its index
    int AddElement(int parent, const std::string& name, const AttributeValues& attributes);

    /// Adds a new element straight after sibling, at the same indent, and returns its index
    int InsertElementAfter(int sibling, const std::string& name, const AttributeValues& attributes);

    /// Removes an element and everything in it, along with its lines
    bool RemoveElement(int element);

    static std::string DecodeEntities(const std::string& text);
    static std::string EncodeEntities(const std::string& text, char quote);

private:
    /// Replaces part of the text and parses it again
    void Replace(size_t start, size_t end, const std::string& replacement);

    /// The text of a new element, laid out like the supplied files with one attribute per line
    std::string MakeElementText(const std::string& indent, const std::string& name,
        const AttributeValues& attributes) const;
    std::string LineIndent(size_t pos) const;
    size_t LineStart(size_t pos) const;
    /// Just after the newline that ends the line containing pos (or the end of the text)
    size_t NextLineStart(size_t pos) const;
    bool OnlySpaceBefore(size_t pos) const;
    bool OnlySpaceAfter(size_t pos) const;

    std::string mText;
    std::string mNewline;
    std::vector<Element> mElements;
};

#endif
