#include "pch.h"

//////////////////////////////////////////////////////////////////////////////
//
// MDL Types
//
//
// bits, integer, short, char, etc
// String
// TRef<Type>
// TRef<IObjectList> [Type]
// struct
//
//////////////////////////////////////////////////////////////////////////////

//
// ZStrings in an MDL object's zeroed member buffer: constructed in place
// when the member is read (each is read once), destroyed explicitly.
// construct_at, since debug builds #define new (zlib/Alloc.h)
//

class StringMDLType : public MDLType {
private:
public:
    int GetSize() override
    {
        return sizeof(std::string);
    }

    int GetAlignment() override
    {
        return alignof(std::string);
    }

    void Destruct(BYTE*& pbyte) override
    {
        std::destroy_at((std::string*)pbyte);
        pbyte += sizeof(std::string);
    }

    void StackRead(BYTE*& pbyte, ObjectStack& stack) override
    {
        TRef<StringValue> pstring; CastTo(pstring, (IObject*)stack.Pop());

        std::construct_at((std::string*)pbyte, pstring->GetValue());
        pbyte += sizeof(std::string);
    }

    void Read(BYTE*& pbyte, IBinaryReaderSite* psite, ObjectStack& stack) override
    {
        std::construct_at((std::string*)pbyte, psite->GetString());
        pbyte += sizeof(std::string);
    }

    std::string GetCPPType() override
    {
        return "ZString";
    }

    std::string GetHungarianPrefix() override
    {
        return "str";
    }
};

TRef<MDLType> CreateStringMDLType()
{
    return new StringMDLType();
}

//////////////////////////////////////////////////////////////////////////////
//
// 
//
//////////////////////////////////////////////////////////////////////////////

class PointerMDLType : public MDLType {
private:
    TRef<MDLType> m_ptype;

public:
    PointerMDLType(MDLType* ptype) :
        m_ptype(ptype)
    {
    }

    int GetSize() override
    {
        return sizeof(TRef<IObject>);
    }

    int GetAlignment() override
    {
        return alignof(TRef<IObject>);
    }

    void Destruct(BYTE*& pbyte) override
    {
        *(TRef<IObject>*)pbyte = nullptr;
        pbyte += sizeof(TRef<IObject>);
    }

    void StackRead(BYTE*& pbyte, ObjectStack& stack) override
    {
        TRef<IObject> pobject = stack.Pop();

        *(TRef<IObject>*)pbyte = pobject;
        pbyte += sizeof(TRef<IObject>);
    }

    void Read(BYTE*& pbyte, IBinaryReaderSite* psite, ObjectStack& stack) override
    {
        TRef<IObject> pobject = stack.Pop();

        *(TRef<IObject>*)pbyte = pobject;
        pbyte += sizeof(TRef<IObject>);
    }

    std::string GetCPPType() override
    {
        return "TRef< " + m_ptype->GetCPPType() + " >";
    }

