#include "pch.h"

// compile this file for speed

#pragma optimize("t", on)
// #pragma optimize("s", on)

//////////////////////////////////////////////////////////////////////////////
//
// Clipping Planes: the frustum's six, then the extra ones (SV_ClipDistance)
//
//////////////////////////////////////////////////////////////////////////////

const int g_maxCountPlanes = 8;

//////////////////////////////////////////////////////////////////////////////
//
// Device3D
//
//////////////////////////////////////////////////////////////////////////////

class Device3D : public IDevice3D {
    //
    // Interfaces
    //

    TRef<Rasterizer>    m_prasterizer;

    //
    // Current state
    //

    Point                m_sizeSurface;
    Rect                 m_rectClip;
    Rect                 m_rectClipScreen;
    bool                 m_bClip;

    ShadeMode            m_shadeMode;

    Matrix               m_mat;
    Matrix               m_matPerspective;
    Matrix               m_matFull;
    Matrix               m_matInverse;
    bool                 m_bUpdateMatFull;
    bool                 m_bUpdateLighting;
    bool                 m_bUpdateInverse;

    TRef<Material>       m_pmaterial;

    //
    // Line drawing attributes
    //

    float                m_lineWidth;

    //
    // Lighting
    //

    float                m_brightAmbient;
    Vector               m_vecLight;
    Vector               m_vecLightWorld;
    Color                m_color;
    Color                m_colorAlt;
    Color                m_colorGlobal;
    bool                 m_bBidirectional;

    //
    // Clipping
    //

    float m_scalex;
    float m_scaley;
    float m_xoffset;
    float m_yoffset;

    int   m_countPlanes;
    Plane m_pplane[g_maxCountPlanes];

    //
    // Vertex buffers callers fill (GetVertexLBuffer, GetVertexScreenBuffer),
    // and the wide screen-space lines' index buffer
    //

    VertexL*      m_pvertexLBuffer;
    int           m_countVertexLBuffer;

    VertexScreen* m_pvertexScreenBuffer;
    int           m_countVertexScreenBuffer;

    MeshIndex*    m_pindexBuffer;
    int           m_countIndexBuffer;

    //
    // Performance counters
    //

    #ifdef EnablePerformanceCounters
        int m_countPoints;
        int m_countLines;
        int m_countTriangles;
        int m_countMeshes;
        int m_countObjects;
        int m_countObjectsRendered;
        int m_countMatrixLoads;
    #endif

public:
    //////////////////////////////////////////////////////////////////////////////
    //
    // Constructor
    //
    //////////////////////////////////////////////////////////////////////////////

    Device3D(Rasterizer* prasterizer) :
        m_prasterizer(prasterizer),

        m_pvertexLBuffer(nullptr),
        m_countVertexLBuffer(0),

        m_pvertexScreenBuffer(nullptr),
        m_countVertexScreenBuffer(0),

        m_pindexBuffer(nullptr),
        m_countIndexBuffer(0),

        m_bClip(true),
        m_shadeMode(ShadeModeGouraud),
        m_bUpdateMatFull(true),
        m_bUpdateLighting(true),
        m_brightAmbient(0.0f),
        m_vecLightWorld(1, 0, 0),
        m_color(Color::White()),
        m_colorAlt(Color::White()),
        m_colorGlobal(Color::White()),

        m_lineWidth(0.5f)
    {
        m_sizeSurface = prasterizer->GetSurfaceSize();
        m_mat.SetIdentity();
        m_matPerspective.SetIdentity();

        //
        // Setup the clipping planes
        //

        m_countPlanes = 6;
        m_pplane[0] = Plane(HVector( 0, 0, 1,  0));
        m_pplane[1] = Plane(HVector( 0, 0, 1, -1));
        m_pplane[2] = Plane(HVector( 1, 0, 0,  1));
        m_pplane[3] = Plane(HVector(-1, 0, 0,  1));
        m_pplane[4] = Plane(HVector( 0, 1, 0,  1));
        m_pplane[5] = Plane(HVector( 0,-1, 0,  1));

        //
        // Initialize Performance counters
        //

        #ifdef EnablePerformanceCounters
            ResetPerformanceCounters();
        #endif
    }

