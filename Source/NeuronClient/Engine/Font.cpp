#include "pch.h"
#include "D3D11Engine.h"

//////////////////////////////////////////////////////////////////////////////
//
// Fonts
//
//////////////////////////////////////////////////////////////////////////////

class FontImpl : public IEngineFont {
private:
    //////////////////////////////////////////////////////////////////////////////
    //
    // Types
    //
    //////////////////////////////////////////////////////////////////////////////

    class CharData {
    public:
        WinPoint m_size;
        int      m_offset;
    };

    //////////////////////////////////////////////////////////////////////////////
    //
    // Data members
    //
    //////////////////////////////////////////////////////////////////////////////

    int               m_height;
    int               m_width;
    CharData          m_data[256];
    BYTE*             m_pdata;
    int               m_dataSize;

    //
    // Glyph atlas for drawing into GPU surfaces: 16 x 16 cells, each as wide
    // as the widest glyph's whole bytes, so the bits past a glyph's width
    // that the CPU path also drew are kept
    //

    TRef<ID3D11ShaderResourceView> m_patlas;
    D3D11Device*      m_patlasDevice;
    int               m_atlasGeneration;
    WinPoint          m_sizeAtlas;
    int               m_cellWidth;

    //////////////////////////////////////////////////////////////////////////////
    //
    // Private members
    //
    //////////////////////////////////////////////////////////////////////////////

