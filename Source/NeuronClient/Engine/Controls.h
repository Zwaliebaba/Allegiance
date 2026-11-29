/////////////////////////////////////////////////////////////////////////////
//
// Pane Controls
//
/////////////////////////////////////////////////////////////////////////////

#ifndef _Controls_H_
#define _Controls_H_

/////////////////////////////////////////////////////////////////////////////
//
// Justify Pane
//
/////////////////////////////////////////////////////////////////////////////

class JustifyPane : public Pane {
public:
    enum {
        Center = 0,
        Left   = 1,
        Right  = 2,
        Top    = 4,
        Bottom = 8
    };

protected:
    int m_layout;
    WinPoint m_bigSize;

public:
    JustifyPane(int layout = Center, const WinPoint& size = WinPoint(0, 0), Pane* pchild = nullptr);

    void UpdateLayout() override;
};

/////////////////////////////////////////////////////////////////////////////
//
// Fill Pane
//
/////////////////////////////////////////////////////////////////////////////

class FillPane : public Pane {
protected:
    WinPoint m_sizeMin;
    Color    m_color;

public:
    FillPane(const WinPoint& sizeMin, const Color& color);

    void SetColor(const Color& color);

    void UpdateLayout() override;
    void Paint(Surface* psurface) override;
};

/////////////////////////////////////////////////////////////////////////////
//
// Border Pane
//
/////////////////////////////////////////////////////////////////////////////

class BorderPane : public Pane {
protected:
    int   m_xborder;
    int   m_yborder;
    Color m_color;
    Color m_colorSelected;

public:
    BorderPane(int width, const Color& color, Pane* pchild = nullptr);
    BorderPane(int xborder, int yborder, const Color& color, Pane* pchild = nullptr);

    void SetColor(const Color& color);
    void SetColorSelected(const Color& color);

    void UpdateLayout() override;
    void Paint(Surface* psurface) override;
};

/////////////////////////////////////////////////////////////////////////////
//
// Edge Pane
//
/////////////////////////////////////////////////////////////////////////////

class EdgePane : public Pane {
protected:
    bool m_bUp;

public:
    EdgePane(Pane* pchild = nullptr, bool bUp = true);

    void UpdateLayout() override;
    void Paint(Surface* psurface) override;
};

/////////////////////////////////////////////////////////////////////////////
//
// Column Pane
//
/////////////////////////////////////////////////////////////////////////////

class ColumnPane : public Pane {
protected:
    bool m_bShowGrid;

public:
    ColumnPane(bool bShowGrid = FALSE);
    ColumnPane(Pane* ppane0, bool bShowGrid = FALSE);
    ColumnPane(Pane* ppane0, Pane* ppane1, bool bShowGrid = FALSE);
    ColumnPane(Pane* ppane0, Pane* ppane1, Pane* ppane2, bool bShowGrid = FALSE);

    void ShowGrid(bool bShowGrid);

    void Paint(Surface* psurface) override;
    void UpdateLayout() override;
};

/////////////////////////////////////////////////////////////////////////////
//
// Row Pane
//
/////////////////////////////////////////////////////////////////////////////

class RowPane : public Pane {
protected:
    bool m_bShowGrid;

public:
    RowPane(bool bShowGrid = FALSE);
    RowPane(Pane* ppane0, bool bShowGrid = FALSE);
    RowPane(Pane* ppane0, Pane* ppane1, bool bShowGrid = FALSE);

    void ShowGrid(bool bShowGrid);

    void Paint(Surface* psurface) override;
    void UpdateLayout() override;
};

/////////////////////////////////////////////////////////////////////////////
//
// String Pane
//
/////////////////////////////////////////////////////////////////////////////

class StringPane : public Pane {
protected:
    std::string m_str;
    Color m_textColor;
    Color m_textColorSelected;
    IEngineFont* m_pfont;
    bool m_bClipped;
    WinPoint m_ptSize;
    Justification m_justification;

    void UpdateLayout() override;
    void Paint(Surface* psurface) override;

public:
    StringPane(const std::string& str, IEngineFont* pfont);
    StringPane(
        const std::string& str, 
        IEngineFont*   pfont, 
        WinPoint       ptSize, 
        Justification  justification = JustifyLeft()
    );

    // StringPane methods

    const std::string& GetString() { return m_str; }
    IEngineFont* GetFont() { return m_pfont; };

    void SetTextColor(const Color& color);
    void SetTextColorSelected(const Color& color);
    void SetFont(IEngineFont* pfont);
    void SetJustification(Justification justification);

    virtual void SetString(const std::string& str);
};

/////////////////////////////////////////////////////////////////////////////
//
// EditPane
//
/////////////////////////////////////////////////////////////////////////////

