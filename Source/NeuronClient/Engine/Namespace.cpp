#include "pch.h"

class NameSpaceInfo : public INameSpaceInfo {
private:
    INameSpace* m_pns;
    std::string     m_str;

public:
    NameSpaceInfo(INameSpace* pns, const std::string& str) :
        m_pns(pns),
        m_str(str)
    {
    }

    INameSpace* GetNameSpace() override
    {
        return m_pns;
    }

    const std::string& GetName() override
    {
        return m_str;
    }
};

TRef<INameSpaceInfo> CreateNameSpaceInfo(INameSpace* pns, const std::string& str)
{
    return new NameSpaceInfo(pns, str);
}

//////////////////////////////////////////////////////////////////////////////
//
// NameSpace
//
//////////////////////////////////////////////////////////////////////////////

class NameSpaceImpl : public INameSpace {
private:
    //////////////////////////////////////////////////////////////////////////////
    //
    // types
    //
    //////////////////////////////////////////////////////////////////////////////

    class SymbolData {
    public:
        std::string       m_strName;
        TRef<IObject> m_pobject;

        SymbolData(){}

        SymbolData(const std::string& strName, TRef<IObject> pobject) :
            m_strName(strName),
            m_pobject(pobject)
        {
        }

        SymbolData(const SymbolData& data) :
            m_strName(data.m_strName),
            m_pobject(data.m_pobject)
        {
        }
    };

    typedef std::vector<SymbolData> SymbolList;

    class TypeData {
    public:
        std::string       m_strName;
        TRef<MDLType> m_ptype;
    };
    
    typedef std::vector<TypeData> TypeList;

    //////////////////////////////////////////////////////////////////////////////
    //
    // data members
    //
    //////////////////////////////////////////////////////////////////////////////

    std::string             m_strName;
    INameSpaceList      m_listParents;
    SymbolList          m_listSymbols;
    TypeList            m_listTypes;

    //////////////////////////////////////////////////////////////////////////////
    //
    // methods
    //
    //////////////////////////////////////////////////////////////////////////////

public:
    NameSpaceImpl(const std::string& strName) :
        m_strName(strName)
    {
    }

    NameSpaceImpl(const std::string& strName, INameSpace* pnsParent) :
        m_strName(strName)
    {
        m_listParents.PushFront(pnsParent);
    }

