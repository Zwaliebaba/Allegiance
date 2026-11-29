//////////////////////////////////////////////////////////////////////////////
//
// Main function to include in a win32app
//
//////////////////////////////////////////////////////////////////////////////

int WINAPI Win32Main(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpszCmdLine, int nCmdShow);

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpszCmdLine, int nCmdShow)
{
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_WNDW);

    InitAllocs();

    // OleInitialize() is needed for Ole Drag and Drop

    OleInitialize(nullptr);
    //CoInitialize(NULL);

    int result = Win32Main(hInstance, hPrevInstance, lpszCmdLine, nCmdShow);

    OleUninitialize();
    //CoUninitialize();

    return result;
}

int main( int argc, char *argv[ ])
{
    std::string strCommandLine;

    for(int index = 1; index < argc; index++) {
        std::string str = argv[index];

        if (StrFind(str, ' ') == -1) {
            strCommandLine += std::string(argv[index]);
        } else {
            strCommandLine += "\"" + std::string(argv[index]) + "\"";
        }

        if (index < argc - 1) {
            strCommandLine += " ";
        }
    }

    return WinMain(GetModuleHandle(nullptr), nullptr, (char*)strCommandLine.c_str(), SW_SHOW);
}