    std::string GetHungarianPrefix() override
    {
        return "p";
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// 
//
//////////////////////////////////////////////////////////////////////////////

class ListMDLType : public MDLType {
private:
    TRef<MDLType> m_ptype;

public:
    ListMDLType(MDLType* ptype) :
        m_ptype(ptype)
    {
    }

    int GetSize() override
    {
        return sizeof(TRef<IObjectList>);
    }

    int GetAlignment() override
    {
        return alignof(TRef<IObjectList>);
    }

    void Destruct(BYTE*& pbyte) override
    {
        *(TRef<IObjectList>*)pbyte = nullptr;
        pbyte += sizeof(TRef<IObjectList>);
    }

    void StackRead(BYTE*& pbyte, ObjectStack& stack) override
    {
        TRef<IObjectList> plist; CastTo(plist, (IObject*)stack.Pop());

        *(TRef<IObjectList>*)pbyte = plist;
        pbyte += sizeof(TRef<IObjectList>);
    }

    void Read(BYTE*& pbyte, IBinaryReaderSite* psite, ObjectStack& stack) override
    {
        TRef<IObjectList> plist; CastTo(plist, (IObject*)stack.Pop());

        *(TRef<IObjectList>*)pbyte = plist;
        pbyte += sizeof(TRef<IObjectList>);
    }

    std::string GetCPPType() override
    {
        return "TRef<IObjectList>";
    }

    std::string GetHungarianPrefix() override
    {
        return "list";
    }
};

//////////////////////////////////////////////////////////////////////////////
//
//
//
//////////////////////////////////////////////////////////////////////////////

class IObjectMDLType : public MDLType {
private:
    std::string m_strType;
    std::string m_strPrefix;

public:
    IObjectMDLType(const std::string& strType, const std::string& strPrefix) :
        m_strType(strType),
        m_strPrefix(strPrefix)
    {
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // MDLType methods
    //
    //////////////////////////////////////////////////////////////////////////////

    int GetSize() override
    {
        ZUnimplemented();
        return 0;
    }

    int GetAlignment() override
    {
        ZUnimplemented();
        return 1;
    }

    bool IsStruct() override
    {
        return true;
    }

    void Destruct(BYTE*& pbyte) override
    {
        ZUnimplemented();
    }

    void StackRead(BYTE*& pbyte, ObjectStack& stack) override
    {
        ZUnimplemented();
    }

    void Read(BYTE*& pbyte, IBinaryReaderSite* psite, ObjectStack& stack) override
    {
        ZUnimplemented();
    }

    std::string GetCPPType() override
    {
        return m_strType;
    }

    std::string GetHungarianPrefix() override
    {
        return m_strPrefix;
    }
};

TRef<MDLType> CreateIObjectMDLType(const std::string& strType, const std::string& strPrefix)
{
    return new IObjectMDLType(strType, strPrefix);
}

//////////////////////////////////////////////////////////////////////////////
//
// 
//
//////////////////////////////////////////////////////////////////////////////

class StructMDLType : public MDLType {
private:
    class MemberData {
    public:
        std::string       m_str;
        TRef<MDLType> m_ptype;
    };
    typedef std::vector<MemberData> MemberDataList;

    MemberDataList m_list;
    std::string        m_strName;
    std::string        m_strParent;

    // offset rounded up to a multiple of align (a power of two)
    static int AlignOffset(int offset, int align)
    {
        return (offset + align - 1) & ~(align - 1);
    }

    // Moves pbyte to the offset from pbase (the start of the struct) where a
    // member of type ptype goes.
    static void AlignPointer(BYTE* pbase, BYTE*& pbyte, MDLType* ptype)
    {
        pbyte = pbase + AlignOffset((int)(pbyte - pbase), ptype->GetAlignment());
    }

public:
    StructMDLType(const std::string& strName, const std::string& strParent) :
        m_strName(strName),
        m_strParent(strParent)
    {
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // StructMDLType methods
    //
    //////////////////////////////////////////////////////////////////////////////

    void AddMember(const std::string& str, MDLType* ptype)
    {
        m_list.emplace_back();
        m_list.back().m_str   = str;
        m_list.back().m_ptype = ptype;
    }

    std::string GetCPPString(const std::string& strIdentifier)
    {
        //
        // The members are declared as a C++ struct, Data, so the compiler works out
        // their offsets for the platform being built. They are the offsets this type
        // uses at run time (AlignPointer), on Win32 and on x64:
        //
        //    struct Data {
        //        float m_char;
        //    };
        //
        //    Data& GetData() { return *(Data*)GetDataPointer(); }
        //
        //    float& GetChar() { return GetData().m_char; }
        //

        std::string str =
            "class " + strIdentifier + " : public " + m_strParent + " {\n"
            "public:\n";

        if (!m_list.empty()) {
            std::string strData = "    struct Data {\n";
            std::string strGets;

            auto iter = m_list.begin();

            while (iter != m_list.end()) {
                MemberData& data = *iter;

                std::string strType   = data.m_ptype->GetCPPType();
                std::string strMember = "m_" + data.m_str;
                std::string strName   = StrToUpper(StrLeft(data.m_str, 1)) + StrRightOf(data.m_str, 1);

                strData += "        " + strType + " " + strMember + ";\n";

                strGets +=
                      "    "
                    + strType
                    + "& Get"
                    + strName
                    + "() { return GetData()."
                    + strMember
                    + "; }\n";

                ++iter;
            }

            str +=
                  strData
                + "    };\n"
                  "\n"
                  "    Data& GetData() { return *(Data*)GetDataPointer(); }\n"
                  "\n"
                + strGets;
        }

        str += "};\n";

        return str;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // MDLType methods
    //
    //////////////////////////////////////////////////////////////////////////////

    int GetSize() override
    {
        int offset = 0;

        auto iter = m_list.begin();

        while (iter != m_list.end()) {
            MemberData& data = *iter;

            offset = AlignOffset(offset, data.m_ptype->GetAlignment()) + data.m_ptype->GetSize();

            ++iter;
        }

        return AlignOffset(offset, GetAlignment());
    }

    int GetAlignment() override
    {
        int align = 1;

        auto iter = m_list.begin();

        while (iter != m_list.end()) {
            MemberData& data = *iter;

            if (data.m_ptype->GetAlignment() > align) {
                align = data.m_ptype->GetAlignment();
            }

            ++iter;
        }

        return align;
    }

    bool IsStruct() override
    {
        return true;
    }

    void Destruct(BYTE*& pbyte) override
    {
        BYTE* pbase = pbyte;
        auto iter = m_list.begin();

        while (iter != m_list.end()) {
            MemberData& data = *iter;

            AlignPointer(pbase, pbyte, data.m_ptype);
            data.m_ptype->Destruct(pbyte);

            ++iter;
        }

        pbyte = pbase + GetSize();
    }

    void StackRead(BYTE*& pbyte, ObjectStack& stack) override
    {
        BYTE* pbase = pbyte;
        auto iter = m_list.begin();

        while (iter != m_list.end()) {
            MemberData& data = *iter;

            AlignPointer(pbase, pbyte, data.m_ptype);
            data.m_ptype->StackRead(pbyte, stack);

            ++iter;
        }

        pbyte = pbase + GetSize();
    }

    void Read(BYTE*& pbyte, IBinaryReaderSite* psite, ObjectStack& stack) override
    {
        BYTE* pbase = pbyte;
        auto iter = m_list.begin();

        while (iter != m_list.end()) {
            MemberData& data = *iter;

            AlignPointer(pbase, pbyte, data.m_ptype);
            data.m_ptype->Read(pbyte, psite, stack);

            ++iter;
        }

        pbyte = pbase + GetSize();
    }

    std::string GetCPPType() override
    {
        return m_strName;
    }

    std::string GetHungarianPrefix() override
    {
        ZUnimplemented();
        return std::string();
    }

    /*
    void Write(BYTE*& pbyte, IMDLBinaryFile* pmdlFile)
    {
        m_node->Write(pmdlFile);
        pmdlFile->WriteReference("QuickChatMenuItem");
        TRef<ZFile> pfile = pmdlFile->WriteBinary();

        pfile->WriteStructure(pobject->m_char);
        pfile->Write(m_string);
    }
    */
};

std::string GetStructHeader(MDLType* ptype, const std::string& strIdentifier)
{
    StructMDLType* pstructType; CastTo(pstructType, ptype);

    return pstructType->GetCPPString(strIdentifier);
}

//////////////////////////////////////////////////////////////////////////////
//
// Generic Factory
//
//////////////////////////////////////////////////////////////////////////////

class MDLObjectFactory : public IFunction {
private:
    TRef<MDLType> m_ptype;

public:
    MDLObjectFactory(MDLType* ptype) :
        m_ptype(ptype)
    {
    }

	TRef<IObject> Apply(ObjectStack& stack) override
	{
        TRef<IMDLObject> pobject = IMDLObject::Allocate(m_ptype->GetSize(), m_ptype);
        BYTE*            pbyte   = pobject->GetDataPointer();

        m_ptype->StackRead(pbyte, stack);

        return pobject;
	}

    TRef<IObject> Read(IBinaryReaderSite* psite, ObjectStack& stack) override
    {
        TRef<IMDLObject> pobject = IMDLObject::Allocate(m_ptype->GetSize(), m_ptype);
        BYTE*            pbyte   = pobject->GetDataPointer();

        m_ptype->Read(pbyte, psite, stack);

        return pobject;
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// Default IFunction::Read function causes an assert
//
//////////////////////////////////////////////////////////////////////////////

TRef<IObject> IFunction::Read(IBinaryReaderSite* psite, ObjectStack& stack)
{
    ZUnimplemented();
    return nullptr;
}

//////////////////////////////////////////////////////////////////////////////
//
// ObjectPair
//
//////////////////////////////////////////////////////////////////////////////

IObject* IObjectPair::GetNth(int index)
{
    ZAssert(index >= 0);

    if (index == 0) {
        return m_pfirst;
    } else {
        IObjectPair* ppair; CastTo(ppair, m_psecond);

        return ppair->GetNth(index - 1);
    }
}

IObject* IObjectPair::GetLastNth(int index)
{
    ZAssert(index >= 0);

    if (index == 0) {
        return m_pfirst;
    } else if (index == 1) {
        return m_psecond;
    } else {
        IObjectPair* ppair; CastTo(ppair, m_psecond);

        return ppair->GetLastNth(index - 1);
    }
}

//////////////////////////////////////////////////////////////////////////////
//
// Tokenizer for text MDL Files
//
//////////////////////////////////////////////////////////////////////////////

class MDLTextToken : public TextTokenImpl {
public:
    int Comma       ;
    int SemiColon   ;
    int Colon       ;
    int LeftParen   ;
    int RightParen  ;
    int LeftBracket ;
    int RightBracket;
    int LeftCurly   ;
    int RightCurly  ;
    int Equals      ;
    int OrToken     ;
    int Let         ;
    int In          ;
    int True        ;
    int False       ;
    int Use         ;
    int Struct      ;
    int Extends     ;

    MDLTextToken(PCC pcc, int length) :
        TextTokenImpl(pcc, length)
    {
        Comma        = AddToken("','");
        SemiColon    = AddToken("';'");
        Colon        = AddToken("':'");
        LeftParen    = AddToken("'('");
        RightParen   = AddToken("')'");
        LeftBracket  = AddToken("'['");
        RightBracket = AddToken("']'");
        LeftCurly    = AddToken("'{'");
        RightCurly   = AddToken("'}'");
        Equals       = AddToken("'='");
        OrToken      = AddToken("'|'");
        Let          = AddSymbol("let");
        In           = AddSymbol("in");
        True         = AddSymbol("true");
        False        = AddSymbol("false");
        Use          = AddSymbol("use");
        Struct       = AddSymbol("struct");
        Extends      = AddSymbol("extends");

        Next();
    }

    int ParseToken(PCC& pcc) override
    {
        switch (pcc[0]) {
            case '[': pcc++; return LeftBracket;
            case ']': pcc++; return RightBracket;
            case '{': pcc++; return LeftCurly;
            case '}': pcc++; return RightCurly;
            case '(': pcc++; return LeftParen;
            case ')': pcc++; return RightParen;
            case ',': pcc++; return Comma;
            case ';': pcc++; return SemiColon;
            case ':': pcc++; return Colon;
            case '=': pcc++; return Equals;
            case '|': pcc++; return OrToken;
        }

        return 0;
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// Parser for MDL Files
//
////////////////
// MDL grammer
////////////////
//
// ArgList        : [Expression [, Expression]]
//
// Term           : ( Expression )
//                  String
//                  Number
//                  Symbol
//                  Symbol ( ArgList )
//                  '[' LISTOF Expression , ']'
//                  let DefinitionList in Expression
//
// Apply          : [Apply] Term
//
// Or             : [Or |] Apply
//
// Pair           : Apply [, Pair]
//
// Expression     : Pair
//
// Definition     : Struct ;
//                  Symbol = Expression ;
//
// DefinitionList : Definition [ DefinitionList ]
//
/////////////////
// Type Grammer
/////////////////
//
// Type       :
//              Symbol
//              [ Type ]
//
// Member     : Symbol ':' Type ;
//
// MemberList : Member MemberList
// 
// Struct     : struct Symbol [extends Symbol] { MemberList }
//
//////////////////////////////////////////////////////////////////////////////

class MDLParser : public IObject {
    //////////////////////////////////////////////////////////////////////////////
    //
    // Data members
    //
    //////////////////////////////////////////////////////////////////////////////

    MDLTextToken* m_ptoken;

public:
    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    MDLParser(PCC pcc, int length)
    {
        m_ptoken = new MDLTextToken(pcc, length);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    ~MDLParser()
    {
        delete m_ptoken;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    bool Error()
    {
        return m_ptoken->Error();
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    bool ReadType(INameSpace* pns, TRef<MDLType>& ptype, bool bError)
    {
        std::string strType;

        if (m_ptoken->Is(m_ptoken->LeftBracket, false)) {
            TRef<MDLType> m_ptypeItem;

            if (ReadType(pns, m_ptypeItem, true)) {
                if (m_ptoken->Is(m_ptoken->RightBracket, true)) {
                    ptype = new ListMDLType(m_ptypeItem);
                    return true;
                }
            }
        } else if (m_ptoken->IsSymbol(strType, bError)) {
            ptype = pns->FindType(strType);
            if (ptype != nullptr) {
                return true;
            }
            ZError(("Undefined indentifier " + strType).c_str());
        }

        return false;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    bool ReadMember(INameSpace* pns, StructMDLType* pstructType, bool bError)
    {
        std::string strMember;

        if (m_ptoken->IsSymbol(strMember, bError)) {
            if (m_ptoken->Is(m_ptoken->Colon, true)) {
                TRef<MDLType> ptypeMember;

                if (ReadType(pns, ptypeMember, true)) {
                    if (m_ptoken->Is(m_ptoken->SemiColon, true)) {
                        if (ptypeMember->IsStruct()) {
                            pstructType->AddMember(
                                strMember,
                                new PointerMDLType(
                                    ptypeMember
                                )
                            );
                        } else {
                            pstructType->AddMember(strMember, ptypeMember);
                        }
                        return true;
                    }
                }                
            }
        }

        return false;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    bool ReadMemberList(INameSpace* pns, StructMDLType* pstructType, bool bError)
    {
        std::string strMember;

        if (ReadMember(pns, pstructType, bError)) {
            return ReadMemberList(pns, pstructType, false);
        }

        return !bError;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    bool ReadStruct(INameSpace* pns, bool bError)
    {
        std::string strType;

        if (m_ptoken->IsSymbol(strType, bError)) {
            if (g_bMDLLog) {
                ZDebugOutput(("Reading struct: " + strType + "\n").c_str());
            }
            TRef<StructMDLType> pstructType;

            if (m_ptoken->Is(m_ptoken->Extends, false)) {
                std::string strParent;
                if (m_ptoken->IsSymbol(strParent, true)) {
                    pstructType = new StructMDLType(strType, strParent);
                } else {
                    return false;
                }
            } else {
                pstructType = new StructMDLType(strType, "IMDLObject");
            }

            if (m_ptoken->Is(m_ptoken->LeftCurly, true)) {
                if (ReadMemberList(pns, pstructType, true)) {
                    if (m_ptoken->Is(m_ptoken->RightCurly, true)) {
                        if (m_ptoken->Is(m_ptoken->SemiColon, true)) {
                            pns->AddType(strType, pstructType);
                            pns->AddMember(strType, new MDLObjectFactory(pstructType));
                            return true;
                        }
                    }
                }
            }
        }

        return false;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    bool ReadList(INameSpace* pns, IObjectList* plist, bool bError)
    {
        TRef<IObject> pobject;
        if (ReadApply(pns, pobject, bError)) {
            if (m_ptoken->Is(m_ptoken->Comma, false)) {
                if (ReadList(pns, plist, true)) {
                    plist->PushFront(pobject);
                }
            } else {
                plist->PushFront(pobject);
            }
        }

        if (bError) {
            return !m_ptoken->Error();
        } else {
            return true;
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    bool ReadTerminal(INameSpace* pns, TRef<IObject>& pobject, bool bError)
    {
        std::string str;
        float   value;

        if (m_ptoken->IsString(str, false)) {
            pobject = new StringValue(str);
            return true;
        } else if (m_ptoken->IsNumber(value, false)) {
            pobject = new Number(value);
            return true;
        } else if (m_ptoken->Is(m_ptoken->True, false)) {
            pobject = new Boolean(true);
            return true;
        } else if (m_ptoken->Is(m_ptoken->False, false)) {
            pobject = new Boolean(false);
            return true;
        } else if (m_ptoken->IsSymbol(str, false)) {
            //
            // an Identifier
            //

            pobject = pns->FindMember(str);
            if (pobject != nullptr) {
                return true;
            }

            m_ptoken->SetError("Undefined identifier " + str);
        } else if (m_ptoken->Is(m_ptoken->LeftParen, false)) {
            if (ReadExpression(pns, pobject, true)) {
                if (m_ptoken->Is(m_ptoken->RightParen, true)) {
                    return true;
                }
            }
        } else if (m_ptoken->Is(m_ptoken->LeftBracket, false)) {
            //
            // a list
            //

            TRef<IObjectList> plist = new IObjectList();

            if (ReadList(pns, plist, false)) {
                if (m_ptoken->Is(m_ptoken->RightBracket, true)) {
                    pobject = plist;
                    return true;
                }
            }
        } if (m_ptoken->Is(m_ptoken->Let, false)) {
            //
            // let defs in expr
            //

            TRef<INameSpace> pnsLet = CreateNameSpace(std::string(), pns);

            if (ReadDefinitionList(pnsLet, true)) {
                if (m_ptoken->Is(m_ptoken->In, true)) {
                    if (ReadExpression(pnsLet, pobject, true)) {
                        return true;
                    }
                }
            }
        }

        if (bError) {
            m_ptoken->SetErrorUnexpected();
        }

        return false;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    bool ReadOr(INameSpace* pns, TRef<IObject>& pobject, bool bError)
    {
        if (ReadTerminal(pns, pobject, bError)) {
            while (m_ptoken->Is(m_ptoken->OrToken, false)) {
                TRef<IObject> pobject2;

                if (ReadTerminal(pns, pobject2, true)) {
                    pobject = 
						Or(
							Number::Cast((IObject*)pobject), 
							Number::Cast((IObject*)pobject2)
						);

                    continue;
                }

                return false;
            }

            return true;
        }

        return false;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    bool ReadArgumentPair(INameSpace* pns, ObjectStack& stack)
    {
        TRef<IObject> pobject;

        if (ReadApply(pns, pobject, true)) {
            if (m_ptoken->Is(m_ptoken->Comma, false)) {
                if (!ReadArgumentPair(pns, stack)) {
                    return false;
                }
            }

            stack.Push(pobject);
            return true;
        }

        return false;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    bool ReadApply(INameSpace* pns, TRef<IObject>& pobject, bool bError)
    {
        if (ReadOr(pns, pobject, bError)) {
            while (true) {
                if (m_ptoken->Is(m_ptoken->LeftParen, false)) {
                    IFunction* pfunction; CastTo(pfunction, pobject);

                    ObjectStack stack;

                    if (m_ptoken->Is(m_ptoken->RightParen, false)) {
                        pobject = pfunction->Apply(stack);
                        continue;
                    } else if (ReadArgumentPair(pns, stack)) {
                        if (m_ptoken->Is(m_ptoken->RightParen, true)) {
                            pobject = pfunction->Apply(stack);
                            continue;
                        }
                    }

                    return false;
                }

                return true;
            }
        }

        return false;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    bool ReadPair(INameSpace* pns, TRef<IObject>& pobject, bool bError)
    {
        if (ReadApply(pns, pobject, bError)) {
            if (m_ptoken->Is(m_ptoken->Comma, false)) {
                TRef<IObject> pobject2;

                if (ReadPair(pns, pobject2, true)) {
                    pobject = new IObjectPair(pobject, pobject2);

                    return true;
                }

                return false;
            }

            return true;
        }

        return false;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    bool ReadExpression(INameSpace* pns, TRef<IObject>& pobject, bool bError)
    {
        return ReadPair(pns, pobject, bError);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    bool ReadDefinition(INameSpace* pns, bool bError)
    {
        std::string strIdentifier;

        if (m_ptoken->Is(m_ptoken->Struct, false)) {
            return ReadStruct(pns, true);
        } else if (m_ptoken->IsSymbol(strIdentifier, bError)) {
            if (g_bMDLLog) {
			    ZDebugOutput(("Reading identifier: " + strIdentifier + "\n").c_str());
            }
            if (m_ptoken->Is(m_ptoken->Equals, true)) {
                TRef<IObject> pobject;

                if (ReadExpression(pns, pobject, true)) {
                    if (m_ptoken->Is(m_ptoken->SemiColon, true)) {
                        pns->AddMember(strIdentifier, pobject);
                        return true;
                    }
                }
            }
        }

        return false;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    bool ReadDefinitionList(INameSpace* pns, bool bError)
    {
        while (ReadDefinition(pns, false)) {
        }

        return !m_ptoken->Error();
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    bool ReadImports(Modeler* pmodeler, INameSpaceList& list)
    {
        while (m_ptoken->Is(m_ptoken->Use, false)) {
            std::string str;

            if (m_ptoken->IsString(str, true)) {
                if (m_ptoken->Is(m_ptoken->SemiColon, true)) {
                    TRef<INameSpace> pns = pmodeler->GetNameSpace(str);

                    if (pns) {
                        list.PushEnd(pns);
                        continue;
                    }
                }
            }

            return false;
        }

        return true;
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// Read an MDL File
//
//////////////////////////////////////////////////////////////////////////////

TRef<INameSpace> CreateNameSpace(const std::string& str, Modeler* pmodeler, ZFile* pfile)
{
    TRef<MDLParser> pparser = new MDLParser((PCC)pfile->GetPointer(), pfile->GetLength());

    INameSpaceList list;

    if (pparser->ReadImports(pmodeler, list)) {
        TRef<INameSpace> pns = ::CreateNameSpace(str, list);

        if (pparser->ReadDefinitionList(pns, true)) {
            return pns;
        }
    }

    return nullptr;
}
