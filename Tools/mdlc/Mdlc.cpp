//////////////////////////////////////////////////////////////////////////////
//
// MDL Compiler
//
//////////////////////////////////////////////////////////////////////////////

#include "pch.h"

//////////////////////////////////////////////////////////////////////////////
//
// The main entry point
//
//////////////////////////////////////////////////////////////////////////////

#include "Main.h"

//////////////////////////////////////////////////////////////////////////////
//
// ModelerSite
//
//////////////////////////////////////////////////////////////////////////////

class ModelerSiteImpl : public ModelerSite {
public:
    void Error(const ZString& str) override
    {
        printf(str.c_str());
        printf("\n");
        fflush(stdout);
        _exit(1);   // was 0, which hid failures from the build
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// MDLC Application
//
//////////////////////////////////////////////////////////////////////////////

class MDLCApp : public EffectApp {
public:
    static void Fail(const ZString& str)
    {
        printf(("mdlc: " + str + "\n").c_str());
        fflush(stdout);
        _exit(1);
    }

    // Engine warnings (e.g. a substituted font) go to the build log, in the
    // "origin : warning : text" form MSBuild picks up; other debug output stays
    // in the debugger.
    void DebugOutput(const char* psz) override
    {
        EffectApp::DebugOutput(psz);
        if (strncmp(psz, "warning: ", 9) == 0)
            printf("mdlc : warning : %s", psz + 9);
    }

    // -fontdir <dir>: make the fonts in <dir> available to this process only,
    // so font.mdl gets the faces fontsource.mdl names without installing them.
    static void LoadFonts(const ZString& strDir)
    {
        int count = 0;
        const char* patterns[] = { "*.ttf", "*.otf", "*.fon" };
        for (int i = 0; i < ARRAYSIZE(patterns); i++) {
            WIN32_FIND_DATA data;
            HANDLE hfind = FindFirstFile((strDir + "\\" + patterns[i]).c_str(), &data);
            if (hfind == INVALID_HANDLE_VALUE)
                continue;
            do {
                if (AddFontResourceEx((strDir + "\\" + data.cFileName).c_str(), FR_PRIVATE, nullptr) != 0)
                    count++;
                else
                    printf("mdlc : warning : could not load font %s\\%s\n", strDir.c_str(), data.cFileName);
            } while (FindNextFile(hfind, &data));
            FindClose(hfind);
        }
        printf("mdlc: loaded %d fonts from %s\n", count, strDir.c_str());
    }

    static void Write(INameSpace* pns, const ZString& strOutput)
    {
        TRef<ZFile> pfile = new ZWriteFile(strOutput);
        if (!pfile->IsValid())
            Fail("cannot write " + strOutput);
        pns->WriteToBinaryFile(pfile);
    }

    void DoCompile(const PathString& strInput, const PathString& strOutput)
    {
        //
        // Get the basename
        //

        ZString strName       = strInput.GetName();
        ZString strOutputName = strOutput.GetName();

        //
        // Load an mdl file
        //

        TRef<INameSpace> pns = GetModeler()->GetNameSpace(strInput);

        if (pns) {
            //
            // Save the file in mdl format
            //

            Write(pns, strOutput);

            //
            // Load the compiled mdl file to make sure there are no errors.
            //

            GetModeler()->UnloadNameSpace(strOutput);
            TRef<INameSpace> pnsReloaded = GetModeler()->GetNameSpace(strOutput);
            ZAssert(pnsReloaded != NULL);
            GetModeler()->UnloadNameSpace(strOutput);
            GetModeler()->UnloadNameSpace(strInput);
        }
    }

    void DoInfo(const ZString& strInput)
    {
        TRef<INameSpace> pns = GetModeler()->GetNameSpace(strInput);

        if (pns) {
            TRef<Geo> pgeo; CastTo(pgeo, pns->FindMemberLocal("object"));
            TRef<LODGeo> plodGeo; CastTo(plodGeo, pgeo);

            if (plodGeo) {
                printf(plodGeo->GetInfo().c_str());
                return;
            }

            printf("mdlc: Unrecognized object type. No info avaliable");
        }
    }

    void DoGenHeader(const ZString& strInput, const ZString& strOutput)
    {
        TRef<INameSpace> pns = GetModeler()->GetNameSpace(strInput);

        if (pns) {
            TRef<ZFile> pfile = new ZWriteFile(strOutput);

            pns->WriteTypeHeader(pfile);
        }
    }

    void DoOptimize(const ZString& strInput, const ZString& strOutput)
    {
        printf((ZString("Optimizing ") + strInput + "\n").c_str());

        //
        // Load an mdl file
        //

        TRef<INameSpace> pns = GetModeler()->GetNameSpace(strInput);

        if (pns) {
            //
            // Optimize it
            //

            TRef<Number> pnumber = Number::Cast(pns->FindMember("frame"));
            TRef<Geo>    pgeo    = Geo::Cast(pns->FindMember("object"));

            TRef<INameSpace> pnsThing = OptimizeThingGeo(strOutput, pgeo, pnumber);

            if (pnsThing) {
                //
                // Save the file in mdl format
                //

                Write(pnsThing, strOutput + ".mdl");

                //
                // Load the optimized mdl file to make sure there are no errors.
                //

                GetModeler()->UnloadNameSpace(strOutput);
                TRef<INameSpace> pnsReloaded = GetModeler()->GetNameSpace(strOutput);
                ZAssert(pnsReloaded != NULL);
                GetModeler()->UnloadNameSpace(strOutput);
                GetModeler()->UnloadNameSpace(strInput);
            } else {
                Fail("cannot optimize " + strInput);
            }
        }
    }

    HRESULT Initialize(const std::string& strCommandLine) override
    {
        // Unbuffered, so the last line printed before a crash shows how far a
        // batch got (stdout is a pipe under MSBuild, hence fully buffered).
        setvbuf(stdout, nullptr, _IONBF, 0);

        if (FAILED(EffectApp::Initialize(strCommandLine + " -software")))
            Fail("engine initialization failed");

        GetModeler()->SetSite(new ModelerSiteImpl());

        //
        // -batch <file>: run each line of the file as a command line, so a
        // whole art build pays for engine start-up once.
        //

        {
            PCC pcc = strCommandLine.c_str();
            CommandLineToken token(pcc, (int)strCommandLine.size());
            ZString str;
            ZString strFile;

            if (token.IsMinus(str) && str == "batch") {
                if (!token.IsString(strFile))
                    Fail("usage: mdlc -batch <file>");

                FILE* f = fopen(strFile.c_str(), "r");
                if (f == nullptr)
                    Fail("cannot open " + strFile);

                char line[4096];
                int count = 0;
                while (fgets(line, sizeof(line), f)) {
                    int length = (int)strlen(line);
                    while (length > 0 && (line[length - 1] == '\n' || line[length - 1] == '\r' || line[length - 1] == ' '))
                        line[--length] = 0;
                    if (length == 0 || line[0] == '#')
                        continue;
                    if (FAILED(RunCommand(ZString(line))))
                        Fail(ZString("bad command in ") + strFile + ": " + line);
                    count++;
                }
                fclose(f);
                printf("mdlc: %d commands\n", count);
                return S_FALSE;
            }
        }

        if (FAILED(RunCommand(strCommandLine)))
            Fail("usage: mdlc [-fontdir dir] [-artpath dir] [-optimize | -info | -genheader | -batch] input [output]");

        return S_FALSE;
    }

    HRESULT RunCommand(const ZString& strCommandLine)
    {
        {
            //
            // Parse the command line
            //

            PCC pcc = strCommandLine.c_str();
            CommandLineToken token(pcc, (int)strCommandLine.size());

            while (token.MoreTokens()) {
                ZString str;

                if (token.IsMinus(str)) {
                    if (str == "fontdir") {
                        ZString strDir;
                        if (!token.IsString(strDir))
                            return E_FAIL;
                        LoadFonts(strDir);
                        continue;   // the command itself follows
                    } else if (str == "artpath") {
                        // -artpath <dir>: look art up in <dir>'s folders
                        // (ArtFolders.h) instead of the working directory's;
                        // outputs are still written to the working directory
                        ZString strDir;
                        if (!token.IsString(strDir))
                            return E_FAIL;
                        GetModeler()->SetArtPath(PathString(strDir));
                        continue;   // the command itself follows
                    } else if (str == "optimize") {
                        ZString strInput;
                        ZString strOutput;
                        if (token.IsString(strInput)) {
                            if (token.IsString(strOutput)) {
                                DoOptimize(strInput, strOutput);
                                return S_FALSE;
                            }
                        }
                    } else if (str == "info") {
                        ZString strInput;
                        if (token.IsString(strInput)) {
                            DoInfo(strInput);
                            return S_FALSE;
                        }
                    } else if (str == "genheader") {
                        ZString strInput;
                        ZString strOutput;
                        if (token.IsString(strInput)) {
                            if (token.IsString(strOutput)) {
                                DoGenHeader(strInput, strOutput);
                                return S_FALSE;
                            }
                        }
                    }
                } else {
                    ZString strInput;
                    ZString strOutput;
                    if (token.IsString(strInput)) {
                        if (token.IsString(strOutput)) {
                            DoCompile(strInput, strOutput);
                            return S_FALSE;
                        }
                    }

                    return E_FAIL;                        
                }
            }
        }

        return E_FAIL;
    }

    void Terminate() override
    {
        EffectApp::Terminate();
    }
} g_app;
