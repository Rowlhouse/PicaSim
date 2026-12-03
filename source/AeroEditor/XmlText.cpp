#include "XmlText.h"

#include <cstdlib>

namespace
{
//======================================================================================================================
bool IsSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

//======================================================================================================================
bool IsNameEnd(char c)
{
    return IsSpace(c) || c == '/' || c == '>' || c == '=';
}

//======================================================================================================================
bool StartsWith(const std::string& text, size_t pos, const char* prefix)
{
    return text.compare(pos, std::char_traits<char>::length(prefix), prefix) == 0;
}

//======================================================================================================================
bool IsBlank(const std::string& text, size_t start, size_t end)
{
    for (size_t i = start ; i < end ; ++i)
    {
        if (!IsSpace(text[i]))
            return false;
    }
    return true;
}
}

//======================================================================================================================
int XmlText::Element::FindAttribute(const std::string& name) const
{
    for (size_t i = 0 ; i != mAttributes.size() ; ++i)
    {
        if (mAttributes[i].mName == name)
            return (int) i;
    }
    return -1;
}

//======================================================================================================================
const std::string* XmlText::Element::GetAttribute(const std::string& name) const
{
    int i = FindAttribute(name);
    return i < 0 ? nullptr : &mAttributes[i].mValue;
}

//======================================================================================================================
bool XmlText::Parse(const std::string& text, std::string& error)
{
    mText = text;
    mElements.clear();
    mNewline = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    error.clear();

    std::vector<int> open;
    const size_t n = mText.size();
    size_t i = 0;
    while (i < n)
    {
        size_t lt = mText.find('<', i);
        if (lt == std::string::npos)
            break;

        // Things that aren't elements
        const char* skipEnd = nullptr;
        if (StartsWith(mText, lt, "<!--"))
            skipEnd = "-->";
        else if (StartsWith(mText, lt, "<![CDATA["))
            skipEnd = "]]>";
        else if (StartsWith(mText, lt, "<?"))
            skipEnd = "?>";
        else if (StartsWith(mText, lt, "<!"))
            skipEnd = ">";
        if (skipEnd)
        {
            size_t end = mText.find(skipEnd, lt + 2);
            if (end == std::string::npos)
            {
                error = "Something starting at character " + std::to_string(lt) + " isn't closed";
                return false;
            }
            i = end + std::char_traits<char>::length(skipEnd);
            continue;
        }

        // End tags close the most recent open element with the same name, and any inside it
        if (StartsWith(mText, lt, "</"))
        {
            size_t p = lt + 2;
            size_t nameStart = p;
            while (p < n && !IsNameEnd(mText[p]))
                ++p;
            std::string name = mText.substr(nameStart, p - nameStart);
            size_t gt = mText.find('>', p);
            if (gt == std::string::npos)
            {
                error = "The end tag </" + name + "> isn't closed";
                return false;
            }
            for (int k = (int) open.size() - 1 ; k >= 0 ; --k)
            {
                if (mElements[open[k]].mName == name)
                {
                    while ((int) open.size() > k + 1)
                    {
                        Element& unclosed = mElements[open.back()];
                        unclosed.mContentEnd = lt;
                        unclosed.mEnd = lt;
                        open.pop_back();
                    }
                    Element& element = mElements[open.back()];
                    element.mContentEnd = lt;
                    element.mEnd = gt + 1;
                    open.pop_back();
                    break;
                }
            }
            i = gt + 1;
            continue;
        }

        // A start tag
        Element element;
        element.mStart = lt;
        element.mParent = open.empty() ? -1 : open.back();
        element.mDepth = (int) open.size();
        element.mSelfClosing = false;
        size_t p = lt + 1;
        while (p < n && !IsNameEnd(mText[p]))
            ++p;
        element.mName = mText.substr(lt + 1, p - lt - 1);
        if (element.mName.empty())
        {
            error = "There's a '<' without a name at character " + std::to_string(lt);
            return false;
        }

        for (;;)
        {
            while (p < n && IsSpace(mText[p]))
                ++p;
            if (p >= n)
            {
                error = "The tag <" + element.mName + "> isn't closed";
                return false;
            }
            if (mText[p] == '/' && p + 1 < n && mText[p + 1] == '>')
            {
                element.mSelfClosing = true;
                element.mAttributesEnd = p;
                element.mTagEnd = p + 2;
                break;
            }
            if (mText[p] == '>')
            {
                element.mAttributesEnd = p;
                element.mTagEnd = p + 1;
                break;
            }

            Attribute attribute;
            attribute.mStart = p;
            while (p < n && !IsNameEnd(mText[p]))
                ++p;
            attribute.mName = mText.substr(attribute.mStart, p - attribute.mStart);
            if (attribute.mName.empty())
            {
                // A stray character such as '/' - skip it, as tinyxml would
                ++p;
                continue;
            }
            while (p < n && IsSpace(mText[p]))
                ++p;
            if (p < n && mText[p] == '=')
            {
                ++p;
                while (p < n && IsSpace(mText[p]))
                    ++p;
                if (p < n && (mText[p] == '"' || mText[p] == '\''))
                {
                    attribute.mQuote = mText[p];
                    attribute.mValueStart = p + 1;
                    size_t q = mText.find(attribute.mQuote, p + 1);
                    if (q == std::string::npos)
                    {
                        error = "The value of " + attribute.mName + " in <" + element.mName + "> isn't closed";
                        return false;
                    }
                    attribute.mValueEnd = q;
                    attribute.mEnd = q + 1;
                }
                else
                {
                    attribute.mQuote = 0;
                    attribute.mValueStart = p;
                    while (p < n && !IsSpace(mText[p]) && mText[p] != '>' &&
                        !(mText[p] == '/' && p + 1 < n && mText[p + 1] == '>'))
                        ++p;
                    attribute.mValueEnd = p;
                    attribute.mEnd = p;
                }
            }
            else
            {
                attribute.mQuote = 0;
                attribute.mValueStart = attribute.mValueEnd = attribute.mEnd = p;
            }
            attribute.mValue = DecodeEntities(
                mText.substr(attribute.mValueStart, attribute.mValueEnd - attribute.mValueStart));
            p = attribute.mEnd;
            element.mAttributes.push_back(attribute);
        }

        if (element.mSelfClosing)
        {
            element.mContentEnd = element.mTagEnd;
            element.mEnd = element.mTagEnd;
        }

        int index = (int) mElements.size();
        if (element.mParent >= 0)
            mElements[element.mParent].mChildren.push_back(index);
        bool selfClosing = element.mSelfClosing;
        i = element.mTagEnd;
        mElements.push_back(element);
        if (!selfClosing)
            open.push_back(index);
    }

    if (!open.empty())
    {
        error = "The element <" + mElements[open.back()].mName + "> isn't closed";
        return false;
    }
    return true;
}