    void FillFontData(HFONT hfont)
    {
        int length = 0;
        int index;

        //
        // figure out the total data size
        //

        for (index = 0; index < 256; index++) {
            int xsize = m_data[index].m_size.X();
            int ysize = m_data[index].m_size.Y();

            m_data[index].m_offset = length;

            length += ((xsize + 7) / 8) * ysize;
        }

        //
        // Allocate the data
        //

        m_dataSize = (length + 3) & (~3);
        m_pdata    = new BYTE[m_dataSize];

        //
        // Create a dib section to get the characters with
        //

        class MyHeader {
        public:
            BITMAPINFOHEADER bmih;
            RGBQUAD          colors[256];
        } bmih;

        bmih.bmih.biSize          = sizeof(BITMAPINFOHEADER);
        bmih.bmih.biWidth         = m_width; 
        bmih.bmih.biHeight        = -m_height; 
        bmih.bmih.biPlanes        = 1; 
        bmih.bmih.biBitCount      = 8; 
        bmih.bmih.biCompression   = BI_RGB; 
        bmih.bmih.biSizeImage     = 0; 
        bmih.bmih.biXPelsPerMeter = 0; 
        bmih.bmih.biYPelsPerMeter = 0; 
        bmih.bmih.biClrUsed       = 0; 
        bmih.bmih.biClrImportant  = 0; 

        for (index = 0; index < 256; index++) {
            bmih.colors[index].rgbBlue     = index;
            bmih.colors[index].rgbGreen    = index;
            bmih.colors[index].rgbRed      = index;
            bmih.colors[index].rgbReserved = 0;
        }

        BYTE*   pbits;
        HBITMAP hbitmap = 
            ::CreateDIBSection(
                nullptr,
                (BITMAPINFO*)&bmih,
                DIB_RGB_COLORS,
                (void**)&pbits,
                nullptr,
                0
            );
        ZAssert(hbitmap != NULL);

        HDC hdcBitmap = ::CreateCompatibleDC(nullptr);
        ZAssert(hdcBitmap != NULL);
        HBITMAP hbitmapOld = (HBITMAP)::SelectObject(hdcBitmap, hbitmap);
        ZAssert(hbitmapOld != NULL);
        HFONT hfontOld = (HFONT)::SelectObject(hdcBitmap, hfont);
        ZVerify(hfontOld != nullptr);
        ZVerify(::SetBkMode(hdcBitmap, TRANSPARENT));
        ZVerify(::SetTextColor(hdcBitmap, Color::White().MakeCOLORREF()) != CLR_INVALID);
        ZVerify(::SetBkColor  (hdcBitmap, Color::Black().MakeCOLORREF()) != CLR_INVALID);

        //
        // Get the character bitmaps
        //

        BYTE* pdata = m_pdata;
        int scanBytes = ((m_width + 3) / 4) * 4;

        for (index = 0; index < 256; index++) {
            int xsize = m_data[index].m_size.X();
            int ysize = m_data[index].m_size.Y();
            unsigned char ch = index;

            WinRect rectBitmap(0, 0, m_width, m_height);   // a WinRect is a RECT
            ZVerify(::FillRect(
                hdcBitmap, 
                &rectBitmap, 
                (HBRUSH)::GetStockObject(BLACK_BRUSH)
            ));
            ZVerify(::TextOut(hdcBitmap, 0, 0, (PCC)&ch, 1));

            //
            // pull out the data 
            //

            int xbytes = (xsize + 7) / 8;
            for (int yindex = 0; yindex < ysize; yindex++) {
                for (int xbyte = 0; xbyte < xbytes; xbyte++) {
                    WORD word = 0;
                    for (int xbit = 0; xbit < 8; xbit++) {
                        if (pbits[yindex * scanBytes + xbyte * 8 + xbit] == 0xff) {
                            word |= 0x100;
                        }
                        word >>= 1;
                    }    
                    *pdata = (BYTE)word;
                    pdata++;
                }
            }
        }
        ZAssert(pdata == m_pdata + length);

        //
        // Release the DC we created
        //

        ZVerify(::SelectObject(hdcBitmap, hfontOld));
        ZVerify(::SelectObject(hdcBitmap, hbitmapOld));
        ZVerify(::DeleteDC(hdcBitmap));
        ZVerify(::DeleteObject(hbitmap));
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // 
    //
    //////////////////////////////////////////////////////////////////////////////

    void GetSizes(HFONT hfont)
	{
        HDC hdc = ::GetDC(nullptr);
        ZVerify(hdc != nullptr);

        HFONT hfontOld = (HFONT)::SelectObject(hdc, hfont);
        ZVerify(hfontOld != nullptr);

        //
        // Get the character widths, offsets
        //

        m_height = 0;
        m_width  = 0;
        int index;

        for (index = 0; index < 256; index++) {
            SIZE size;
            unsigned char ch = index;

            ZVerify(::GetTextExtentPoint(
                hdc,
                (PCC)&ch,
                1,
                &size
            ));

            m_data[index].m_size   = WinPoint(size.cx, size.cy);

            m_height = max(m_height, size.cy);
            m_width  = max(m_width,  size.cx);
        }

        //
        // release the hdc
        //

        ZVerify(::SelectObject(hdc, hfontOld));
        ZVerify(::ReleaseDC(nullptr, hdc));
    
        //
        // Make that all of the value GDI returned to us are good
        //

        // Current GDI reports zero width for some characters (control and
        // format characters such as the soft hyphen); FillFontData copes with
        // an empty glyph, so only negative widths are an error.
        for (index = 0; index < 256; index++) {
            ZAssert(m_data[index].m_size.X() >= 0           );
            ZAssert(m_data[index].m_size.X() <  m_height * 4);
            ZAssert(m_data[index].m_size.Y() == m_height    );
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // 
    //
    //////////////////////////////////////////////////////////////////////////////

public:
    FontImpl(HFONT hfont) :
        m_pdata(nullptr),
        m_patlasDevice(nullptr),
        m_atlasGeneration(-1),
        m_cellWidth(0)
    {
        GetSizes(hfont);
        FillFontData(hfont);
        ZVerify(::DeleteObject(hfont));
    }

    FontImpl(IBinaryReaderSite* psite) :
        m_patlasDevice(nullptr),
        m_atlasGeneration(-1),
        m_cellWidth(0)
    {
        m_height = psite->GetDWORD();
        m_width  = psite->GetDWORD();
        m_dataSize = psite->GetDWORD();

        memcpy(m_data, psite->GetPointer(), sizeof(m_data));
        psite->MovePointer(sizeof(m_data));

        m_pdata = new BYTE[m_dataSize]; 
        memcpy(m_pdata, psite->GetPointer(), m_dataSize);
        psite->MovePointer(m_dataSize);
    }

    ~FontImpl()
    {
        if (m_pdata) {
            delete [] m_pdata;
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // members
    //
    //////////////////////////////////////////////////////////////////////////////

    void Write(IMDLBinaryFile* pmdlFile)
    {
        pmdlFile->WriteReference("ImportFont");
        TRef<ZFile> pfile = pmdlFile->WriteBinary();

        pfile->Write(m_height);
        pfile->Write(m_width);
        pfile->Write(m_dataSize);
        pfile->Write(m_data, sizeof(m_data));
        pfile->Write(m_pdata, m_dataSize);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // IEngineFont members
    //
    //////////////////////////////////////////////////////////////////////////////

    int GetHeight() override
    {
        return m_height;
    }

    WinPoint GetTextExtent(const std::string& str) override
    {
        int count = (int)str.size();
        int width = 0;

        for (int index = 0; index < count; index++) {
            if (str[index] == START_COLOR_CODE)
                index += 10 - 1;
            else if (str[index] == END_COLOR_CODE)
                index += 2 - 1;
            else
                width += m_data[(BYTE)str[index]].m_size.X();
        }

        return WinPoint(width, m_height);
    }

    WinPoint GetTextExtent(const char* sz) override
    {
        int count = strlen(sz);
        int width = 0;

        for (int index = 0; index < count; index++) {
            if (sz[index] == START_COLOR_CODE)
                index += 10 - 1;
            else if (sz[index] == END_COLOR_CODE)
                index += 2 - 1;
            else
                width += m_data[(BYTE)sz[index]].m_size.X();
        }

        return WinPoint(width, m_height);
    }

    int GetMaxTextLength(const std::string& str, int maxWidth, bool bLeft) override
    {
        int count = (int)str.size();
        int width = 0;

        for (int index = 0; index < count; index++) {
            int ichar = bLeft ? index : count - (index + 1);
            // note that this method is not adjusted to account for colored text, since it
            // may work backwards across the string, resulting in a difficult case that I
            // don't think is causing problems right now, ergo no need to fix it.
            width += m_data[(BYTE)str[ichar]].m_size.X();
            if (width > maxWidth)
                return index;
        }

        return count;
    }

    void DrawClippedChar(
        const WinRect& rectClip, 
        byte ch, 
        int ytop, 
        int ysize, 
        int x, BYTE* 
        pdestTop, 
        DWORD pixel, 
        int pixelBytes,
        int pitchDest
    ) {
        const CharData& charData  = m_data[ch];
        int             xsizeChar = charData.m_size.X();

        //
        // figure out the left and right clipping
        //

        int xleft;
        
        if (x < rectClip.XMin()) {
            xleft = rectClip.XMin() - x;
        } else {
            xleft = 0;
        }

        int xright;

        if (x + xsizeChar > rectClip.XMax()) {
            xright = rectClip.XMax() - x;
        } else {
            xright = xsizeChar;
        }

        //
        // pointers
        //

        int   bytesSource         = (xsizeChar + 7) / 8;
        BYTE* psourceStart        = 
              m_pdata 
            + charData.m_offset 
            + bytesSource * ytop;
        BYTE* pdestStart          = pdestTop + (x + xleft) * pixelBytes;

        //
        // copy bits between xleft and xright
        //
        
        for (int scans = ysize; scans > 0; scans--) {
            BYTE* psource = psourceStart;
            BYTE* pdest   = pdestStart;
            int  ibit     = 0;
            BYTE byte     = *psource;
            psource++;

            //
            // skip clipped left bits
            //

            while (ibit < xleft) {
                byte = byte >> 1;
                ibit++;
                if ((ibit & 0x7) == 0) {
                    byte = *psource;
                    psource++;
                }
            }

            //
            // render bits between xleft and xright
            //

            while (ibit < xright) {
                if (byte & 1) {
                    if (pixelBytes == 4) {
                        *(DWORD*)pdest = pixel;
                    } else {
                        *(WORD*)pdest = (WORD)pixel;
                    }
                }

                pdest += pixelBytes;
                byte   = byte >> 1;
                ibit  += 1;
                if ((ibit & 0x7) == 0) {
                    byte = *psource;
                    psource++;
                }
            }

            psourceStart += bytesSource;
            pdestStart   += pitchDest;
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Text on the GPU: the same layout as DrawStringHandled, one quad per
    // glyph from the atlas, clipped by the scissor instead of per character
    //
    //////////////////////////////////////////////////////////////////////////////

    bool EnsureAtlas(D3D11Device* pdevice)
    {
        if (
               m_patlas != nullptr
            && m_patlasDevice == pdevice
            && m_atlasGeneration == pdevice->GetGeneration()
        ) {
            return true;
        }

        m_patlas = nullptr;

        int cellWidth = 8;

        for (int index = 0; index < 256; index++) {
            cellWidth = max(cellWidth, ((m_data[index].m_size.X() + 7) / 8) * 8);
        }

        WinPoint size(16 * cellWidth, 16 * m_height);

        if (size.Y() <= 0) {
            return false;
        }

        std::vector<BYTE> pixels(size.X() * size.Y(), 0);

        for (int index = 0; index < 256; index++) {
            const CharData& charData = m_data[index];
            int   xbytes  = (charData.m_size.X() + 7) / 8;
            int   ysize   = charData.m_size.Y();
            int   x0      = (index % 16) * cellWidth;
            int   y0      = (index / 16) * m_height;
            BYTE* psource = m_pdata + charData.m_offset;

            for (int y = 0; y < ysize && y < m_height; y++) {
                for (int xbyte = 0; xbyte < xbytes; xbyte++) {
                    BYTE bits = psource[y * xbytes + xbyte];

                    for (int xbit = 0; xbit < 8; xbit++) {
                        if (bits & (1 << xbit)) {
                            pixels[(y0 + y) * size.X() + x0 + xbyte * 8 + xbit] = 0xff;
                        }
                    }
                }
            }
        }

        m_patlas = D3D11CreateAtlas(pdevice, pixels.data(), size);

        if (m_patlas == nullptr) {
            return false;
        }

        m_patlasDevice    = pdevice;
        m_atlasGeneration = pdevice->GetGeneration();
        m_sizeAtlas       = size;
        m_cellWidth       = cellWidth;
        return true;
    }

    //
    // Colour codes nest: START pushes a colour, END returns to the enclosing
    // one, and an END at the outermost level ends the string, as the
    // recursive CPU version did.
    //

    bool DrawStringGpu(
              Surface*  psurface,
        const WinPoint& point,
        const WinRect&  rectClip,
        const std::string&  str,
        const Color&    color
    ) {
        PrivateSurface* pprivate; CastTo(pprivate, psurface);

        if (!pprivate->UsesGpu()) {
            return false;
        }

        PrivateEngine* pengine; CastTo(pengine, psurface->GetEngine());
        D3D11Device*   pdevice = pengine->GetD3D11Device();

        if (pdevice == nullptr || !EnsureAtlas(pdevice)) {
            return false;
        }

        D3D11Target* ptarget = pprivate->BeginGpuDraw();

        if (ptarget == nullptr) {
            return false;
        }

        std::vector<D3D11Glyph> glyphs;
        std::vector<DWORD>      colors;

        glyphs.reserve((int)str.size());

        DWORD colorCurrent = D3D11MakeBGRA(color);
        int   length       = (int)str.size();
        int   ichar        = 0;
        int   x            = point.X();

        while (ichar < length) {
            BYTE ch = str[ichar];

            if (ch == START_COLOR_CODE) {
                ichar += 2;
                colors.push_back(colorCurrent);
                colorCurrent = D3D11MakeBGRA(ReadColor(str, ichar));
                continue;
            }

            if (ch == END_COLOR_CODE) {
                ichar += 2;

                if (colors.empty()) {
                    break;
                }

                colorCurrent = colors.back();
                colors.pop_back();
                continue;
            }

            const CharData& charData = m_data[ch];
            int             xsize    = charData.m_size.X();

            if (xsize > 0) {
                int        width = ((xsize + 7) / 8) * 8;
                int        xcell = (ch % 16) * m_cellWidth;
                int        ycell = (ch / 16) * m_height;
                D3D11Glyph glyph;

                glyph.m_rectDest  = WinRect(x, point.Y(), x + width, point.Y() + m_height);
                glyph.m_rectAtlas = WinRect(xcell, ycell, xcell + width, ycell + m_height);
                glyph.m_color     = colorCurrent;

                glyphs.push_back(glyph);
            }

            x += xsize;
            ichar++;
        }

        D3D11DrawGlyphs(pdevice, ptarget, m_patlas, m_sizeAtlas, glyphs.data(), (int)glyphs.size(), rectClip);
        return true;
    }

    void DrawString(
              Surface*  psurface, 
        const WinPoint& point, 
        const WinRect&  rectClip,
        const std::string&  str, 
        const Color&    color
    ) override {
        if ((int)str.size() == 0) {
            return;
        }

        if (DrawStringGpu(psurface, point, rectClip, str, color)) {
            return;
        }

        //
        // are we clipped in the y direction?
        //

        int ytop    = 0;
        int ybottom = m_height;

        //
        // is the top clipped?
        //

        if (point.Y() < rectClip.YMin()) {
            ytop = rectClip.YMin() - point.Y();
        }

        //
        // is the bottom clipped?
        //

        if (point.Y() + m_height > rectClip.YMax()) {
            ybottom = rectClip.YMax() - point.Y();
        } 

        //
        // figure out the total number of scan lines to draw
        //

        int ysize = ybottom - ytop;

        if (ysize <= 0) {
            //
            // clipped in y, nothing to draw
            //

            return;
        }

        //
        // Get a pointer to the destination memory
        //

        BYTE* pdestTop = 
              psurface->GetWritablePointer() 
            + (point.Y() + ytop) * psurface->GetPitch();

        //
        // All access to the surface needs to be inside an exception handler
        //

        __try {
            int ichar = 0;
            int x = point.X ();
            DrawStringHandled(
                psurface, 
                x, 
                rectClip,
                str, 
                color,
                pdestTop,
                ytop,
                ybottom,
                ysize,
                ichar
            );
        } __except (true) {
            //
            // DDraw took away our access to some video memory.  Ignore the exception
            // and continue.
            //
        }

        psurface->ReleasePointer();
    }

    int  HexDigitToInt (int hexDigit)
    {
        if (isdigit (hexDigit))
            return hexDigit - '0';
        else if (isxdigit (hexDigit))
            return (tolower (hexDigit) - 'a') + 10;
        else
            return -1;
    }

    int ReadHexPair (const std::string& str, int& ichar)
    {
        int highNibble = HexDigitToInt (str[ichar++]);
        int lowNibble = HexDigitToInt (str[ichar++]);
        assert ((highNibble >= 0) && (lowNibble >= 0));
        return ((highNibble << 4) | lowNibble);
    }

    Color   ReadColor (const std::string& str, int& ichar)
    {
        float   red = ReadHexPair (str, ichar) / 255.0f;
        float   green = ReadHexPair (str, ichar) / 255.0f;
        float   blue = ReadHexPair (str, ichar) / 255.0f;
        float   alpha = ReadHexPair (str, ichar) / 255.0f;
        return Color (red, green, blue, alpha);
    }

    void DrawColorCodedString(
              Surface*  psurface, 
              int&      x, 
        const WinRect&  rectClip,
        const std::string&  str, 
              BYTE*     pdestTop,
              int       ytop,
              int       ybottom,
              int       ysize,
              int&      ichar
    ) 
    {
        // we started here because we encountered a color code,
        // so the first thing is to skip over the color code and
        // the required following character
        ichar += 2;

        // next we need to read the color, in the form rrggbbaa,
        // where each pair of digits is 
        Color   nextColor = ReadColor (str, ichar);
        DrawStringHandled (psurface, x, rectClip, str, nextColor, pdestTop, ytop, ybottom, ysize, ichar);
    }


    void DrawStringHandled(
              Surface*  psurface, 
              int&      x, 
        const WinRect&  rectClip,
        const std::string&  str, 
        const Color&    color,
              BYTE*     pdestTop,
              int       ytop,
              int       ybottom,
              int       ysize,
              int&      ichar
    ) {
        int length = (int)str.size();

        //
        // get all the surface info
        //

        PixelFormat* ppf        = psurface->GetPixelFormat();
        int          pixelBytes = ppf->PixelBytes();
        WinPoint     sizeDest   = psurface->GetSize();
        int          pitchDest  = psurface->GetPitch();
        DWORD        pixel      = ppf->MakePixel(color).Value();

        ZAssert(pixelBytes == 2 || pixelBytes == 4);

        //
        // loop through characters that are clipped on the left
        //

        bool    loop = true;
        while (loop) 
        {
            BYTE    ch = str[ichar];
            switch (ch)
            {
                case START_COLOR_CODE:
                    DrawColorCodedString (psurface, x, rectClip, str, pdestTop, ytop, ybottom, ysize, ichar);
                    if (ichar >= length)
                        return;
                    break;
                case END_COLOR_CODE:
                    ichar += 2;
                    return;
                default:
                    {
                        const CharData& charData  = m_data[ch];
                        int             xsizeChar = charData.m_size.X();
                        if ((x + xsizeChar) > rectClip.XMin())
                        {
                            loop = false;
                            break;
                        }
                        if (++ichar >= length)
                            return;
                        x += xsizeChar;
                    }
                    break;
            }
        }

        //
        // there can be one character clipped on the left
        //

        if (x < rectClip.XMin()) 
        {
            DrawClippedChar(rectClip, str[ichar], ytop, ysize, x, pdestTop, pixel, pixelBytes, pitchDest);
            if (++ichar >= length)
                return;
            x     += m_data[(BYTE)str[ichar]].m_size.X();
        }

        //
        // loop through unclipped characters
        //
        loop = true;
        while (loop) 
        {
            BYTE            ch        = str[ichar];
            switch (ch)
            {
                case START_COLOR_CODE:
                    DrawColorCodedString (psurface, x, rectClip, str, pdestTop, ytop, ybottom, ysize, ichar);
                    if (ichar >= length)
                        return;
                    break;
                case END_COLOR_CODE:
                    ichar += 2;
                    return;
                default:
                    {
                        const CharData& charData  = m_data[ch];
                        int             xsizeChar = charData.m_size.X();
                        if ((x + xsizeChar) > rectClip.XMax())
                        {
                            loop = false;
                            break;
                        }

                        int   scans               = ysize;
                        int   bytesSource         = (xsizeChar + 7) / 8;
                        BYTE* psource             = m_pdata + charData.m_offset + (bytesSource * ytop);
                        BYTE* pdest               = pdestTop + x * pixelBytes;

                        //
                        // transparent blt 1bpp -> 16 or 32bpp: each source
                        // byte is eight pixels, least significant bit first
                        // (it was x86 assembly)
                        //

                        for (int yscan = 0; yscan < scans; yscan++)
                        {
                            BYTE* pdestPixel = pdest + yscan * pitchDest;

                            for (int ibyte = 0; ibyte < bytesSource; ibyte++, pdestPixel += 8 * pixelBytes)
                            {
                                BYTE bits = *psource++;

                                for (int ibit = 0; bits != 0; ibit++, bits >>= 1)
                                {
                                    if (bits & 1) {
                                        if (pixelBytes == 4)
                                            ((DWORD*)pdestPixel)[ibit] = pixel;
                                        else
                                            ((WORD*)pdestPixel)[ibit] = (WORD)pixel;
                                    }
                                }
                            }
                        }

                        if (++ichar >= length)
                            return;
                        x += xsizeChar;
                    }
                    break;
            }

        }

        //
        // one character can be clipped on the right
        //

        if (x < rectClip.XMax())
           DrawClippedChar(rectClip, str[ichar], ytop, ysize, x, pdestTop, pixel, pixelBytes, pitchDest);
    }
};

TRef<IEngineFont> CreateEngineFont(HFONT hfont)
{
    return new FontImpl(hfont);
}

TRef<IEngineFont> CreateEngineFont(IBinaryReaderSite* psite)
{
    return new FontImpl(psite);
}

//////////////////////////////////////////////////////////////////////////////
//
// Color code utility function
//
//////////////////////////////////////////////////////////////////////////////

std::string ConvertColorToString (const Color& color)
{
    char    buffer[9] = {0};
    Bounded::Format(buffer, "%02x%02x%02x%02x",
        int (color.R () * 255.0f),
        int (color.G () * 255.0f),
        int (color.B () * 255.0f),
        int (color.A () * 255.0f)
    );
    return std::string (buffer);
}

//////////////////////////////////////////////////////////////////////////////
//
// Fonts
//
//////////////////////////////////////////////////////////////////////////////

std::string GetString(int indent, TRef<IEngineFont> pfont)
{
    ZUnimplemented();

    return "font";
}

void Write(IMDLBinaryFile* pmdlFile, TRef<IEngineFont> pfont)
{
    FontImpl* pimpl; CastTo(pimpl, pfont);

    pimpl->Write(pmdlFile);
}

std::string GetFunctionName(const TRef<IEngineFont>& value)
{
    return "ImportFont";
}
