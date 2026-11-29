#ifndef _namespace_h_
#define _namespace_h_

//////////////////////////////////////////////////////////////////////////////
//
// NameSpace
//
//////////////////////////////////////////////////////////////////////////////

class IEngineFont;
class Image;
class Geo;
class MDLType;

class INameSpace : public IObject {
public:
    virtual const std::string&   GetName()                                           = 0;

    virtual void             AddMember(const std::string& strName, IObject* pobject) = 0;
    virtual IObject*         FindMember(const std::string& strName)                  = 0;
    virtual IObject*         FindMemberLocal(const std::string& strName)             = 0;
    virtual IObject*         FindMemberAndNameSpace(const std::string& str, INameSpace*& pns) = 0;

    virtual void             AddType(const std::string& strName, MDLType* ptype)     = 0;
    virtual MDLType*         FindType(const std::string& strName)                    = 0;
    virtual MDLType*         FindTypeLocal(const std::string& strName)               = 0;

    virtual void             WriteTypeHeader(ZFile* pfile)                       = 0;
    virtual void             WriteToTextFile(int indent, ZFile* pfile)           = 0;
    virtual void             WriteToBinaryFile(ZFile* pfile)                     = 0;


    float FindNumber(const std::string& strName, float valueDefault = 0)
    {
        TRef<Number> pnumber; CastTo(pnumber, FindMember(strName));
        return pnumber->GetValue();
        //return pnumber ? pnumber->GetValue() : valueDefault;
    }

    bool FindBoolean(const std::string& strName, bool valueDefault = false)
    {
        TRef<Boolean> pvalue; CastTo(pvalue, FindMember(strName));
        return pvalue->GetValue();
        //return pvalue ? pvalue->GetValue() : valueDefault;
    }

    IEngineFont* FindFont(const std::string& strName, IEngineFont* valueDefault = nullptr)
    {
        TRef<FontValue> pvalue; CastTo(pvalue, FindMember(strName));
        return pvalue->GetValue();
        //return pvalue ? pvalue->GetValue() : valueDefault;
    }

    IObjectList* FindList(const std::string& strName)
    {
        TRef<IObjectList> pvalue; CastTo(pvalue, FindMember(strName));
        return pvalue;
    }

    const std::string& FindString(const std::string& strName, const std::string& valueDefault = std::string())
    {
        TRef<StringValue> pvalue; CastTo(pvalue, FindMember(strName));
        return pvalue->GetValue();
        //return pvalue ? pvalue->GetValue() : valueDefault;
    }

    const Color& FindColor(const std::string& strName, const Color& valueDefault = Color::White())
    {
        TRef<ColorValue> pvalue; CastTo(pvalue, FindMember(strName));
        return pvalue->GetValue();
        //return pvalue ? pvalue->GetValue() : valueDefault;
    }

    const Point& FindPoint(const std::string& strName, const Point& valueDefault = Point(0, 0))
    {
        TRef<PointValue> pvalue; CastTo(pvalue, FindMember(strName));
        return pvalue->GetValue();
        //return pvalue ? pvalue->GetValue() : valueDefault;
    }

    WinPoint FindWinPoint(const std::string& strName, const WinPoint& valueDefault = WinPoint(0, 0))
    {
        TRef<PointValue> pvalue; CastTo(pvalue, FindMember(strName));
        return WinPoint::Cast(pvalue->GetValue());
        //return pvalue ? WinPoint::Cast(pvalue->GetValue()) : valueDefault;
    }

    const Vector& FindVector(const std::string& strName, const Vector& valueDefault = Vector(0, 0, 0))
    {
        TRef<VectorValue> pvalue; CastTo(pvalue, FindMember(strName));
        return pvalue->GetValue();
        //return pvalue ? pvalue->GetValue() : valueDefault;
    }

    TRef<Image> FindImage(const std::string& strName)
    {
        TRef<Image> pvalue; CastTo(pvalue, (Value*)FindMember(strName));
        return pvalue;
    }

    TRef<Geo> FindGeo(const std::string& strName)
    {
        TRef<Geo> pvalue; CastTo(pvalue, (Value*)FindMember(strName));
        return pvalue;
    }

};

typedef TList<TRef<INameSpace> > INameSpaceList;

#endif
