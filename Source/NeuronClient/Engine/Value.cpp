#include "pch.h"

//////////////////////////////////////////////////////////////////////////////
//
// Constructors
//
//////////////////////////////////////////////////////////////////////////////

#ifdef EnableDebugString
    void Value::UpdateDebugString()
    {
        m_strDebug = GetString(1);
    }
#endif

Value::Value() :
    m_bChanged(true),
    m_pchildren(0)
{
}

Value::Value(Value* pvalue0) :
    m_bChanged(true),
    m_pchildren(1)
{
    m_pchildren[0] = pvalue0;

    pvalue0->AddParent(this);
}

Value::Value(Value* pvalue0, Value* pvalue1) :
    m_bChanged(true),
    m_pchildren(2)
{
    m_pchildren[0] = pvalue0;
    m_pchildren[1] = pvalue1;

    pvalue0->AddParent(this);
    pvalue1->AddParent(this);
}

Value::Value(Value* pvalue0, Value* pvalue1, Value* pvalue2) :
    m_bChanged(true),
    m_pchildren(3)
{
    m_pchildren[0] = pvalue0;
    m_pchildren[1] = pvalue1;
    m_pchildren[2] = pvalue2;

    pvalue0->AddParent(this);
    pvalue1->AddParent(this);
    pvalue2->AddParent(this);
}

Value::Value(Value* pvalue0, Value* pvalue1, Value* pvalue2, Value* pvalue3) :
    m_bChanged(true),
    m_pchildren(4)
{
    m_pchildren[0] = pvalue0;
    m_pchildren[1] = pvalue1;
    m_pchildren[2] = pvalue2;
    m_pchildren[3] = pvalue3;

    pvalue0->AddParent(this);
    pvalue1->AddParent(this);
    pvalue2->AddParent(this);
    pvalue3->AddParent(this);
}

//////////////////////////////////////////////////////////////////////////////
//
// Destructor
//
//////////////////////////////////////////////////////////////////////////////

Value::~Value()
{
    int count = (int)m_pchildren.size();
    for (int index = 0; index < count; index++) {
        m_pchildren[index]->RemoveParent(this);
    }
}

//////////////////////////////////////////////////////////////////////////////
//
// Private functions
//
//////////////////////////////////////////////////////////////////////////////

void Value::Evaluate()
{
}

TRef<Value> Value::Fold()
{
    return nullptr;
}

bool Value::DoFold()
{
    bool bAnyFold = false;

    //
    // Fold all of the children first
    //

    int count = (int)m_pchildren.size();
    for (int index = 0; index < count; index++) {
        if (m_pchildren[index]->DoFold()) {
            bAnyFold = true;
        }
    }

    //
    // Now fold this node
    //

    TRef<Value> pvalueFold = Fold();

    if (pvalueFold) {
        if (pvalueFold != this) {
            ChangeTo(pvalueFold);
        }
        return true;
    }

    return bAnyFold;
}

void Value::ChildChanged(Value* pvalue, Value* pvalueNew)
{
    if (pvalueNew != nullptr) {
        int count = (int)m_pchildren.size();
        for (int index = 0; index < count; index++) {
            if (pvalue == m_pchildren[index]) {
                SetChild(index, pvalueNew);
            }
        }

        // !!! DoFold();
    }

    Changed();
}

void Value::InternalUpdate()
{
    m_bChanged = false;

    int count = (int)m_pchildren.size();
    for (int index = 0; index < count; index++) {
        if (m_pchildren[index]->HasChanged()) {
            m_pchildren[index]->InternalUpdate();
        }
    }

    Evaluate();

    #ifdef EnableDebugString
        UpdateDebugString();
    #endif
}

void Value::Update()
{
    if (HasChanged()) {
        InternalUpdate();
    }
}

//////////////////////////////////////////////////////////////////////////////
//
// Protected functions
//
//////////////////////////////////////////////////////////////////////////////

