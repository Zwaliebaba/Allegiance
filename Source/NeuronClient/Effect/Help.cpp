#include "pch.h"

//////////////////////////////////////////////////////////////////////////////
//
// Help
//
//////////////////////////////////////////////////////////////////////////////

class HelpPaneImpl : 
    public HelpPane,
    public EventTargetContainer<HelpPaneImpl>
{
public:
    //////////////////////////////////////////////////////////////////////////////
    //
    // Types
    //
    //////////////////////////////////////////////////////////////////////////////

    class MainSink : public IStringEventSink {
    public:
        HelpPaneImpl* m_ppane;

        MainSink(HelpPaneImpl* ppane) :
            m_ppane(ppane)
        {
        }

        bool OnEvent(IStringEventSource* pevent, std::string str) override
        {
            m_ppane->OnMainTopic(str);
            return true;
        }
    };

    class SecondarySink : public IStringEventSink {
    public:
        HelpPaneImpl* m_ppane;

        SecondarySink(HelpPaneImpl* ppane) :
            m_ppane(ppane)
        {
        }

        bool OnEvent(IStringEventSource* pevent, std::string str) override
        {
            m_ppane->OnSecondaryTopic(str);
            return true;
        }
    };

private:
    //////////////////////////////////////////////////////////////////////////////
    //
    // members
    //
    //////////////////////////////////////////////////////////////////////////////

    TRef<Modeler>    m_pmodeler;
    TRef<INameSpace> m_pnsData;
    TRef<INameSpace> m_pns;
    TRef<ButtonPane> m_pbuttonBack;
    TRef<ButtonPane> m_pbuttonClose;
    TRef<PagePane>   m_ppageMain;
    TRef<PagePane>   m_ppageSecondary;
    TRef<NavPane>    m_pnavPane;
    std::vector<std::string> m_listHistory;
    TRef<ScrollPane> m_pscrollMain;
    TRef<ScrollPane> m_pscrollSecondary;

public:
    //////////////////////////////////////////////////////////////////////////////
    //
    // Constructor
    //
    //////////////////////////////////////////////////////////////////////////////

    HelpPaneImpl(Modeler* pmodeler, const std::string& strTopic, PagePaneIncluder* ppagePageIncluder) :
        m_pmodeler(pmodeler)
    {
        //
        // Exports
        //

        m_pnsData = pmodeler->CreateNameSpace("helpdata");

        //
        // Exports
        //

        m_pns = pmodeler->GetNameSpace("helppane");

        //
        // The Help pane
        //

        TRef<Pane> ppane;
        CastTo(ppane, m_pns->FindMember("helpPane"));
        InsertAtBottom(ppane);

        //
        // Buttons
        //

        CastTo(m_pbuttonBack, m_pns->FindMember("backButton"   ));
        AddEventTarget(&HelpPaneImpl::OnButtonBack, m_pbuttonBack->GetEventSource());

        CastTo(m_pbuttonClose, m_pns->FindMember("closeButton"));

        //
        // Default attributes
        //

        TRef<FontValue>  pfont;
        TRef<ColorValue> pcolor;
        TRef<ColorValue> pcolorMain;
        TRef<ColorValue> pcolorSecondary;
        TRef<ColorValue> pcolorHighlight;

        CastTo(pfont,           m_pns->FindMember("helpFont"          ));
        CastTo(pcolor,          m_pns->FindMember("helpColor"         ));
        CastTo(pcolorMain,      m_pns->FindMember("mainLinkColor"     ));
        CastTo(pcolorSecondary, m_pns->FindMember("secondaryLinkColor"));
        CastTo(pcolorHighlight, m_pns->FindMember("highlightColor"    ));

        //
        // The Nav pane
        //

        CastTo(m_pnavPane,       m_pns->FindMember("navPane"      ));

        //
        // PagePanes
        //

        CastTo(m_ppageMain,      m_pns->FindMember("mainPage"     ));
        CastTo(m_ppageSecondary, m_pns->FindMember("secondaryPage"));

        m_ppageMain->SetAttributes(
            pfont->GetValue(),
            pcolor->GetValue(),
            pcolorMain->GetValue(),
            pcolorSecondary->GetValue(),
            pcolorHighlight->GetValue()
        );

        m_ppageSecondary->SetAttributes(
            pfont->GetValue(),
            pcolor->GetValue(),
            pcolorMain->GetValue(),
            pcolorSecondary->GetValue(),
            pcolorHighlight->GetValue()
        );

        //
        // Includer
        //

        m_ppageMain     ->SetPagePaneIncluder(ppagePageIncluder);
        m_ppageSecondary->SetPagePaneIncluder(ppagePageIncluder);

        //
        // Scroll Bars
        //

        CastTo(m_pscrollMain,      (Pane*)m_pns->FindMember("mainPageScrollBar"));
        CastTo(m_pscrollSecondary, (Pane*)m_pns->FindMember("secondaryPageScrollBar"));

        //
        // Sink topic event
        //

        TRef<MainSink> psinkMain = new MainSink(this);

        m_ppageMain     ->GetMainLinkEventSource()->AddSink(psinkMain);
        m_ppageSecondary->GetMainLinkEventSource()->AddSink(psinkMain);
        m_pnavPane      ->GetEventSource()        ->AddSink(psinkMain);

        TRef<SecondarySink> psinkSecondary = new SecondarySink(this);

        m_ppageMain     ->GetSecondaryLinkEventSource()->AddSink(psinkSecondary);
        m_ppageSecondary->GetSecondaryLinkEventSource()->AddSink(psinkSecondary);

        //
        // Set the initial page
        //

        SetTopic(strTopic);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Implementation methods
    //
    //////////////////////////////////////////////////////////////////////////////

    void DoSetTopic()
    {
        const std::string& str = m_listHistory.back();

        m_pnavPane->SetTopic(str);
        m_ppageMain->SetTopic(m_pns, str);
        m_ppageSecondary->SetTopic(m_pns, m_pnavPane->GetSecondary(str));
        m_pscrollMain->SetPos(0);
        m_pscrollSecondary->SetPos(0);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Events
    //
    //////////////////////////////////////////////////////////////////////////////

    bool OnButtonBack()
    {
        if (m_listHistory.size() > 1) {
            m_listHistory.pop_back();
            DoSetTopic();
        }
        return true;
    }

    bool OnMainTopic(const std::string& str)
    {
        if (m_listHistory.back()   != str) {
            m_listHistory.push_back(str);
            DoSetTopic();
        }
        return true;
    }

    bool OnSecondaryTopic(const std::string& str)
    {
        m_ppageSecondary->SetTopic(m_pns, str);
        m_pscrollSecondary->SetPos(0);
        return true;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // HelpPane methods
    //
    //////////////////////////////////////////////////////////////////////////////

    IEventSource* GetEventSourceClose() override
    {
        return m_pbuttonClose->GetEventSource();
    }

    void SetTopic(const std::string& str) override
    {
        m_listHistory.clear();
        m_listHistory.push_back(str);
        DoSetTopic();
    }

    void SetString(const std::string& strIdentifier, const std::string& strValue) override
    {
        m_pnsData->AddMember(strIdentifier, new StringValue(strValue));
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Pane methods
    //
    //////////////////////////////////////////////////////////////////////////////

    void UpdateLayout() override
    {
        DefaultUpdateLayout();
    }

    void Paint(Surface* psurface) override
    {
        HelpPane::Paint(psurface);
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// Help
//
//////////////////////////////////////////////////////////////////////////////

TRef<HelpPane> CreateHelpPane(Modeler* pmodeler, const std::string& strTopic, PagePaneIncluder* ppagePageIncluder)
{
    return new HelpPaneImpl(pmodeler, strTopic, ppagePageIncluder);
}     