//======================================================================================================================
std::vector<int> XmlText::GetRoots() const
{
    std::vector<int> roots;
    for (size_t i = 0 ; i != mElements.size() ; ++i)
    {
        if (mElements[i].mParent < 0)
            roots.push_back((int) i);
    }
    return roots;
}

//======================================================================================================================
int XmlText::FindChild(int parent, const std::string& name) const
{
    if (parent < 0)
    {
        for (int root : GetRoots())
        {
            if (mElements[root].mName == name)
                return root;
        }
        return -1;
    }
    for (int child : mElements[parent].mChildren)
    {
        if (mElements[child].mName == name)
            return child;
    }
    return -1;
}

//======================================================================================================================
bool XmlText::SetAttribute(int elementIndex, const std::string& name, const std::string& value)
{
    const Element& element = mElements[elementIndex];
    int a = element.FindAttribute(name);
    if (a >= 0)
    {
        const Attribute& attribute = element.mAttributes[a];
        if (attribute.mValue == value)
            return false;
        if (attribute.mQuote)
        {
            Replace(attribute.mValueStart, attribute.mValueEnd, EncodeEntities(value, attribute.mQuote));
        }
        else
        {
            Replace(attribute.mValueStart, attribute.mValueEnd, "\"" + EncodeEntities(value, '"') + "\"");
        }
        return true;
    }

    std::string newAttribute = name + "=\"" + EncodeEntities(value, '"') + "\"";
    if (!element.mAttributes.empty())
    {
        const Attribute& last = element.mAttributes.back();
        if (LineStart(last.mStart) != LineStart(element.mStart))
            Replace(last.mEnd, last.mEnd, mNewline + LineIndent(last.mStart) + newAttribute);
        else
            Replace(last.mEnd, last.mEnd, " " + newAttribute);
    }
    else
    {
        size_t afterName = element.mStart + 1 + element.mName.size();
        Replace(afterName, afterName, " " + newAttribute);
    }
    return true;
}