void Value::Changed()
{
    #ifdef EnableDebugString
        UpdateDebugString();
    #endif

    if (!m_bChanged) {
        m_bChanged = true;

        TList<Value*>::Iterator iter(m_listParents);

        while (!iter.End()) {
            Value* pvalue = iter.Value();

            //  , get this to work
            //if (!pvalue->m_bChanged) {
                pvalue->ChildChanged(this, nullptr);
            //}
            iter.Next();
        }
    }
}

void Value::ChangeTo(Value* pvalue)
{
    ZAssert(pvalue != this);
    TRef<Value> pvalueSave = this;

    while (m_listParents.GetCount() != 0) {
        m_listParents.GetFront()->ChildChanged(this, pvalue);
    };
}

bool Value::IsConstant()
{
    return false;
}

void Value::AddParent(Value* pvalue)
{
    m_listParents.PushFront(pvalue);
}

void Value::RemoveParent(Value* pvalue)
{
    ZAssert(m_listParents.Find(pvalue));
    m_listParents.Remove(pvalue);
}

void Value::SetChild(int index, Value* pvalueChild)
{
    if (m_pchildren[index] != pvalueChild) {
        m_pchildren[index]->RemoveParent(this);
        pvalueChild->AddParent(this);
        m_pchildren[index] = pvalueChild;
        Changed();
    }
}

void Value::AddChild(Value* pvalueChild)
{
    m_pchildren.push_back(pvalueChild);
    pvalueChild->AddParent(this);
}

//////////////////////////////////////////////////////////////////////////////
//
// Binary Files
//
//////////////////////////////////////////////////////////////////////////////

void Value::WriteInternal(IMDLBinaryFile* pfile)
{
    if (m_pnsInfo != nullptr) {
        //
        // This value is top level in some NameSpace
        //

        pfile->WriteReference(m_pnsInfo->GetName());
    } else {
        Write(pfile);
    }
}

void Value::WriteChildren(IMDLBinaryFile* pfile)
{
    int count = (int)m_pchildren.size();
    for (int index = count - 1; index >= 0; index--) {
        m_pchildren[index]->WriteInternal(pfile);
    }
}

void Value::Write(IMDLBinaryFile* pfile)
{
    WriteChildren(pfile);
    pfile->WriteReference(GetFunctionName());
    pfile->WriteApply();
}

void Value::FillImportTable(IMDLBinaryFile* pfile)
{
    if (m_pnsInfo) {
        if (pfile->AddImport(m_pnsInfo)) {
            return;
        }
    }

    std::string str = GetFunctionName();

    if (!str.empty()) {
        pfile->AddImport(str);
    }

    int count = (int)m_pchildren.size();
    for (int index = count - 1; index >= 0; index--) {
        m_pchildren[index]->FillImportTable(pfile);
    }
}

//////////////////////////////////////////////////////////////////////////////
//
// Public functions
//
//////////////////////////////////////////////////////////////////////////////

void Value::SetNameSpaceInfo(INameSpaceInfo* pnsInfo)
{
    m_pnsInfo = pnsInfo;
}

int Value::GetNodeCount()
{
    int nodes = 1;

    int count = (int)m_pchildren.size();
    for (int index = 0; index < count; index++) {
        nodes += m_pchildren[index]->GetNodeCount();
    }

    return nodes;
}

std::string Value::GetFunctionName()
{
    ZUnimplemented();

    return std::string();
}

std::string Value::GetChildString(int indent)
{
    if (m_pnsInfo != nullptr) {
        return m_pnsInfo->GetName();
    } else {
        return GetString(indent);
    }
}

std::string Value::Indent(int indent)
{
    static const char* pchSpaces = "                                                                ";

    ZAssert(indent * 2 < 64);

    return std::string(pchSpaces, indent * 2);
}

std::string Value::GetString(int indent)
{
    // name ( args )

    std::string str = GetFunctionName() + "(\n";

    int count = (int)m_pchildren.size();
    for (int index = 0; index < count; index++) {
        str += Indent(indent + 1) + m_pchildren[index]->GetChildString(indent + 1);

        if (index != count - 1) {
            str += ",\n";
        } else {
            str += "\n";
        }
    }

    return str + Indent(indent) + ")";
}