    NameSpaceImpl(const std::string& strName, INameSpaceList& parents) :
        m_strName(strName),
        m_listParents(parents)
    {
        // !!! should make an ordered list of parents so we don't search
        //     any parent more than once.
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // INameSpace methods
    //
    //////////////////////////////////////////////////////////////////////////////

    const std::string& GetName() override
    {
        return m_strName;
    }

    void AddMember(const std::string& strName, IObject* pobject) override
    {
        ZAssert(FindMemberLocal(strName) == NULL);

        m_listSymbols.push_back(SymbolData(strName, pobject));

        //
        // !!! this is a total hack, only do this on Debug builds since it
        //     requires dynamic casting.  MDLC is always built debug so it's
        //     ok.
        //

        #if defined(_DEBUG)
            Value* pvalue = dynamic_cast<Value*>(pobject);

            if (pvalue != NULL) {
                pvalue->SetNameSpaceInfo(CreateNameSpaceInfo(this, strName));
            }
        #endif
    }

    IObject* FindMemberLocal(const std::string& str) override
    {
        auto iter = m_listSymbols.begin();

        while (iter != m_listSymbols.end()) {
            const SymbolData& data = *iter;

            if (data.m_strName == str) {
                return data.m_pobject;
            }

            ++iter;
        }

        return nullptr;
    }

    IObject* FindMemberAndNameSpace(const std::string& str, INameSpace*& pns) override
    {
        IObject* pobject = FindMemberLocal(str);

        if (pobject != nullptr) {
            pns = this;
            return pobject;
        }

        INameSpaceList::Iterator iter(m_listParents);

        while (!iter.End()) {
            pobject = iter.Value()->FindMemberAndNameSpace(str, pns);
            if (pobject != nullptr) {
                return pobject;
            }

            iter.Next();
        }

        return nullptr;
    }

    IObject* FindMember(const std::string& str) override
    {
        INameSpace* pns;

        return FindMemberAndNameSpace(str, pns);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //  Types
    //
    //////////////////////////////////////////////////////////////////////////////

    void AddType(const std::string& strName, MDLType* ptype) override
    {
        ZAssert(FindTypeLocal(strName) == NULL);

        m_listTypes.emplace_back();
        m_listTypes.back().m_strName = strName;
        m_listTypes.back().m_ptype   = ptype;
    }

    MDLType* FindTypeLocal(const std::string& strName) override
    {
        auto iter = m_listTypes.begin();

        while (iter != m_listTypes.end()) {
            const TypeData& data = *iter;

            if (data.m_strName == strName) {
                return data.m_ptype;
            }

            ++iter;
        }

        return nullptr;
    }

    MDLType* FindTypeAndNameSpace(const std::string& str, NameSpaceImpl*& pns)
    {
        MDLType* ptype = FindTypeLocal(str);

        if (ptype != nullptr) {
            pns = this;
            return ptype;
        }

        INameSpaceList::Iterator iter(m_listParents);

        while (!iter.End()) {
            NameSpaceImpl* pnsImpl; CastTo(pnsImpl, iter.Value());
            ptype = pnsImpl->FindTypeAndNameSpace(str, pns);
            if (ptype != nullptr) {
                return ptype;
            }

            iter.Next();
        }

        return nullptr;
    }

    MDLType* FindType(const std::string& strName) override
    {
        NameSpaceImpl* pns;

        return FindTypeAndNameSpace(strName, pns);
    }

    void WriteTypeHeader(ZFile* pfile) override
    {
        auto iter = m_listTypes.begin();

        while (iter != m_listTypes.end()) {
            const TypeData& data = *iter;
            ++iter;

            if (data.m_ptype->IsStruct()) {
                pfile->Write(GetStructHeader(data.m_ptype, data.m_strName));
                if (iter != m_listTypes.end()) {
                    pfile->Write(std::string("\n"));
                }
            }
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //  Binary File Writer
    //
    //////////////////////////////////////////////////////////////////////////////

    class MDLBinaryFile : public IMDLBinaryFile {
    private:
        class ImportData {
        public:
            DWORD   m_indexNameSpaceTable;
            std::string m_str;
        };

        std::vector<TRef<INameSpace>>  m_pnss;
        std::vector<ImportData> m_importDatas;
        TRef<NameSpaceImpl> m_pns;
        TRef<ZFile>         m_pfile;

    public:

        MDLBinaryFile(NameSpaceImpl* pns, ZFile* pfile) :
            m_pns(pns),
            m_pfile(pfile)
        {
        }

        int FindImport(const std::string& str)
        {
            int count = (int)m_importDatas.size();
            for (int index = 0; index < count; index++) {
                if (m_importDatas[index].m_str == str) {
                    return index;
                }
            }

            return -1;
        }

        void AddImport(const std::string& str, INameSpace* pns)
        {
            int count = (int)m_pnss.size();
            int index;
            for (index = 0; index < count; index++) {
                if (m_pnss[index] == pns) {
                    break;
                }
            }

            //
            // Do we need to add a new namespace to the namespace import list?
            //

            if (index == count) {
                m_pnss.push_back(pns);
            }

            //
            // Add the new import symbol
            //

            m_importDatas.emplace_back();
            ImportData& data = m_importDatas.back();

            data.m_indexNameSpaceTable = index;
            data.m_str                 = str;
        }

        void AddImport(const std::string& str) override
        {
            int index = FindImport(str);

            if (index == -1) {
                INameSpace* pns;
                IObject* pobject = m_pns->FindMemberAndNameSpace(str, pns);

                ZAssert(pobject != NULL);

                if (pns == m_pns) {
                    return;
                }

                AddImport(str, pns);
            }
        }

        //
        // return true if this is really an import
        // or false if it's in our own namespace.
        //

        bool AddImport(INameSpaceInfo* pnsInfo) override
        {
            std::string str = pnsInfo->GetName();
            int index = FindImport(pnsInfo->GetName());

            if (index == -1) {
                //
                // Didn't find it search local
                //

                IObject* pobject = m_pns->FindMemberLocal(pnsInfo->GetName());

                if (pobject == nullptr) {
                    AddImport(str, pnsInfo->GetNameSpace());
                    return true;
                }
                return false;
            }

            return true;
        }

        void WriteString(const std::string& str) override
        {
            m_pfile->Write(ObjectString);
            m_pfile->WriteAlignedString(str);
        }

        void WriteReference(const std::string& str) override
        {
            int index = FindImport(str);

            if (index == -1) {
                index = 0;
                auto iter = m_pns->m_listSymbols.begin();

                while (iter != m_pns->m_listSymbols.end()) {
                    if (str == iter->m_strName) {
                        m_pfile->Write(ObjectReference);
                        m_pfile->Write(index);
                        return;
                    }
                    index++;
                    ++iter;
                }
                ZError(("WriteReference: can't find " + str).c_str());
            } else {
                m_pfile->Write(ObjectImport);
                m_pfile->Write(index);
            }
        }

        void WriteApply() override
        {
            m_pfile->Write(ObjectApply);
        }

        ZFile* WriteBinary() override
        {
            m_pfile->Write(ObjectBinary);
            return m_pfile;
        }

        void WriteList(DWORD count) override
        {
            m_pfile->Write(ObjectList);
            m_pfile->Write(count);
        }

        void WriteNumber(float value) override
        {
            m_pfile->Write(ObjectFloat);
            m_pfile->Write(value);
        }

        void WriteBoolean(bool value) override
        {
            if (value) {
                m_pfile->Write(ObjectTrue);
            } else {
                m_pfile->Write(ObjectFalse);
            }
        }

        void WritePair() override
        {
            m_pfile->Write(ObjectPair);
        }

        void WriteEnd() override
        {
            m_pfile->Write(ObjectEnd);
        }

        void CreateImportTable()
        {
            m_importDatas.resize(0);

            auto iter = m_pns->m_listSymbols.begin();
            DWORD index = 0;

            while (iter != m_pns->m_listSymbols.end()) {
                Value* pvalue; CastTo(pvalue, iter->m_pobject);

                pvalue->FillImportTable(this);

                ++iter;
            }
        }

        void Write()
        {
            CreateImportTable();

            //
            // write out the header
            //

            m_pfile->Write(MDLMagic                       );
            m_pfile->Write(MDLVersion                     );
            m_pfile->Write((int)m_pnss.size()              );  // imported libraries
            m_pfile->Write((int)m_importDatas.size()       );  // imported symbols
            m_pfile->Write((int)m_pns->m_listSymbols.size());  // exported symbols
            m_pfile->Write(0                              );  // other defined objects

            //
            // write out used libraries
            //

            {
                int count = (int)m_pnss.size();
                for (int index = 0; index < count; index++) {
                    const std::string& str = m_pnss[index]->GetName();
                    m_pfile->WriteAlignedString(str);
                }
            }

            //
            // write out imported symbols
            //

            {
                int count = (int)m_importDatas.size();
                for (int index = 0; index < count; index++) {
                    const ImportData& data = m_importDatas[index];

                    m_pfile->Write(data.m_indexNameSpaceTable);
                    m_pfile->WriteAlignedString(data.m_str);
                }
            }

            //
            // write out exported symbols
            //

            {
                auto iter = m_pns->m_listSymbols.begin();

                while (iter != m_pns->m_listSymbols.end()) {
                    const std::string& str = iter->m_strName;
                    m_pfile->WriteAlignedString(str);
                    ++iter;
                }
            }

            //
            // write out definitions
            //

            {
                auto iter = m_pns->m_listSymbols.begin();
                DWORD index = 0;

                while (iter != m_pns->m_listSymbols.end()) {
                    Value* pvalue; CastTo(pvalue, iter->m_pobject);

                    m_pfile->Write(index);
                    pvalue->Write(this);
                    m_pfile->Write(ObjectEnd);

                    index++;
                    ++iter;
                }
            }
        }
    };

    friend class MDLBinaryFile;

    void WriteToBinaryFile(ZFile* pfile) override
    {
        TRef<MDLBinaryFile> pmdlFile = new MDLBinaryFile(this, pfile);

        pmdlFile->Write();
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Functions for writing to a text file
    //
    //////////////////////////////////////////////////////////////////////////////

    void WriteToTextFile(int indent, ZFile* pfile) override
    {
        //
        // write out used libraries
        //

        {
            INameSpaceList::Iterator iter(m_listParents);

            while (!iter.End()) {
                INameSpace* pns = iter.Value();

                pfile->Write(
                      Value::Indent(indent    ) + "use \"" + pns->GetName() + "\";\n"
                );

                iter.Next();
            }

            if (!m_listParents.IsEmpty()) {
                pfile->Write("\n");
            }
        }

        //
        // write out definitions
        //

        {
            auto iter = m_listSymbols.begin();

            while (iter != m_listSymbols.end()) {
                const SymbolData& data = *iter;
                Value* pvalue; CastTo(pvalue, (IObject*)data.m_pobject);

                pfile->Write(
                      Value::Indent(indent    ) + data.m_strName + " = \n"
                    + Value::Indent(indent + 1) + pvalue->GetString(indent + 1) + ";\n\n"
                );

                ++iter;
            }
        }
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// Constructors
//
//////////////////////////////////////////////////////////////////////////////

TRef<INameSpace> CreateNameSpace(const std::string& strName)
{
    return new NameSpaceImpl(strName);
}

TRef<INameSpace> CreateNameSpace(const std::string& strName, INameSpace* pnsParent)
{
    return new NameSpaceImpl(strName, pnsParent);
}

TRef<INameSpace> CreateNameSpace(const std::string& strName, INameSpaceList& parents)
{
    return new NameSpaceImpl(strName, parents);
}
