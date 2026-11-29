#ifndef _help_H_
#define _help_H_

//////////////////////////////////////////////////////////////////////////////
//
// Nav Pane
//
//////////////////////////////////////////////////////////////////////////////

class NavPane : public Pane {
public:
    virtual void                     SetTopic(const std::string& str)     = 0;
    virtual const std::string&           GetSecondary(const std::string& str) = 0;
    virtual TRef<IStringEventSource> GetEventSource()                 = 0;
};

void AddNavPaneFactory(INameSpace* pns);

//////////////////////////////////////////////////////////////////////////////
//
// Page Pane
//
//////////////////////////////////////////////////////////////////////////////

class PagePaneIncluder : public IObject {
public:
    virtual TRef<ZFile> Include(const std::string& str) = 0;
};

class PagePane : public Pane {
public:
    virtual void SetAttributes(
        IEngineFont* pfont,
        const Color& color,
        const Color& colorMain,
        const Color& colorSecondary,
        const Color& colorHighlight
    ) = 0;

    virtual void                     SetTopic(INameSpace* pns, const std::string& str)  = 0;
    virtual void                     SetTopicText(INameSpace* pns, const std::string& str) = 0;
    virtual TRef<IStringEventSource> GetMainLinkEventSource()      = 0;
    virtual TRef<IStringEventSource> GetSecondaryLinkEventSource() = 0;
    virtual void                     SetPagePaneIncluder(PagePaneIncluder* ppagePaneIncluder) = 0;
};

void AddPagePaneFactory(INameSpace* pns, Modeler* pmodeler);

//////////////////////////////////////////////////////////////////////////////
//
// Help
//
//////////////////////////////////////////////////////////////////////////////

class HelpPane : public Pane {
public:
    virtual void          SetTopic(const std::string& str)                                     = 0;
    virtual void          SetString(const std::string& strIdentifier, const std::string& strValue) = 0;
    virtual IEventSource* GetEventSourceClose()                                            = 0;
};

//////////////////////////////////////////////////////////////////////////////
//
// Help
//
//////////////////////////////////////////////////////////////////////////////

TRef<HelpPane> CreateHelpPane(Modeler* pmodeler, const std::string& strTopic, PagePaneIncluder* ppagePaneIncluder);
TRef<IPopup>   CreateMMLPopup(Modeler* pmodeler, const std::string& strTopic, bool bText);

#endif