//////////////////////////////////////////////////////////////////////////////
//
// Value List
//
//////////////////////////////////////////////////////////////////////////////

ValueList::ValueList(Site* psite) :
    m_psite(psite),
    m_list(),
    m_iter(m_list)
{
    ZAssert(psite == NULL || (((UINT_PTR)psite) > 0x10));
}

ValueList::~ValueList()
{
    Value* pvalue = GetFirst();
    while (pvalue) {
        pvalue->RemoveParent(this);
        pvalue = GetNext();
    }
}

void ValueList::PushFront(Value* pvalue)
{
    pvalue->AddParent(this);
    m_list.PushFront(pvalue);
    Changed();
}

void ValueList::PushEnd(Value* pvalue)
{
    pvalue->AddParent(this);
    m_list.PushEnd(pvalue);
    Changed();
}

void ValueList::Remove(Value* pvalueArg)
{
    TRef<Value> pvalue = pvalueArg;

    if (m_list.Remove(pvalue)) {
        pvalue->RemoveParent(this);
        Changed();
    }
}

bool ValueList::DoFold()
{
    //
    // Fold all of the children
    //

    bool bAnyFold = false;

    TRef<Value> pvalue = GetFirst();
    while (pvalue) {
        if (pvalue->DoFold()) {
            bAnyFold = true;
        }

        pvalue = GetNext();
    }

    return bAnyFold;
}

void ValueList::ChildChanged(Value* pvalue, Value* pvalueNew)
{
    ZAssert(m_list.Find(pvalue));

    if (pvalueNew) {
        pvalue->RemoveParent(this);
        pvalueNew->AddParent(this);
        if (m_psite != nullptr && m_psite->RemoveValue(pvalueNew)) {
            m_list.Remove(pvalue);
        } else {
            m_list.Replace(pvalue, pvalueNew);
        }
    }

    Changed();
}

void ValueList::InternalUpdate()
{
    m_bChanged = false;

    Value* pvalue = GetFirst();
    while (pvalue) {
        if (pvalue->HasChanged()) {
            pvalue->InternalUpdate();
        }
        pvalue = GetNext();
    }
}

int ValueList::GetNodeCount()
{
    int nodes = 1;

    Value* pvalue = GetFirst();
    while (pvalue) {
        nodes += pvalue->GetNodeCount();
        pvalue = GetNext();
    }

    return nodes;
}

int ValueList::GetCount()
{
    return m_list.GetCount();
}

Value* ValueList::GetFirst()
{
    if (m_iter.First()) {
        return m_iter.Value();
    }

    return nullptr;
}

Value* ValueList::GetLast()
{
    if (m_iter.Last()) {
        return m_iter.Value();
    }

    return nullptr;
}

Value* ValueList::GetNext()
{
    if (m_iter.Next()) {
        return m_iter.Value();
    }

    return nullptr;
}

Value* ValueList::GetPrevious()
{
    if (m_iter.Prev()) {
        return m_iter.Value();
    }

    return nullptr;
}

Value* ValueList::GetCurrent()
{
    if (!m_iter.End()) {
        return m_iter.Value();
    } else {
        return nullptr;
    }
}

Value* ValueList::RemoveCurrent()
{
    if (!m_iter.End()) {
        m_iter.Remove();
        if (!m_iter.End()) {
            return m_iter.Value();
        }
    }
    return nullptr;
}

bool ValueList::IsFirst()
{
    return m_iter.IsFirst();
}

bool ValueList::IsLast()
{
    return m_iter.IsLast();
}

std::string ValueList::GetString(int indent)
{
    // [ args ]

    std::string str = "[\n";

    m_iter.First();

    while (!m_iter.End()) {
        str += Indent(indent + 1) + m_iter.Value()->GetChildString(indent + 1);

        m_iter.Next();

        if (m_iter.End()) {
            str += "\n";
        } else {
            str += ",\n";
        }
    }

    return str + Indent(indent) + "]";
}