class EditPane :
    public Pane,
    public IKeyboardInput
{
public:
    enum EditPaneType {
        Normal,
        Password,
        Numeric
    };

    virtual TRef<IEventSource>       GetClickEvent()                    = 0;
    virtual TRef<IStringEventSource> GetChangeEvent()                   = 0;
    virtual const std::string&           GetString()                        = 0;
    virtual bool                     IsReadOnly()                       = 0;
    virtual void                     SetTextColor(const Color& color)   = 0;
    virtual void                     SetReadOnly(bool bReadOnly = true) = 0;
    virtual void                     SetFont(IEngineFont* pfont)        = 0;
    virtual void                     SetString(const std::string& str)      = 0;
    virtual void                     SetType(EditPaneType type)         = 0;
    virtual void                     SetMaxLength(int length)           = 0;
};

TRef<EditPane> CreateEditPane(const std::string& str, IEngineFont* pfont, Number* ptime);

/////////////////////////////////////////////////////////////////////////////
//
// Image Pane
//
/////////////////////////////////////////////////////////////////////////////

class ImagePane : public Pane, public Value {
private:
    void UpdateLayout() override;
    void Paint(Surface* psurface) override;

    //
    // Value members
    //

    void ChildChanged(Value* pvalue, Value* pvalueNew) override;

public:
    ImagePane(Image* pimage);

    Image* GetImage() { return Image::Cast(GetChild(0)); }
    void   SetImage(Image* pimage) { SetChild(0, pimage); }
};

/////////////////////////////////////////////////////////////////////////////
//
// Image Pane
//
/////////////////////////////////////////////////////////////////////////////

class AnimatedImagePane : public Pane, public Value {
private:
    bool  m_bFixedRect;
    Rect  m_rect;
    float m_ysizeSurface;

    //
    // Implementation methods
    //

    Point GetImagePoint(const Point& point);

    //
    // Pane methods
    //

    void UpdateLayout() override;
    void Paint(Surface* psurface) override;

    //
    // Value methods
    //

    void ChildChanged(Value* pvalue, Value* pvalueNew) override;

    //
    // IMouseInput methods
    //

    MouseResult HitTest(IInputProvider* pprovider, const Point& point, bool bCaptured) override;
    void        MouseMove(IInputProvider* pprovider, const Point& point, bool bCaptured, bool bInside) override;
    void        MouseEnter(IInputProvider* pprovider, const Point& point) override;
    void        MouseLeave(IInputProvider* pprovider) override;
    MouseResult Button(IInputProvider* pprovider, const Point& point, int button, bool bCaptured, bool bInside, bool bDown) override;

public:
    AnimatedImagePane(Image* pimage, const Rect& rect);
    AnimatedImagePane(Image* pimage);

    Image* GetImage() { return Image::Cast(GetChild(0)); }
    void   SetImage(Image* pimage) { SetChild(0, pimage); }
};

/////////////////////////////////////////////////////////////////////////////
//
// Surface Pane
//
/////////////////////////////////////////////////////////////////////////////

class SurfacePane : public Pane {
private:
    TRef<Surface> m_psurface;

    void Paint(Surface* psurface) override;

public:
    SurfacePane(Surface* psurface);
    void    SetSurface(Surface* psurface);
};

/////////////////////////////////////////////////////////////////////////////
//
// Scroll Pane
//
/////////////////////////////////////////////////////////////////////////////

class ScrollPane : public Pane {
public:
    virtual IIntegerEventSource* GetEventSource() = 0;
    virtual int  GetPos() = 0;

    virtual int  GetSize() = 0;    
    virtual int  GetPageSize() = 0;
    virtual int  GetLineSize() = 0;
    virtual bool IsHorizontal() = 0;

    virtual void SetSizes(int size, int sizePage) = 0;
    virtual void SetSize(int size) = 0;
    virtual void SetPageSize(int sizePage) = 0;
    virtual void SetLineSize(int sizeLine) = 0;

    virtual void SetPos(int pos) = 0;
    virtual void PageUp() = 0;
    virtual void PageDown() = 0;
    virtual void LineUp() = 0;
    virtual void LineDown() = 0;
};

TRef<ScrollPane> CreateScrollPane(
    Pane* ppaneBackground,
    Pane* ppaneThumb,
    Pane* ppaneLeft,
    IEventSource* peventLeft,
    Pane* ppaneRight,
    IEventSource* peventRight,
    bool bHorizontal,
    float repeatRatePage,
    int size,
    int sizePage,
    int sizeLine,
    int pos,
    const WinPoint sizeMin = WinPoint(0, 0)
);

TRef<Pane> CreateScrollPane(
    const WinPoint& point,
    int size,
    int pageSize,
    int lineSize,
    int pos,
    TRef<ScrollPane>& pscrollPane,
    TRef<IIntegerEventSource>& pevent
);

#endif
