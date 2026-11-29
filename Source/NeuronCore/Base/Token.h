#ifndef _token_h_
#define _token_h_

//////////////////////////////////////////////////////////////////////////////
//
//  Translate escape sequences \?
//
//////////////////////////////////////////////////////////////////////////////

int TranslateCharacter(const char*& pcc);
int ReadHexNumber(const char*& pcc, int max = -1);

//////////////////////////////////////////////////////////////////////////////
//
//  Token
//
//////////////////////////////////////////////////////////////////////////////

class TextTokenImpl {
public:
    const int Null  ;
    const int String;
    const int Number;
    const int Symbol;

private:
    std::map<std::string, int> m_symbolMap;
    std::map<int, std::string> m_tokenMap;

    int     m_idFree;
    int     m_type;
    std::string m_string;
    float   m_numberValue;
    int     m_line;

    std::string m_strError;

    PCC  m_pcc;
    PCC  m_pccEnd;
    PCC  m_pccLine;
    PCC  m_pccStart;
    PCC  m_pccExpressionStart;

    bool ReadNumber(bool bExponent = false);
    bool ReadExponent();
    bool ReadString(char);
    bool ReadSymbol();
    bool SkipWhite();

    int GetLineNumber();
    int GetLineCharNumber();
    int GetCharNumber();

protected:
    TextTokenImpl(PCC pcc, int length);

    int AddSymbol(const std::string& str);
    int AddToken(const std::string& str);

    virtual bool IsSymbolChar(char ch);
    virtual int ParseToken(PCC& pcc);

public:
    ~TextTokenImpl();

    //
    // IToken members
    //

    void SetError(const std::string& szerror);
    void SetErrorUnexpected();
    bool Error();

    void Next();
    bool MoreTokens();
    bool Is(int id, bool bError);
    bool IsSymbol(std::string& str, bool bError);
    bool IsString(std::string& str, bool bError);
    bool IsNumber(float& number, bool bError);
};

//////////////////////////////////////////////////////////////////////////////
//
//  CommandLineToken
//
//////////////////////////////////////////////////////////////////////////////

class CommandLineToken {
private:
    PCC  m_pcc;
    PCC  m_pccEnd;

    void SkipWhite();
    bool ReadExponent(float& number);
    bool ReadNumber(float& number, bool bExponent = false);

public:
    CommandLineToken(PCC& pcc, int length);

    bool MoreTokens();
    bool IsMinus(std::string& str);
    bool IsString(std::string& str);
    bool IsNumber(float& number);
    void Skip();
};

#endif