void ValueList::Write(IMDLBinaryFile* pmdlFile)
{
    pmdlFile->WriteList(m_list.GetCount());

    m_iter.First();

    while (!m_iter.End()) {
        m_iter.Value()->Write(pmdlFile);
        pmdlFile->WriteEnd();
        m_iter.Next();
    }
}

void ValueList::FillImportTable(IMDLBinaryFile* pfile)
{
    m_iter.First();

    while (!m_iter.End()) {
        m_iter.Value()->FillImportTable(pfile);
        m_iter.Next();
    }
}

//////////////////////////////////////////////////////////////////////////////
//
// Number Subclasses
//
//////////////////////////////////////////////////////////////////////////////

class SubtractNumber : public Number {
public:
    SubtractNumber(Number* pvalue0, Number* pvalue1) :
        Number(pvalue0, pvalue1)
    {
    }

    Number* Get0() { return Number::Cast(GetChild(0)); }
    Number* Get1() { return Number::Cast(GetChild(1)); }

    void Evaluate() override
    {
        GetValueInternal() = Get0()->GetValue() - Get1()->GetValue();
    }
};

class AddNumber : public Number {
public:
    AddNumber(Number* pvalue0, Number* pvalue1) :
        Number(pvalue0, pvalue1)
    {
    }

    Number* Get0() { return Number::Cast(GetChild(0)); }
    Number* Get1() { return Number::Cast(GetChild(1)); }

    void Evaluate() override
    {
        GetValueInternal() = Get0()->GetValue() + Get1()->GetValue();
    }
};

class MultiplyNumber : public Number {
public:
    MultiplyNumber(Number* pvalue0, Number* pvalue1) :
        Number(pvalue0, pvalue1)
    {
    }

    Number* Get0() { return Number::Cast(GetChild(0)); }
    Number* Get1() { return Number::Cast(GetChild(1)); }

    void Evaluate() override
    {
        GetValueInternal() = Get0()->GetValue() * Get1()->GetValue();
    }
};

class DivideNumber : public Number {
public:
    DivideNumber(Number* pvalue0, Number* pvalue1) :
        Number(pvalue0, pvalue1)
    {
    }

    Number* Get0() { return Number::Cast(GetChild(0)); }
    Number* Get1() { return Number::Cast(GetChild(1)); }

    void Evaluate() override
    {
        GetValueInternal() = Get0()->GetValue() / Get1()->GetValue();
    }
};

class SinNumber : public Number {
public:
    SinNumber(Number* pvalue0) :
        Number(pvalue0)
    {
    }

    Number* Get0() { return Number::Cast(GetChild(0)); }

    void Evaluate() override
    {
        GetValueInternal() = sin(Get0()->GetValue());
    }
};

class CosNumber : public Number {
public:
    CosNumber(Number* pvalue0) :
        Number(pvalue0)
    {
    }

    Number* Get0() { return Number::Cast(GetChild(0)); }

    void Evaluate() override
    {
        GetValueInternal() = cos(Get0()->GetValue());
    }
};

class OrNumber : public Number {
public:
    OrNumber(Number* pvalue0, Number* pvalue1) :
        Number(pvalue0, pvalue1)
    {
    }

    Number* Get0() { return Number::Cast(GetChild(0)); }
    Number* Get1() { return Number::Cast(GetChild(1)); }

    void Evaluate() override
    {
        GetValueInternal() =
            (float)(
                  ((DWORD)Get0()->GetValue())
                | ((DWORD)Get1()->GetValue())
            );
    }
};

class AndNumber : public Number {
public:
    AndNumber(Number* pvalue0, Number* pvalue1) :
        Number(pvalue0, pvalue1)
    {
    }

    Number* Get0() { return Number::Cast(GetChild(0)); }
    Number* Get1() { return Number::Cast(GetChild(1)); }