    bool IsValid() override
    {
        return m_prasterizer->IsValid();
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Performance counters
    //
    //////////////////////////////////////////////////////////////////////////////

    #ifdef EnablePerformanceCounters
        void ResetPerformanceCounters() override
        {
            m_countPoints          = 0;
            m_countLines           = 0;
            m_countTriangles       = 0;
            m_countMeshes          = 0;
            m_countObjects         = 0;
            m_countObjectsRendered = 0;
            m_countMatrixLoads     = 0;
        }

        int GetPerformanceCounter(Counter counter) override
        {
            switch (counter) {
                case CounterPoints          : return m_countPoints         ;
                case CounterLines           : return m_countLines          ;
                case CounterTriangles       : return m_countTriangles      ;
                case CounterMeshes          : return m_countMeshes         ;
                case CounterObjects         : return m_countObjects        ;
                case CounterObjectsRendered : return m_countObjectsRendered;
                case CounterMatrixLoads     : return m_countMatrixLoads    ;
            }

            ZError("Unknown counter");
            return 0;
        }
    #endif

    //////////////////////////////////////////////////////////////////////////////
    //
    // Destructor
    //
    //////////////////////////////////////////////////////////////////////////////

    ~Device3D()
    {
        if (m_pvertexLBuffer) {
            free(m_pvertexLBuffer);
        }

        if (m_pvertexScreenBuffer) {
            free(m_pvertexScreenBuffer);
        }

        if (m_pindexBuffer) {
            free(m_pindexBuffer);
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Device
    //
    //////////////////////////////////////////////////////////////////////////////

    void BeginScene() override
    {
        m_prasterizer->BeginScene();
    }

    void EndScene() override
    {
        m_prasterizer->EndScene();
    }

    void ClearZBuffer() override
    {
        m_prasterizer->ClearZBuffer();
    }

    void Begin3DLayer(bool bZBuffer) override
    {
        m_prasterizer->Begin3DLayer(bZBuffer);
    }

    void End3DLayer() override
    {
        m_prasterizer->End3DLayer();
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // View Rect
    //
    //////////////////////////////////////////////////////////////////////////////

    void SetClipRect(const Rect& rectClip) override
    {
        m_rectClip       = rectClip;
        m_rectClipScreen =
            Rect(
                rectClip.XMin(),
                m_sizeSurface.Y() - rectClip.YMax(),
                rectClip.XMax(),
                m_sizeSurface.Y() - rectClip.YMin()

            );

        m_bUpdateMatFull = true;
        m_prasterizer->SetClipRect(m_rectClipScreen);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Lighting
    //
    //////////////////////////////////////////////////////////////////////////////

    void DirectionalLight(const Vector& vec, const Color& color) override
    {
        m_vecLightWorld  = m_mat.TransformDirection(vec);
        m_bBidirectional = false;
    }

    void BidirectionalLight(const Vector& vec, const Color& color, const Color& colorAlt) override
    {
        m_vecLightWorld  = m_mat.TransformDirection(vec);
        m_color          = color;
        m_colorAlt       = colorAlt;
        m_bBidirectional = true;
    }

    void SetAmbientLevel(float level) override
    {
        m_brightAmbient = level;
    }

    void SetGlobalColor(const Color& color) override
    {
        m_colorGlobal = color;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    const Matrix& GetFullMatrix()
    {
        if (m_bUpdateMatFull) {
            m_bUpdateMatFull = false;

            m_matFull = m_mat;
            m_matFull.Multiply(m_matPerspective);

            // !!! In D3D pixels centers are on integer boundaries
            //     The device clips to integer boundaries
            //     subtract 0.25 to move the first row of pixels centers into the clip rect

            if (m_bClip) {
                Point pointCenter = m_rectClip.Center();

                //
                // move view rect into NDC
                //

                float scalex = 0.5f * m_rectClip.XSize();
                float scaley = 0.5f * m_rectClip.YSize();

                m_matFull.Translate(
                    Vector(
                        -pointCenter.X(),
                        -pointCenter.Y(),
                        0
                    )
                );
                m_matFull.Scale(
                    Vector(
                        1 / scalex,
                        1 / scaley,
                        1.0f
                    )
                );

                //
                // these are the scales and translates to go from NDC back to the screen
                //

                m_xoffset = pointCenter.X(); // !!! - 0.25f;
                m_yoffset = m_sizeSurface.Y() - pointCenter.Y(); // !!! - 0.25f;

                m_scalex =  0.5f * m_rectClip.XSize();
                m_scaley = -0.5f * m_rectClip.YSize();
            } else {
                //
                // Flip the y coordinate
                //

                m_matFull.Translate(Vector(0, -m_sizeSurface.Y(), 0));
                m_matFull.Scale(Vector(1, -1, 1));
            }
        }

        return m_matFull;
    }

    void UpdateLighting()
    {
        if (m_bUpdateLighting) {
            m_bUpdateLighting = false;

            m_vecLight = GetInverseModelMatrix().TransformDirection(m_vecLightWorld);
            m_vecLight.SetNormalize();
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Get State
    //
    //////////////////////////////////////////////////////////////////////////////

    bool GetClipping() override
    {
        return m_bClip;
    }

    const Matrix& GetMatrix() override
    {
        return m_mat;
    }

    const Matrix& GetInverseModelMatrix() override
    {
        if (m_bUpdateInverse) {
            m_bUpdateInverse = false;
            m_matInverse.SetInverse(m_mat);
        }

        return m_matInverse;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Set State
    //
    //////////////////////////////////////////////////////////////////////////////

    void SetMatrix(const Matrix& mat) override
    {
        m_mat             = mat;
        m_bUpdateMatFull  = true;
        m_bUpdateLighting = true;
        m_bUpdateInverse  = true;
    }

    void SetPerspectiveMatrix(const Matrix& mat) override
    {
        m_matPerspective = mat;
        m_bUpdateMatFull = true;
    }

    void SetClipping(bool bClip) override
    {
        m_bClip = bClip;
        m_bUpdateMatFull  = true;
    }

    void RemoveClipPlane(int indexRemove) override
    {
        ZAssert(indexRemove >= 0 && indexRemove + 6 < m_countPlanes);

        for(int index = m_countPlanes - indexRemove - 1; index < m_countPlanes - 1; index++) {
            m_pplane[index] = m_pplane[index + 1];
        }

        m_countPlanes--;
    }

    void AddClipPlane(const Plane& plane) override
    {
        ZAssert(m_countPlanes < g_maxCountPlanes);

        //
        // transform the plane into eye coordinates
        //

        const Matrix& mat = GetFullMatrix();
        Matrix mati;

        mati.SetInverse(mat);
        mati.Transpose();

        HVector p  = plane.GetHVector();
        HVector pp = mati.Transform(p);

        m_pplane[m_countPlanes] = Plane(pp);

        m_countPlanes++;
    }

    void SetShadeMode(ShadeMode shadeMode) override
    {
        m_shadeMode = shadeMode;
        m_prasterizer->SetShadeMode(shadeMode);
    }

    void SetMaterial(Material* pmaterial) override
    {
        m_pmaterial = pmaterial;
    }

    void SetBlendMode(BlendMode blendMode) override
    {
        m_prasterizer->SetBlendMode(blendMode);
    }

    void SetTexture(Surface* psurfaceTexture) override
    {
        m_prasterizer->SetTexture(psurfaceTexture);
    }

    void SetCullMode(CullMode cullMode) override
    {
        m_prasterizer->SetCullMode(cullMode);
    }

    void SetZTest(bool bZTest) override
    {
        m_prasterizer->SetZTest(bZTest);
    }

    void SetZWrite(bool bZWrite) override
    {
        m_prasterizer->SetZWrite(bZWrite);
    }

    void SetLinearFilter(bool bLinearFilter) override
    {
        m_prasterizer->SetLinearFilter(bLinearFilter);
    }

    void SetColorKey(bool bColorKey) override
    {
        m_prasterizer->SetColorKey(bColorKey);
    }

    void SetLineWidth(float width) override
    {
        m_lineWidth = 0.5f * width;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Buffers
    //
    //////////////////////////////////////////////////////////////////////////////

    //
    //  , may want to grow to more than count
    //

    void SizeVertexLBuffer(int count)
    {
        if (m_countVertexLBuffer < count) {
            m_countVertexLBuffer = count;
            m_pvertexLBuffer = (VertexL*)realloc(m_pvertexLBuffer, sizeof(VertexL) * count);
        }
    }

    void SizeVertexScreenBuffer(int count)
    {
        if (m_countVertexScreenBuffer < count) {
            m_pvertexScreenBuffer = (VertexScreen*)realloc(m_pvertexScreenBuffer, sizeof(VertexScreen) * count);
            for (int index = m_countVertexScreenBuffer; index < count; index++) {
                m_pvertexScreenBuffer[index].specular = 0;
            }
            m_countVertexScreenBuffer = count;
        }
    }

    void SizeIndexBuffer(int count)
    {
        if (m_countIndexBuffer < count) {
            m_countIndexBuffer = count;
            m_pindexBuffer = (MeshIndex*)realloc(m_pindexBuffer, sizeof(MeshIndex) * count);
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Vertex Buffers
    //
    //////////////////////////////////////////////////////////////////////////////

    VertexL* GetVertexLBuffer(int count) override
    {
        SizeVertexLBuffer(count);
        return m_pvertexLBuffer;
    }

    VertexScreen* GetVertexScreenBuffer(int count) override
    {
        SizeVertexScreenBuffer(count);
        return m_pvertexScreenBuffer;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Draw lines using triangles
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawLinesWithPolygons(const VertexScreen* pvertexInArg, int vcount, const MeshIndex* pindexInArg, int icount)
    {
        bool bUsingVertexBuffer = (pvertexInArg == m_pvertexScreenBuffer);
        bool bUsingIndexBuffer  = (pindexInArg  == m_pindexBuffer       );

        //
        // Allocate space for the triangles
        //

        SizeIndexBuffer(icount + icount * 3);

        VertexScreen* pvertexOut = GetVertexScreenBuffer(vcount + icount * 2) + vcount;
        MeshIndex*    pindexOut  = m_pindexBuffer + icount;

        //
        // Figure out which source index point to use
        //

        const VertexScreen* pvertexIn = bUsingVertexBuffer ? m_pvertexScreenBuffer : pvertexInArg;
        const MeshIndex*    pindexIn  = bUsingIndexBuffer  ? m_pindexBuffer        : pindexInArg ;

        //
        // Build all of the triangles
        //

        Vector vecUp(0, 0, 1);
        VertexScreen* pvertex  = pvertexOut;
        MeshIndex*    pindex   = pindexOut;
        int           indexOut = 0;

        for (int index = 0; index < icount; index += 2) {
            const VertexScreen& vertex1 = pvertexIn[pindexIn[index    ]];
            const VertexScreen& vertex2 = pvertexIn[pindexIn[index + 1]];

            if (
                   vertex1.x != vertex2.x 
                || vertex1.y != vertex2.y
            ) {
                Vector vecForward(vertex2.x - vertex1.x, vertex2.y - vertex1.y, 0);
                Vector vecLeft = CrossProduct(vecUp, vecForward);
                vecLeft = vecLeft.Normalize() * m_lineWidth;

                pvertex[0]          = vertex1;
                pvertex[0].x        = vertex1.x + vecLeft.X();// * vertex1.qw;
                pvertex[0].y        = vertex1.y + vecLeft.Y();// * vertex1.qw;
                pvertex[0].z        = vertex1.z;
                pvertex[0].qw       = vertex1.qw;
                pvertex[0].u        = vertex1.u;
                pvertex[0].v        = 0;
                pvertex[0].color    = vertex1.color;
                pvertex[0].specular = vertex1.specular;

                pvertex[1]          = vertex1;
                pvertex[1].x        = vertex1.x - vecLeft.X();// * vertex1.qw;
                pvertex[1].y        = vertex1.y - vecLeft.Y();// * vertex1.qw;
                pvertex[1].z        = vertex1.z;
                pvertex[1].qw       = vertex1.qw;
                pvertex[1].u        = vertex1.u;
                pvertex[1].v        = 1;
                pvertex[1].color    = vertex1.color;
                pvertex[1].specular = vertex1.specular;

                pvertex[2]          = vertex2;
                pvertex[2].x        = vertex2.x + vecLeft.X();// * vertex2.qw;
                pvertex[2].y        = vertex2.y + vecLeft.Y();// * vertex2.qw;
                pvertex[2].z        = vertex2.z;
                pvertex[2].qw       = vertex2.qw;
                pvertex[2].u        = vertex2.u;
                pvertex[2].v        = 0;
                pvertex[2].color    = vertex2.color;
                pvertex[2].specular = vertex2.specular;

                pvertex[3]          = vertex2;
                pvertex[3].x        = vertex2.x - vecLeft.X();// * vertex2.qw;
                pvertex[3].y        = vertex2.y - vecLeft.Y();// * vertex2.qw;
                pvertex[3].z        = vertex2.z;
                pvertex[3].qw       = vertex2.qw;
                pvertex[3].u        = vertex2.u;
                pvertex[3].v        = 1;
                pvertex[3].color    = vertex2.color;
                pvertex[3].specular = vertex2.specular;

                pvertex += 4;

                pindex[0] = indexOut + 0;
                pindex[1] = indexOut + 1;
                pindex[2] = indexOut + 2;
                pindex[3] = indexOut + 1;
                pindex[4] = indexOut + 3;
                pindex[5] = indexOut + 2;
                pindex   += 6;
                indexOut += 4;
            }
        }

        //
        // Update the performance counter
        //

        #ifdef EnablePerformanceCounters
            m_countTriangles += icount;
        #endif

        //
        // Render them
        //

        m_prasterizer->DrawTriangles(pvertexOut, pvertex - pvertexOut, pindexOut, pindex - pindexOut);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Screen Vertices
    //
    //////////////////////////////////////////////////////////////////////////////

    //////////////////////////////////////////////////////////////////////////////
    //
    // Transform and lighting in the vertex shader
    //
    // Model-space triangles and lines go to the rasterizer as they are, with
    // the matrices and lighting below, and the vertex shader transforms,
    // lights and clips them (the CPU functions that did are gone). A line
    // wider than a pixel is widened into a quad by a geometry shader
    // (TlGs.hlsli), in pixels, as DrawLinesWithPolygons widens screen-space
    // lines.
    //
    //////////////////////////////////////////////////////////////////////////////

    void BuildTransformAndLight(TransformAndLight& tl, bool bNormal)
    {
        const Matrix& matFull = GetFullMatrix();

        //
        // Full matrix: model to the space the extra clip planes are kept in
        // (AddClipPlane), with the clip rect mapped to [-1, 1]
        //

        for (int row = 0; row < 4; row++) {
            for (int col = 0; col < 4; col++) {
                tl.m_full[row][col] = matFull[row][col];
            }
        }

        //
        // Then to DirectX 6 screen pixels (y down): the clip rect's NDC
        // mapped back with the scales and offsets GetFullMatrix computed, or
        // already screen pixels when clipping is off
        //

        float screen[4][4] = {
            { 1, 0, 0, 0 },
            { 0, 1, 0, 0 },
            { 0, 0, 1, 0 },
            { 0, 0, 0, 1 }
        };

        if (m_bClip) {
            screen[0][0] = m_scalex;
            screen[0][3] = m_xoffset;
            screen[1][1] = m_scaley;
            screen[1][3] = m_yoffset;
        }

        //
        // Then to Direct3D clip space for the whole surface. The half-pixel
        // offset puts DirectX 6 pixel centres (integers) on Direct3D 11's
        // (half-integers), as Raster.hlsli does for screen vertices.
        //

        float w = m_sizeSurface.X();
        float h = m_sizeSurface.Y();

        float clip[4][4] = {
            { 2 / w,  0,     0, 1 / w - 1 },
            { 0,     -2 / h, 0, 1 - 1 / h },
            { 0,      0,     1, 0         },
            { 0,      0,     0, 1         }
        };

        for (int row = 0; row < 4; row++) {
            for (int col = 0; col < 4; col++) {
                float sum = 0;

                for (int k = 0; k < 4; k++) {
                    sum += clip[row][k] * screen[k][col];
                }

                tl.m_post[row][col] = sum;
            }
        }

        //
        // Extra clip planes
        //

        tl.m_countPlanes = m_countPlanes - 6 < c_maxTLClipPlanes ? m_countPlanes - 6 : c_maxTLClipPlanes;

        for (int index = 0; index < c_maxTLClipPlanes; index++) {
            if (index < tl.m_countPlanes) {
                const HVector& plane = m_pplane[6 + index].GetHVector();
                tl.m_planes[index][0] = plane.x;
                tl.m_planes[index][1] = plane.y;
                tl.m_planes[index][2] = plane.z;
                tl.m_planes[index][3] = plane.w;
            } else {
                tl.m_planes[index][0] = 0;
                tl.m_planes[index][1] = 0;
                tl.m_planes[index][2] = 0;
                tl.m_planes[index][3] = 1;
            }
        }

        //
        // Lighting: the mode the shade mode, material and lights call for
        //

        for (int index = 0; index < 4; index++) {
            tl.m_light[index]    = 0;
            tl.m_color[index]    = 1;
            tl.m_colorAlt[index] = 1;
            tl.m_global[index]   = 1;
        }

        tl.m_ambient = m_brightAmbient;

        //
        // Lines: one pixel wide (0), or widened in pixels by the geometry shader
        //

        tl.lineWidthPixels = m_lineWidth == 0.5f ? 0.0f : 2.0f * m_lineWidth;

        //
        // Reversed depth for the scene targets' float depth buffers: clip z
        // is w at the near plane and 0 at the far one. Built from the
        // perspective's constants and the full matrix's w row (exactly minus
        // the eye-space z) in double, not as w - z per vertex, which would
        // cancel at the far plane and lose the precision reversed-Z is for.
        //
        // With P's z row (0, 0, a, b) and w row (0, 0, -1, 0):
        // zrev = w - z = -(1 + a) * zeye - b = (1 + a) * wrow . p - b.
        // GetFullMatrix's clip-rect mapping only touches the x and y rows.
        //

        if (m_matPerspective[3][2] != 0) {
            double a = m_matPerspective[2][2];
            double b = m_matPerspective[2][3];

            for (int col = 0; col < 4; col++) {
                tl.m_zrev[col] = (float)((1.0 + a) * matFull[3][col]);
            }

            tl.m_zrev[3] = (float)((1.0 + a) * matFull[3][3] - b);

            //
            // The other way, for soft particles: depth = (1 + a) - b / d, so
            // d = b / ((1 + a) - depth). (Screen vertices' conventional depth,
            // reversed, is the same function of d.)
            //

            tl.m_depth[0] = (float)(1.0 + a);
            tl.m_depth[1] = (float)b;
        } else {
            tl.m_depth[0] = 0;
            tl.m_depth[1] = 0;

            for (int col = 0; col < 4; col++) {
                tl.m_zrev[col] = (float)((double)matFull[3][col] - (double)matFull[2][col]);
            }
        }

        //
        // The eye is the origin of the space m_mat maps into
        //

        {
            Vector eye = GetInverseModelMatrix().Transform(Vector(0, 0, 0));

            tl.m_eye[0] = eye.X();
            tl.m_eye[1] = eye.Y();
            tl.m_eye[2] = eye.Z();
            tl.m_eye[3] = 1;
        }

        if (!bNormal) {
            tl.m_mode = TLModeVertexColor;
            return;
        }

        switch (m_shadeMode) {
            case ShadeModeGlobalColor:
                tl.m_mode      = TLModeGlobalColor;
                tl.m_global[0] = m_colorGlobal.R();
                tl.m_global[1] = m_colorGlobal.G();
                tl.m_global[2] = m_colorGlobal.B();
                tl.m_global[3] = m_colorGlobal.A();
                break;

            case ShadeModeFlat:
            case ShadeModeGouraud:
                UpdateLighting();

                tl.m_light[0] = m_vecLight.X();
                tl.m_light[1] = m_vecLight.Y();
                tl.m_light[2] = m_vecLight.Z();

                if (m_pmaterial) {
                    Color diffuse  = m_pmaterial->GetDiffuse();
                    tl.m_mode      = TLModeMaterial;
                    tl.m_global[0] = diffuse.GetRed();
                    tl.m_global[1] = diffuse.GetGreen();
                    tl.m_global[2] = diffuse.GetBlue();
                    tl.m_global[3] = diffuse.GetAlpha();
                } else if (m_bBidirectional) {
                    tl.m_mode        = TLModeBidirectional;
                    tl.m_color[0]    = m_color.R();
                    tl.m_color[1]    = m_color.G();
                    tl.m_color[2]    = m_color.B();
                    tl.m_colorAlt[0] = m_colorAlt.R();
                    tl.m_colorAlt[1] = m_colorAlt.G();
                    tl.m_colorAlt[2] = m_colorAlt.B();
                } else {
                    tl.m_mode = TLModeDirectional;
                }
                break;

            default:
                tl.m_mode = TLModeWhite;
                break;
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Screen Vertices
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawTriangles(const VertexScreen* pvertex, int vcount, const MeshIndex* pindex, int icount) override
    {
        m_prasterizer->DrawTriangles(pvertex, vcount, pindex, icount);
    }

    void DrawLines(const VertexScreen* pvertex, int vcount, const MeshIndex* pindex, int icount) override
    {
        //
        // A screen-space line wider than a pixel is built from triangles here
        // (DrawLinesWithPolygons); model-space ones are widened on the GPU
        //

        if (m_lineWidth == 0.5f) {
            m_prasterizer->DrawLines(pvertex, vcount, pindex, icount);
        } else {
            DrawLinesWithPolygons(pvertex, vcount, pindex, icount);
        }
    }

    void DrawPoints(const VertexScreen* pvertex, int vcount) override
    {
        m_prasterizer->DrawPoints(pvertex, vcount);
    }

    void DrawTriangles(const D3DVertex* pvertex, int vcount, const MeshIndex* pindex, int icount) override
    {
        ZAssert(false);
    }

    void DrawLines(const D3DVertex* pvertex, int vcount, const MeshIndex* pindex, int icount) override
    {
        ZAssert(false);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawTriangles(const Vertex* pvertex, int vcount, const MeshIndex* pindex, int icount) override
    {
        #ifdef EnablePerformanceCounters
            m_countTriangles += icount / 3;
        #endif

        TransformAndLight tl;
        BuildTransformAndLight(tl, true);
        m_prasterizer->DrawTriangles(tl, pvertex, vcount, pindex, icount);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    //
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawLines(const Vertex* pvertex, int vcount, const MeshIndex* pindex, int icount) override
    {
        #ifdef EnablePerformanceCounters
            m_countLines += icount - 1;
        #endif

        TransformAndLight tl;
        BuildTransformAndLight(tl, true);
        m_prasterizer->DrawLines(tl, pvertex, vcount, pindex, icount);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Draw Colored Triangles
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawTriangles(const VertexL* pvertex, int vcount, const MeshIndex* pindex, int icount) override
    {
        #ifdef EnablePerformanceCounters
            m_countTriangles += icount / 3;
        #endif

        TransformAndLight tl;
        BuildTransformAndLight(tl, false);
        m_prasterizer->DrawTriangles(tl, pvertex, vcount, pindex, icount);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Immutable meshes, drawn from their GPU copies
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawMesh(const Vertex* _vertices, int _vertexCount, const MeshIndex* _indices, int _indexCount, TRef<IObject>& _gpuCopy) override
    {
        #ifdef EnablePerformanceCounters
            m_countTriangles += _indexCount / 3;
        #endif

        TransformAndLight tl;
        BuildTransformAndLight(tl, true);
        m_prasterizer->DrawMesh(tl, _vertices, _vertexCount, _indices, _indexCount, _gpuCopy);
    }

    void DrawMesh(const VertexL* _vertices, int _vertexCount, const MeshIndex* _indices, int _indexCount, TRef<IObject>& _gpuCopy) override
    {
        #ifdef EnablePerformanceCounters
            m_countTriangles += _indexCount / 3;
        #endif

        TransformAndLight tl;
        BuildTransformAndLight(tl, false);
        m_prasterizer->DrawMesh(tl, _vertices, _vertexCount, _indices, _indexCount, _gpuCopy);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Draw Colored Lines
    //
    //////////////////////////////////////////////////////////////////////////////

    void DrawLines(const VertexL* pvertex, int vcount, const MeshIndex* pindex, int icount) override
    {
        #ifdef EnablePerformanceCounters
            m_countLines += icount - 1;
        #endif

        TransformAndLight tl;
        BuildTransformAndLight(tl, false);
        m_prasterizer->DrawLines(tl, pvertex, vcount, pindex, icount);
    }

};

TRef<IDevice3D> CreateDevice3D(Rasterizer* prasterizer)
{
    return new Device3D(prasterizer);
}
