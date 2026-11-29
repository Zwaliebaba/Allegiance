#include "pch.h"

//////////////////////////////////////////////////////////////////////////////
//
// The string helpers (NeuronCore/Base/ZString.h), on std::string, which the
// game's strings are now that ZString is gone. The Str* helpers keep the
// semantics of the ZString members they replaced, quirks included; the tests
// named Quirk* pin those, so changing one is a deliberate act.
//
//////////////////////////////////////////////////////////////////////////////

// What ZString guarded, and what guards it now. A string plus a number does
// not compile; += with a number does, and appends one char, so the CI gate's
// clang-tidy bugprone-string-integer-assignment check catches it on the lines
// a change adds. A string does not convert to const char* by itself.
template<class T> concept AppendsInt = requires(T t) { t += 1; };
template<class T> concept AddsIntRight = requires(T t) { t + 1; };
template<class T> concept AddsIntLeft = requires(T t) { 1 + t; };

static_assert(AppendsInt<std::string>, "+= an int compiles: the gate's check, not the type, catches it");
static_assert(!AddsIntRight<std::string>);
static_assert(!AddsIntLeft<std::string>);
static_assert(!std::is_convertible_v<std::string, PCC>);

namespace ZStringTests
{
    TEST_CLASS(Construction)
    {
    public:
        // What ZString's const char* constructor did, for a pointer that can be null
        TEST_METHOD(NullPointerIsEmpty)
        {
            Assert::IsTrue(StrFromNullable(nullptr).empty());
            AreEqualStr("x", StrFromNullable("x"));

            std::string assigned = "x";
            assigned = StrFromNullable(nullptr);
            Assert::IsTrue(assigned.empty());
        }

        TEST_METHOD(PathFromNullIsEmpty)
        {
            Assert::IsTrue(PathString((PCC)nullptr).empty());
        }

        TEST_METHOD(PointerAndLength)
        {
            AreEqualStr("abc", std::string("abcdef", 3));
        }

        TEST_METHOD(AppendsStrings)
        {
            std::string str = "a";
            str += "b";
            str += 'c';
            str += std::string("d");
            AreEqualStr("abcd", str);
            AreEqualStr("abcde", str + "e");
        }
    };

    TEST_CLASS(Numbers)
    {
    public:
        TEST_METHOD(Int)
        {
            AreEqualStr("0", StrFromInt(0));
            AreEqualStr("-42", StrFromInt(-42));
            AreEqualStr("2147483647", StrFromInt(2147483647));
        }

        TEST_METHOD(FloatIsPercentG)
        {
            AreEqualStr("1.5", StrFromFloat(1.5f));
            AreEqualStr("0.1", StrFromFloat(0.1f));
            AreEqualStr("-2", StrFromFloat(-2.0f));
            AreEqualStr("100000", StrFromFloat(100000.0f));
            AreEqualStr("1e+06", StrFromFloat(1000000.0f));
        }

        TEST_METHOD(FloatWithWidthAndPrecision)
        {
            AreEqualStr("  3.14", StrFromFloat(3.14159f, 6, 2));
            AreEqualStr("1", StrFromFloat(1.0f, 0, 0));
        }

        TEST_METHOD(Bool)
        {
            AreEqualStr("true", StrFromBool(true));
            AreEqualStr("false", StrFromBool(false));
        }

        TEST_METHOD(Repeat)
        {
            AreEqualStr("---", StrRepeat('-', 3));
            AreEqualStr("", StrRepeat('-', 0));
            AreEqualStr("", StrRepeat('-', -1));
        }
    };

    TEST_CLASS(Searches)
    {
    public:
        TEST_METHOD(FindChar)
        {
            Assert::AreEqual(2, StrFind("hello", 'l'));
            Assert::AreEqual(3, StrFind("hello", 'l', 3));
            Assert::AreEqual(-1, StrFind("hello", 'z'));
            Assert::AreEqual(-1, StrFind("hello", 'h', 5));
            Assert::AreEqual(-1, StrFind("hello", 'h', -1));
        }

        TEST_METHOD(FindString)
        {
            Assert::AreEqual(6, StrFind("hello world", std::string("world")));
            Assert::AreEqual(-1, StrFind("hello world", std::string("xyz")));
            Assert::AreEqual(0, StrFind("abc", std::string("")));
        }

        TEST_METHOD(FindAny)
        {
            Assert::AreEqual(1, StrFindAny("a,b;c", ";,"));
            Assert::AreEqual(3, StrFindAny("a,b;c", ";,", 2));
            Assert::AreEqual(-1, StrFindAny("abc", "xyz"));
        }

        TEST_METHOD(ReverseFindChar)
        {
            Assert::AreEqual(3, StrReverseFind("a/b/c", '/'));
            Assert::AreEqual(3, StrReverseFind("a/b/c", '/', 2));
            Assert::AreEqual(1, StrReverseFind("a/b/c", '/', 3));
            Assert::AreEqual(-1, StrReverseFind("abc", 'z'));
        }

        TEST_METHOD(ReverseFindAny)
        {
            Assert::AreEqual(3, StrReverseFindAny("a/b\\c", "/\\"));
            Assert::AreEqual(-1, StrReverseFindAny("abc", "/\\"));
        }

        // At index 0 the search starts at the terminator, as ZString's did
        TEST_METHOD(QuirkReverseFindMatchesTerminator)
        {
            Assert::AreEqual(3, StrReverseFind("abc", '\0'));
        }

        // ZString::ReverseFind(const ZString&) searched forwards
        TEST_METHOD(QuirkReverseFindStringSearchesForwards)
        {
            Assert::AreEqual(1, StrReverseFind("abcabc", std::string("bc")));
        }
    };

