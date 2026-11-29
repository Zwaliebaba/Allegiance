#include "pch.h"

//////////////////////////////////////////////////////////////////////////////
//
// Engine App
//
//////////////////////////////////////////////////////////////////////////////

HRESULT EngineApp::Initialize(const std::string& strCommandLine)
{
    //
    // Initialize the pane code
    //

    Pane::Initialize();

    //
    // Create the engine
    //

    m_pengine = CreateEngine();

    if (!m_pengine->IsValid()) {
        return E_FAIL;
    }

    //
    // Create the modeler
    //

    m_pmodeler = Modeler::Create(m_pengine);

    //
    // Create the popup container
    //

    m_ppopupContainer = CreatePopupContainer();

    return S_OK;
}

void EngineApp::Terminate()
{
    if (m_pmodeler)
        m_pmodeler->Terminate();
    if (m_pengine)
        m_pengine->Terminate();

    m_pmodeler = nullptr;
    m_pengine = nullptr;

    Win32App::Terminate();
}

void EngineApp::SetMouse(MouseInputStream* pmouse)
{
    m_pmouse = pmouse;
}

int EngineApp::OnException(DWORD code, ExceptionData* pdata)
{
    if (m_pengine && m_pengine->IsFullscreen()) {
        m_pengine->DebugSetWindowed();
        if (m_pmouse) {
            m_pmouse->SetEnabled(false);
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

#ifdef _DEBUG
    bool EngineApp::OnAssert(const char* psz, const char* pszFile, int line, const char* pszModule)
    {
        OnException(0, NULL);
        return Win32App::OnAssert(psz, pszFile, line, pszModule);
    }
#endif