//======================================================================================================================
bool XmlText::RemoveAttribute(int elementIndex, const std::string& name)
{
    const Element& element = mElements[elementIndex];
    int a = element.FindAttribute(name);
    if (a < 0)
        return false;
    // Remove it along with the space before it, back to the end of the previous attribute (or the name). That
    // removes its line if it's on its own line, and leaves whatever follows it.
    size_t previousEnd = a > 0 ? element.mAttributes[a - 1].mEnd : element.mStart + 1 + element.mName.size();
    Replace(previousEnd, element.mAttributes[a].mEnd, "");
    return true;
}

//======================================================================================================================
int XmlText::DuplicateElement(int elementIndex)
{
    const Element& element = mElements[elementIndex];
    bool wholeLines = OnlySpaceBefore(element.mStart) && OnlySpaceAfter(element.mEnd);
    size_t start = wholeLines ? LineStart(element.mStart) : element.mStart;
    size_t end = wholeLines ? NextLineStart(element.mEnd) : element.mEnd;
    std::string chunk = mText.substr(start, end - start);

    std::string insertion;
    size_t copyStart;
    if (wholeLines)
    {
        std::string prefix = mNewline;
        if (end == mText.size() && (chunk.empty() || chunk.back() != '\n'))
            prefix += mNewline;
        insertion = prefix + chunk;
        copyStart = end + prefix.size() + (element.mStart - start);
    }
    else
    {
        insertion = " " + chunk;
        copyStart = end + 1;
    }
    Replace(end, end, insertion);
    for (size_t i = 0 ; i != mElements.size() ; ++i)
    {
        if (mElements[i].mStart == copyStart)
            return (int) i;
    }
    return -1;
}

//======================================================================================================================
int XmlText::AddElement(int parent, const std::string& name, const AttributeValues& attributes)
{
    std::string indent;
    if (parent >= 0)
    {
        const Element& p = mElements[parent];
        if (!p.mChildren.empty())
            indent = LineIndent(mElements[p.mChildren.back()].mStart);
        else
            indent = LineIndent(p.mStart) + "  ";
    }

    std::string elementText = MakeElementText(indent, name, attributes);

    size_t insertAt;
    std::string insertion;
    if (parent < 0)
    {
        insertAt = mText.size();
        if (!mText.empty() && mText.back() != '\n')
            insertion += mNewline;
        if (!mText.empty())
            insertion += mNewline;
        insertion += elementText + mNewline;
    }
    else
    {
        const Element& p = mElements[parent];
        if (p.mSelfClosing)
        {
            // <Name ... /> becomes <Name ...> with the new element inside, and an end tag
            insertAt = p.mAttributesEnd;
            std::string closing = mNewline + LineIndent(p.mStart) + "</" + p.mName + ">";
            insertion = ">" + mNewline + elementText + closing;
            size_t elementStart = insertAt + 1 + mNewline.size() + indent.size();
            Replace(p.mAttributesEnd, p.mEnd, insertion);
            for (size_t i = 0 ; i != mElements.size() ; ++i)
            {
                if (mElements[i].mStart == elementStart)
                    return (int) i;
            }
            return -1;
        }
        if (OnlySpaceBefore(p.mContentEnd))
        {
            insertAt = LineStart(p.mContentEnd);
            if (!p.mChildren.empty())
                insertion += mNewline;
            insertion += elementText + mNewline;
        }
        else
        {
            insertAt = p.mContentEnd;
            insertion = mNewline + elementText + mNewline + LineIndent(p.mStart);
        }
    }

    size_t elementStart = insertAt + insertion.find('<');
    Replace(insertAt, insertAt, insertion);
    for (size_t i = 0 ; i != mElements.size() ; ++i)
    {
        if (mElements[i].mStart == elementStart)
            return (int) i;
    }
    return -1;
}

//======================================================================================================================
std::string XmlText::MakeElementText(const std::string& indent, const std::string& name,
    const AttributeValues& attributes) const
{
    std::string elementText = indent + "<" + name;
    if (attributes.empty())
        return elementText + " />";
    for (const auto& attribute : attributes)
        elementText += mNewline + indent + "  " + attribute.first + "=\"" + EncodeEntities(attribute.second, '"') + "\"";
    return elementText + mNewline + indent + "/>";
}