    void Evaluate() override
    {
        GetValueInternal() =
            (float)(
                  ((DWORD)Get0()->GetValue())
                & ((DWORD)Get1()->GetValue())
            );
    }
};

class XOrNumber : public Number {
public:
    XOrNumber(Number* pvalue0, Number* pvalue1) :
        Number(pvalue0, pvalue1)
    {
    }

    Number* Get0() { return Number::Cast(GetChild(0)); }
    Number* Get1() { return Number::Cast(GetChild(1)); }

    void Evaluate() override
    {
        GetValueInternal() =
            (float)(
                  ((DWORD)Get0()->GetValue())
                ^ ((DWORD)Get1()->GetValue())
            );
    }
};

class ModNumber : public Number {
public:
    ModNumber(Number* pvalue0, Number* pvalue1) :
        Number(pvalue0, pvalue1)
    {
    }

    Number* Get0() { return Number::Cast(GetChild(0)); }
    Number* Get1() { return Number::Cast(GetChild(1)); }

    void Evaluate() override
    {
        GetValueInternal() = mod(Get0()->GetValue(), Get1()->GetValue());
    }
};

class MinNumber : public Number {
public:
    MinNumber(Number* pvalue0, Number* pvalue1) :
        Number(pvalue0, pvalue1)
    {
    }

    Number* Get0() { return Number::Cast(GetChild(0)); }
    Number* Get1() { return Number::Cast(GetChild(1)); }

    void Evaluate() override
    {
        GetValueInternal() = min(Get0()->GetValue(), Get1()->GetValue());
    }
};

class MaxNumber : public Number {
public:
    MaxNumber(Number* pvalue0, Number* pvalue1) :
        Number(pvalue0, pvalue1)
    {
    }

    Number* Get0() { return Number::Cast(GetChild(0)); }
    Number* Get1() { return Number::Cast(GetChild(1)); }

