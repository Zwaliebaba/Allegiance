
#ifndef _ZString_H_
#define _ZString_H_

typedef const char* PCC;

#include <string>

//
// The game's strings are std::string. ZString, the class they once were, is
// gone (MODERNIZATION.md, "Library cleanup"); what it guarded now has other
// guards: a const char* that can be null becomes a string through
// StrFromNullable (below), and std::string's += with an int, which appends one
// char, is caught by the CI gate's bugprone-string-integer-assignment check.
//

//////////////////////////////////////////////////////////////////////////////
//
// FilenameString
//
//////////////////////////////////////////////////////////////////////////////

class FilenameString;
class PathString;
class URLString;

class FilenameString : public std::string {
protected:
    FilenameString(const std::string& _name) : std::string(_name)
    {
    }

    friend PathString;

public:
    FilenameString() : std::string() {}

    std::string GetExtension() const;
    std::string GetName() const;
};

//////////////////////////////////////////////////////////////////////////////
//
// PathString
//
//////////////////////////////////////////////////////////////////////////////

class PathString : public std::string {
public:
    PathString() : std::string() {}
    PathString(PCC _path);    // null gives the empty path
    PathString(const std::string& _path) : std::string(_path) {}

    static PathString GetCurrentDirectory();
    static PathString GetModulePath();

    PathString operator+(const PathString&) const;
    PathString operator+(PCC pcc) const { return *this + PathString(pcc); }   // a path join, not std::string's +

    FilenameString GetFilename()  const;
    std::string    GetExtension() const;
    std::string    GetName()      const;
    PathString     GetDirectory() const;
    PathString     GetDrive()     const;
};

//////////////////////////////////////////////////////////////////////////////
//
// URLString
//
//////////////////////////////////////////////////////////////////////////////

class URLString : public std::string {
public:
    URLString() : std::string() {}
    URLString(const PathString& _path) : std::string("file://" + _path) {}
};

//////////////////////////////////////////////////////////////////////////////
//
// Fast encryption functions (separated from ZString to prevent heap 
// fragmentation in the lobby).
//
//////////////////////////////////////////////////////////////////////////////

//////////////////////////////////////////////////////////////////////////////
//
// ZString's own operations as free functions, which keep their exact
// semantics (int indices, -1 for not found, the quirks noted below) and work
// the same once ZString is std::string
//
//////////////////////////////////////////////////////////////////////////////

// The text, or the empty string for a null pointer: what ZString's const char*
// constructor does, for the places a pointer can be null (network fields read
// with FM_VAR_REF, optional names, Win32 results), so they stay safe as
// std::string, whose constructor from a null pointer is undefined
inline std::string StrFromNullable(const char* _text)
{
  return _text ? std::string(_text) : std::string();
}

// Numbers: decimal (itoa), "%g", "%<total>.<precision>f", "true"/"false"
std::string StrFromInt(int value);
std::string StrFromFloat(float value);
std::string StrFromFloat(float value, int total, int precision);
std::string StrFromBool(bool value);

// length copies of ch (ZString(ch, length); std::string's order is the reverse)
std::string StrRepeat(char ch, int length);

// Searches: the index, or -1
int StrFind(const std::string& str, char ch, int index = 0);
int StrFind(const std::string& str, const std::string& strFind);
int StrFindAny(const std::string& str, const std::string& strChars, int index = 0);
// Backwards, starting `index` characters before the end (at the terminator
// for 0)
int StrReverseFind(const std::string& str, char ch, int index = 0);
int StrReverseFindAny(const std::string& str, const std::string& strChars, int index = 0);
// Searches forwards: ZString::ReverseFind(const ZString&) always did
int StrReverseFind(const std::string& str, const std::string& strFind);

// Pieces, by count (unchecked, as before: callers keep them in range)
std::string StrLeft(const std::string& str, int count);
std::string StrRight(const std::string& str, int count);
std::string StrMiddle(const std::string& str, int index, int count);
// All but the last / first `count` characters
std::string StrLeftOf(const std::string& str, int count);
std::string StrRightOf(const std::string& str, int count);
// Before / after the first of strChars; with none, LeftOf gives strChars
// itself (sic) and RightOf the empty string
std::string StrLeftOf(const std::string& str, const std::string& strChars);
std::string StrRightOf(const std::string& str, const std::string& strChars);

// ASCII case
std::string StrToLower(const std::string& str);
std::string StrToUpper(const std::string& str);

std::string StrScramble(const std::string& str, const std::string& strKey);
std::string StrUnscramble(const std::string& str, const std::string& strKey);

// In place: each of strChars becomes ch; every ch is removed; one character
// (ignored past the end); the first token (quoted, or up to a space) is
// removed and returned
void    StrReplaceAll(std::string& str, const std::string& strChars, char ch);
void    StrRemoveAll(std::string& str, char ch);
void    StrSetChar(std::string& str, int index, char ch);
std::string StrGetToken(std::string& str);

void ZScramble(char* szDest, PCC szSource, PCC szKey);
void ZUnscramble(char* szDest, PCC szSource, PCC szKey);

void ZToUpper(char* szDest, PCC szSource);
void ZToLower(char* szDest, PCC szSource);

#endif