//======================================================================================================================
int XmlText::InsertElementAfter(int sibling, const std::string& name, const AttributeValues& attributes)
{
    const Element& s = mElements[sibling];
    std::string elementText = MakeElementText(LineIndent(s.mStart), name, attributes);
    size_t insertAt;
    std::string insertion;
    if (OnlySpaceBefore(s.mStart) && OnlySpaceAfter(s.mEnd))
    {
        // On lines of its own, after a blank line
        insertAt = NextLineStart(s.mEnd);
        if (insertAt == mText.size() && (mText.empty() || mText.back() != '\n'))
            insertion += mNewline;
        insertion += mNewline + elementText + mNewline;
    }
    else
    {
        insertAt = s.mEnd;
        insertion = " " + elementText;
    }
    size_t elementStart = insertAt + insertion.find('<');
    Replace(insertAt, insertAt, insertion);
    for (size_t i = 0 ; i != mElements.size() ; ++i)
    {
        if (mElements[i].mStart == elementStart)
            return (int) i;
    }
    return -1;
}

//======================================================================================================================
bool XmlText::RemoveElement(int elementIndex)
{
    const Element& element = mElements[elementIndex];
    bool wholeLines = OnlySpaceBefore(element.mStart) && OnlySpaceAfter(element.mEnd);
    size_t start = wholeLines ? LineStart(element.mStart) : element.mStart;
    size_t end = wholeLines ? NextLineStart(element.mEnd) : element.mEnd;
    if (wholeLines && start > 0)
    {
        // Don't leave two blank lines where there was one either side
        size_t previousLine = LineStart(start - 1);
        size_t nextLineEnd = NextLineStart(end);
        if (end < mText.size() && IsBlank(mText, previousLine, start) && IsBlank(mText, end, nextLineEnd))
            end = nextLineEnd;
    }
    Replace(start, end, "");
    return true;
}

//======================================================================================================================
void XmlText::Replace(size_t start, size_t end, const std::string& replacement)
{
    std::string text = mText;
    text.replace(start, end - start, replacement);
    std::string error;
    Parse(text, error);
}

//======================================================================================================================
size_t XmlText::LineStart(size_t pos) const
{
    while (pos > 0 && mText[pos - 1] != '\n')
        --pos;
    return pos;
}

//======================================================================================================================
size_t XmlText::NextLineStart(size_t pos) const
{
    size_t newline = mText.find('\n', pos);
    return newline == std::string::npos ? mText.size() : newline + 1;
}

//======================================================================================================================
std::string XmlText::LineIndent(size_t pos) const
{
    size_t start = LineStart(pos);
    size_t end = start;
    while (end < mText.size() && (mText[end] == ' ' || mText[end] == '\t'))
        ++end;
    return mText.substr(start, end - start);
}

//======================================================================================================================
bool XmlText::OnlySpaceBefore(size_t pos) const
{
    for (size_t i = LineStart(pos) ; i < pos ; ++i)
    {
        if (mText[i] != ' ' && mText[i] != '\t')
            return false;
    }
    return true;
}

//======================================================================================================================
bool XmlText::OnlySpaceAfter(size_t pos) const
{
    for (size_t i = pos ; i < mText.size() && mText[i] != '\n' ; ++i)
    {
        if (mText[i] != ' ' && mText[i] != '\t' && mText[i] != '\r')
            return false;
    }
    return true;
}

//======================================================================================================================
std::string XmlText::DecodeEntities(const std::string& text)
{
    if (text.find('&') == std::string::npos)
        return text;
    std::string result;
    for (size_t i = 0 ; i < text.size() ; ++i)
    {
        if (text[i] == '&')
        {
            size_t semicolon = text.find(';', i);
            if (semicolon != std::string::npos && semicolon - i <= 8)
            {
                std::string entity = text.substr(i + 1, semicolon - i - 1);
                char c = 0;
                if (entity == "amp") c = '&';
                else if (entity == "lt") c = '<';
                else if (entity == "gt") c = '>';
                else if (entity == "quot") c = '"';
                else if (entity == "apos") c = '\'';
                else if (entity.size() > 1 && entity[0] == '#')
                {
                    long code = entity[1] == 'x' ? strtol(entity.c_str() + 2, nullptr, 16)
                                                 : strtol(entity.c_str() + 1, nullptr, 10);
                    if (code > 0 && code < 128)
                        c = (char) code;
                }
                if (c)
                {
                    result += c;
                    i = semicolon;
                    continue;
                }
            }
        }
        result += text[i];
    }
    return result;
}

//======================================================================================================================
std::string XmlText::EncodeEntities(const std::string& text, char quote)
{
    std::string result;
    for (char c : text)
    {
        if (c == '&')
            result += "&amp;";
        else if (c == '<')
            result += "&lt;";
        else if (c == quote)
            result += quote == '"' ? "&quot;" : "&apos;";
        else
            result += c;
    }
    return result;
}