    TEST_CLASS(Pieces)
    {
    public:
        TEST_METHOD(Left)
        {
            AreEqualStr("he", StrLeft("hello", 2));
            AreEqualStr("", StrLeft("hello", 0));
            AreEqualStr("", StrLeft("hello", -1));
            AreEqualStr("hello", StrLeft("hello", 10));
        }

        TEST_METHOD(Right)
        {
            AreEqualStr("lo", StrRight("hello", 2));
            AreEqualStr("", StrRight("hello", 0));
            AreEqualStr("hello", StrRight("hello", 10));
        }

        TEST_METHOD(Middle)
        {
            AreEqualStr("ell", StrMiddle("hello", 1, 3));
            AreEqualStr("ello", StrMiddle("hello", 1, 10));
            AreEqualStr("", StrMiddle("hello", 5, 1));
            AreEqualStr("", StrMiddle("hello", -1, 2));
            AreEqualStr("", StrMiddle("hello", 0, 0));
        }

        TEST_METHOD(LeftOfAndRightOfCount)
        {
            AreEqualStr("hel", StrLeftOf("hello", 2));
            AreEqualStr("llo", StrRightOf("hello", 2));
            AreEqualStr("", StrLeftOf("hi", 5));
        }

        TEST_METHOD(LeftOfAndRightOfChars)
        {
            AreEqualStr("key", StrLeftOf("key=value", "="));
            AreEqualStr("value", StrRightOf("key=value", "="));
            AreEqualStr("", StrRightOf("key=", "="));
            AreEqualStr("", StrRightOf("novalue", "="));
        }

        // With no match LeftOf gives the delimiter set, as ZString::LeftOf did
        TEST_METHOD(QuirkLeftOfWithoutMatchGivesDelimiters)
        {
            AreEqualStr("=", StrLeftOf("novalue", "="));
        }
    };

    TEST_CLASS(Edits)
    {
    public:
        TEST_METHOD(Case)
        {
            AreEqualStr("mixed 123", StrToLower("MiXeD 123"));
            AreEqualStr("MIXED 123", StrToUpper("MiXeD 123"));
            AreEqualStr("\xC4", StrToLower("\xC4"));    // ASCII only

            char sz[16];
            ZToUpper(sz, "abc");
            AreEqualStr("ABC", sz);
            ZToLower(sz, "ABC");
            AreEqualStr("abc", sz);
        }

        TEST_METHOD(ReplaceRemoveSet)
        {
            std::string str = "a\\b\\c";
            StrReplaceAll(str, "\\", '/');
            AreEqualStr("a/b/c", str);

            StrRemoveAll(str, '/');
            AreEqualStr("abc", str);

            StrSetChar(str, 1, 'X');
            AreEqualStr("aXc", str);
            StrSetChar(str, 3, 'Y');
            StrSetChar(str, -1, 'Y');
            AreEqualStr("aXc", str);
        }

        TEST_METHOD(GetTokenSplitsOnSpaces)
        {
            std::string str = "first second  third";

            AreEqualStr("first", StrGetToken(str));
            AreEqualStr("second  third", str);
            AreEqualStr("second", StrGetToken(str));
            AreEqualStr("third", str);
            AreEqualStr("third", StrGetToken(str));
            AreEqualStr("", str);
            AreEqualStr("", StrGetToken(str));
        }

        TEST_METHOD(GetTokenQuoted)
        {
            std::string str = "\"two words\" rest";

            AreEqualStr("two words", StrGetToken(str));
            AreEqualStr("rest", str);

            // An unterminated quote takes the rest, quote included
            str = "\"open";
            AreEqualStr("\"open", StrGetToken(str));
            AreEqualStr("", str);
        }
    };

    TEST_CLASS(Scramble)
    {
    public:
        TEST_METHOD(RoundTrip)
        {
            std::string str = "secret password";
            std::string scrambled = StrScramble(str, "Mic");

            Assert::AreEqual((int)str.size(), (int)scrambled.size());
            Assert::IsTrue(str != scrambled);
            AreEqualStr("secret password", StrUnscramble(scrambled, "Mic"));
        }

        // The scrambled form is stored and sent, so the tables must not change
        TEST_METHOD(KnownVector)
        {
            AreEqualStr("\xBB\x7D\x15\x1D\x1A\x36\xCC\x0F\x89\x69", StrScramble("Allegiance", "key"));
            AreEqualStr("Allegiance", StrUnscramble("\xBB\x7D\x15\x1D\x1A\x36\xCC\x0F\x89\x69", "key"));
        }
    };
}