    void Evaluate() override
    {
        GetValueInternal() = max(Get0()->GetValue(), Get1()->GetValue());
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// Number
//
//////////////////////////////////////////////////////////////////////////////

TRef<Number> Subtract(Number* pvalue1, Number* pvalue2)
{
    return new SubtractNumber(pvalue1, pvalue2);
}

TRef<Number> Add(Number* pvalue1, Number* pvalue2)
{
    return new AddNumber(pvalue1, pvalue2);
}

TRef<Number> Multiply(Number* pvalue1, Number* pvalue2)
{
    return new MultiplyNumber(pvalue1, pvalue2);
}

TRef<Number> Divide(Number* pvalue1, Number* pvalue2)
{
    return new DivideNumber(pvalue1, pvalue2);
}

TRef<Number> Or(Number* pvalue1, Number* pvalue2)
{
    return new OrNumber(pvalue1, pvalue2);
}

TRef<Number> And(Number* pvalue1, Number* pvalue2)
{
    return new AndNumber(pvalue1, pvalue2);
}

TRef<Number> XOr(Number* pvalue1, Number* pvalue2)
{
    return new XOrNumber(pvalue1, pvalue2);
}

TRef<Number> Mod(Number* pvalue1, Number* pvalue2)
{
    return new ModNumber(pvalue1, pvalue2);
}

TRef<Number> Min(Number* pvalue1, Number* pvalue2)
{
    return new MinNumber(pvalue1, pvalue2);
}

TRef<Number> Max(Number* pvalue1, Number* pvalue2)
{
    return new MaxNumber(pvalue1, pvalue2);
}

TRef<Number> Sin(Number* pvalue)
{
    return new SinNumber(pvalue);
}

TRef<Number> Cos(Number* pvalue)
{
    return new CosNumber(pvalue);
}

//////////////////////////////////////////////////////////////////////////////
//
// Boolean
//
//////////////////////////////////////////////////////////////////////////////

class AndBoolean : public Boolean {
public:
    AndBoolean(Boolean* pvalue0, Boolean* pvalue1) :
        Boolean(pvalue0, pvalue1)
    {
    }

    Boolean* Get0() { return Boolean::Cast(GetChild(0)); }
    Boolean* Get1() { return Boolean::Cast(GetChild(1)); }

    void Evaluate() override
    {
        GetValueInternal() =
               Get0()->GetValue()
            && Get1()->GetValue();
    }
};

class OrBoolean : public Boolean {
public:
    OrBoolean(Boolean* pvalue0, Boolean* pvalue1) :
        Boolean(pvalue0, pvalue1)
    {
    }

    Boolean* Get0() { return Boolean::Cast(GetChild(0)); }
    Boolean* Get1() { return Boolean::Cast(GetChild(1)); }

    void Evaluate() override
    {
        GetValueInternal() =
               Get0()->GetValue()
            || Get1()->GetValue();
    }
};

class NotBoolean : public Boolean {
public:
    NotBoolean(Boolean* pvalue0) :
        Boolean(pvalue0)
    {
    }

    Boolean* Get0() { return Boolean::Cast(GetChild(0)); }

    void Evaluate() override
    {
        GetValueInternal() = !(Get0()->GetValue());
    }
};

TRef<Boolean> And(Boolean* pvalue1, Boolean* pvalue2)
{
    return new AndBoolean(pvalue1, pvalue2);
}

TRef<Boolean> Or(Boolean* pvalue1, Boolean* pvalue2)
{
    return new OrBoolean(pvalue1, pvalue2);
}

TRef<Boolean> Not(Boolean* pvalue1)
{
    return new NotBoolean(pvalue1);
}

//////////////////////////////////////////////////////////////////////////////
//
// GetString
//
//////////////////////////////////////////////////////////////////////////////

std::string GetString(int indent, const std::string& str)
{
    //  , handle escape charaters within the string
    return "\"" + str + "\"";
}

std::string GetString(int indent, const Color& color)
{
    return
          "Color("
        + StrFromFloat(color.GetRed()  ) + ", "
        + StrFromFloat(color.GetGreen()) + ", "
        + StrFromFloat(color.GetBlue() ) + ")";
}

std::string GetString(int indent, const Point& point)
{
    return
          "Point("
        + StrFromFloat(point.X()) + ", "
        + StrFromFloat(point.Y()) + ")";
}

std::string GetString(int indent, const Rect& Rect)
{
    return
          "Rect("
        + StrFromFloat(Rect.XMin()) + ", "
        + StrFromFloat(Rect.YMin()) + ", "
        + StrFromFloat(Rect.XMax()) + ", "
        + StrFromFloat(Rect.YMax()) + ")";
}

std::string GetString(int indent, const Orientation& orient)
{
    return
          "Orientation("
        + GetString(indent, orient.GetUp()) + ", "
        + GetString(indent, orient.GetForward()) + ")";
}

std::string GetString(int indent, const Vector& vec)
{
    return
          "Vector("
        + StrFromFloat(vec.X()) + ", "
        + StrFromFloat(vec.Y()) + ", "
        + StrFromFloat(vec.Z()) + ")";
}

std::string GetString(int indent, float value)
{
    return StrFromFloat(value);
}

std::string GetString(int indent, bool value)
{
    return value ? "true" : "false";
}

std::string GetString(int indent, const Matrix& mat)
{
    std::string str;

    str = "Matrix(\n";
    str += Value::Indent(indent + 1) + StrFromFloat(mat[0][0]) + ", "+ StrFromFloat(mat[0][1]) + ", "+ StrFromFloat(mat[0][2]) + ", "+ StrFromFloat(mat[0][3]) + ",\n";
    str += Value::Indent(indent + 1) + StrFromFloat(mat[1][0]) + ", "+ StrFromFloat(mat[1][1]) + ", "+ StrFromFloat(mat[1][2]) + ", "+ StrFromFloat(mat[1][3]) + ",\n";
    str += Value::Indent(indent + 1) + StrFromFloat(mat[2][0]) + ", "+ StrFromFloat(mat[2][1]) + ", "+ StrFromFloat(mat[2][2]) + ", "+ StrFromFloat(mat[2][3]) + ",\n";
    str += Value::Indent(indent + 1) + StrFromFloat(mat[3][0]) + ", "+ StrFromFloat(mat[3][1]) + ", "+ StrFromFloat(mat[3][2]) + ", "+ StrFromFloat(mat[3][3]) + "\n";
    str += Value::Indent(indent) + ")";

    return str;
}

std::string GetString(int indent, const Matrix2& mat)
{
    return
          "Matrix2(\n"
        + Value::Indent(indent + 1) + StrFromFloat(mat[0][0]) + ", "+ StrFromFloat(mat[0][1]) + ", "+ StrFromFloat(mat[0][2]) + ",\n"
        + Value::Indent(indent + 1) + StrFromFloat(mat[1][0]) + ", "+ StrFromFloat(mat[1][1]) + ", "+ StrFromFloat(mat[1][2]) + ",\n"
        + Value::Indent(indent + 1) + StrFromFloat(mat[2][0]) + ", "+ StrFromFloat(mat[2][1]) + ", "+ StrFromFloat(mat[2][2]) + "\n"
        + Value::Indent(indent) + ")";
}

//////////////////////////////////////////////////////////////////////////////
//
// Write to binary file
//
//////////////////////////////////////////////////////////////////////////////

std::string GetFunctionName(const std::string& value)
{
    return std::string();
}

void Write(IMDLBinaryFile* pmdlFile, const std::string& value)
{
    pmdlFile->WriteString(value);
}

std::string GetFunctionName(float value)
{
    return std::string();
}

void Write(IMDLBinaryFile* pmdlFile, float value)
{
    pmdlFile->WriteNumber(value);
}

std::string GetFunctionName(bool value)
{
    return std::string();
}

void Write(IMDLBinaryFile* pmdlFile, bool value)
{
    pmdlFile->WriteBoolean(value);
}

std::string GetFunctionName(const Orientation& value)
{
    return "Orientation";
}

void Write(IMDLBinaryFile* pmdlFile, const Orientation& value)
{
    pmdlFile->WriteReference("Orientation");
    TRef<ZFile> pfile = pmdlFile->WriteBinary();
    pfile->Write((void*)&value, sizeof(value));
}

std::string GetFunctionName(const Rect& value)
{
    return "Rect";
}

void Write(IMDLBinaryFile* pmdlFile, const Rect& value)
{
    pmdlFile->WriteReference("Rect");
    TRef<ZFile> pfile = pmdlFile->WriteBinary();
    pfile->Write((void*)&value, sizeof(value));
}

std::string GetFunctionName(const Color& value)
{
    return "Color";
}

void Write(IMDLBinaryFile* pmdlFile, const Color& value)
{
    pmdlFile->WriteReference("Color");
    TRef<ZFile> pfile = pmdlFile->WriteBinary();
    pfile->Write((void*)&value, sizeof(value));
}

std::string GetFunctionName(const Point& value)
{
    return "Point";
}

void Write(IMDLBinaryFile* pmdlFile, const Point& value)
{
    pmdlFile->WriteReference("Point");
    TRef<ZFile> pfile = pmdlFile->WriteBinary();
    pfile->Write((void*)&value, sizeof(value));
}

std::string GetFunctionName(const Vector& value)
{
    return "Vector";
}

void Write(IMDLBinaryFile* pmdlFile, const Vector& value)
{
    pmdlFile->WriteReference("Vector");
    TRef<ZFile> pfile = pmdlFile->WriteBinary();
    pfile->Write((void*)&value, sizeof(value));
}

std::string GetFunctionName(const Matrix& value)
{
    return "Matrix";
}

void Write(IMDLBinaryFile* pmdlFile, const Matrix& value)
{
    pmdlFile->WriteReference("Matrix");
    TRef<ZFile> pfile = pmdlFile->WriteBinary();
    pfile->Write((void*)&value, sizeof(value));
}
