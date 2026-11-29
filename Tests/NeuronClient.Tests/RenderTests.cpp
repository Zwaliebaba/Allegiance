#include "pch.h"
#include "Engine.h"
#include "EngineP.h"
#include "D3D11Engine.h"

#include <cmath>
#include <cstdio>
#include <string>

//////////////////////////////////////////////////////////////////////////////
//
// The 3D path drawn for real: a z-buffered 3D layer (Context::Begin3DLayer,
// framed as GeoImage::Render frames it) into an off-screen surface, through
// Device3D, the D3D11 rasterizer, the HDR scene target and its composite,
// then read back. On a machine without a GPU, as in CI, Direct3D 11 runs on
// WARP or the Basic Render Driver; the expected colours are worked out from
// the shaders' formulas, so they hold on any device. Lines and points are
// checked for where they land, not their colour: with 4x MSAA (a GPU with
// 1 GB or more) a one-pixel line covers only some of a pixel's samples.
//
// The colours stay below the tonemap's knee (0.9) and the bloom's soft knee
// (0.45) in linear light, where decoding from gamma 2.2, the scene and the
// composite's encoding give the authored colour back. See MODERNIZATION.md,
// "Rendering, stage 3" and "Rendering, stage 4".
//
//////////////////////////////////////////////////////////////////////////////

namespace RenderTests
{

constexpr int SURFACE_PIXELS = 64;
constexpr float HALF_PIXELS = 0.5f * SURFACE_PIXELS;
constexpr float COLOR_TOLERANCE = 3.0f; // of 255
constexpr float NEAR_Z = -2.0f;         // in front of the camera, which looks down -z
constexpr float FAR_Z = -4.0f;

const Color BACKGROUND_COLOR(0.2f, 0.2f, 0.2f);
const Color QUAD_COLOR(0.6f, 0.3f, 0.1f);
const Color NEAR_COLOR(0.6f, 0.0f, 0.0f);
const Color FAR_COLOR(0.0f, 0.6f, 0.0f);
const Color LINE_COLOR(0.0f, 0.3f, 0.6f);
const Color ADDED_COLOR(0.3f, 0.3f, 0.3f);

TRef<Engine> g_engine;

//
// A point of the camera's image (x and y from -1 to 1 across the layer, y
// up) as a pixel of the surface (rows from the top)
//

WinPoint ImageToPixel(float _x, float _y)
{
  return WinPoint(static_cast<int>(HALF_PIXELS + HALF_PIXELS * _x), static_cast<int>(HALF_PIXELS - HALF_PIXELS * _y));
}

//
// With the camera's focus at 1, a point at depth z shows at x / -z
//

WinPoint WorldToPixel(float _x, float _y, float _z)
{
  return ImageToPixel(_x / -_z, _y / -_z);
}

bool IsColor(Surface* _surface, const WinPoint& _pixel, const Color& _expected)
{
  Color actual = _surface->GetColor(_pixel);

  return std::abs(actual.R() - _expected.R()) * 255.0f <= COLOR_TOLERANCE &&
         std::abs(actual.G() - _expected.G()) * 255.0f <= COLOR_TOLERANCE &&
         std::abs(actual.B() - _expected.B()) * 255.0f <= COLOR_TOLERANCE;
}

std::wstring Describe(Surface* _surface, const WinPoint& _pixel, const Color& _expected, const wchar_t* _what)
{
  Color actual = _surface->GetColor(_pixel);
  wchar_t text[256];

  swprintf_s(text, L"%ls at (%d, %d): expected (%.0f, %.0f, %.0f), got (%.0f, %.0f, %.0f) of 255", _what, _pixel.X(), _pixel.Y(),
             _expected.R() * 255, _expected.G() * 255, _expected.B() * 255, actual.R() * 255, actual.G() * 255, actual.B() * 255);

  return text;
}

void AssertColor(Surface* _surface, const WinPoint& _pixel, const Color& _expected, const wchar_t* _what)
{
  if (!IsColor(_surface, _pixel, _expected))
  {
    Assert::Fail(Describe(_surface, _pixel, _expected, _what).c_str());
  }
}

//
// The rows of a column within _rows of _pixel that something was drawn in
// (not the background), or that show _expected. Lines and points are tested
// this way: which row a line on a pixel boundary lands in is the
// rasterizer's to decide.
//

int CountDrawnRows(Surface* _surface, const WinPoint& _pixel, int _rows)
{
  int count = 0;

  for (int row = _pixel.Y() - _rows; row <= _pixel.Y() + _rows; row++)
  {
    if (!IsColor(_surface, WinPoint(_pixel.X(), row), BACKGROUND_COLOR))
    {
      count++;
    }
  }

  return count;
}

int CountDrawnColumns(Surface* _surface, const WinPoint& _pixel, int _columns)
{
  int count = 0;

  for (int column = _pixel.X() - _columns; column <= _pixel.X() + _columns; column++)
  {
    if (!IsColor(_surface, WinPoint(column, _pixel.Y()), BACKGROUND_COLOR))
    {
      count++;
    }
  }

  return count;
}

int CountRows(Surface* _surface, const WinPoint& _pixel, int _rows, const Color& _expected)
{
  int count = 0;

  for (int row = _pixel.Y() - _rows; row <= _pixel.Y() + _rows; row++)
  {
    if (IsColor(_surface, WinPoint(_pixel.X(), row), _expected))
    {
      count++;
    }
  }

  return count;
}

//
// Quads facing the camera, centred on the axis
//

const MeshIndex QUAD_INDICES[] = {0, 1, 2, 0, 2, 3};

std::vector<VertexL> ColoredQuad(float _halfSize, float _z, const Color& _color)
{
  std::vector<VertexL> vertices;

  for (int corner = 0; corner < 4; corner++)
  {
    float x = (corner == 0 || corner == 3) ? -_halfSize : _halfSize;
    float y = (corner < 2) ? -_halfSize : _halfSize;

    vertices.push_back(VertexL(x, y, _z, _color.R(), _color.G(), _color.B(), 1.0f, 0.0f, 0.0f));
  }

  return vertices;
}

std::vector<Vertex> LitQuad(float _halfSize, float _z)
{
  std::vector<Vertex> vertices;

  for (int corner = 0; corner < 4; corner++)
  {
    float x = (corner == 0 || corner == 3) ? -_halfSize : _halfSize;
    float y = (corner < 2) ? -_halfSize : _halfSize;

    vertices.push_back(Vertex(x, y, _z, 0.0f, 0.0f, 1.0f));
  }

  return vertices;
}

void DrawQuad(Context* _context, const std::vector<VertexL>& _vertices)
{
  _context->DrawTriangles(_vertices.data(), static_cast<int>(_vertices.size()), QUAD_INDICES, 6);
}

void DrawQuad(Context* _context, const std::vector<Vertex>& _vertices)
{
  _context->DrawTriangles(_vertices.data(), static_cast<int>(_vertices.size()), QUAD_INDICES, 6);
}

//
// One frame: the surface filled with the background, then a z-buffered 3D
// layer over all of it, with a perspective camera at the origin (focus 1)
//

template <typename Fn> TRef<Surface> RenderLayer(Fn _draw)
{
  TRef<Surface> surface =
    g_engine->CreateSurface(WinPoint(SURFACE_PIXELS, SURFACE_PIXELS), SurfaceType2D() | SurfaceType3D() | SurfaceTypeZBuffer());
  Assert::IsNotNull(static_cast<Surface*>(surface), L"CreateSurface");

  surface->FillSurface(BACKGROUND_COLOR);

  TRef<Camera> camera = new Camera();
  camera->SetZClip(0.5f, 100.0f);
  camera->SetPerspective(1.0f);

  Context* context = surface->GetContext();
  Assert::IsNotNull(context, L"no 3D context: the Direct3D 11 device or the rasterizer failed");

  context->Translate(Point(HALF_PIXELS, HALF_PIXELS));
  context->Scale2(HALF_PIXELS);
  context->Begin3DLayer(camera, true);
  context->SetCullMode(CullModeNone);

  _draw(context);

  context->End3DLayer();
  surface->ReleaseContext(context);

  return surface;
}

//
// One frame drawn in 2D: the surface filled with the background, then drawn
// into in its own pixels (y up), without a 3D layer
//

template <typename Fn> TRef<Surface> Render2D(Fn _draw)
{
  TRef<Surface> surface =
    g_engine->CreateSurface(WinPoint(SURFACE_PIXELS, SURFACE_PIXELS), SurfaceType2D() | SurfaceType3D() | SurfaceTypeZBuffer());
  Assert::IsNotNull(static_cast<Surface*>(surface), L"CreateSurface");

  surface->FillSurface(BACKGROUND_COLOR);

  Context* context = surface->GetContext();
  Assert::IsNotNull(context, L"no 3D context: the Direct3D 11 device or the rasterizer failed");

  _draw(context);

  surface->ReleaseContext(context);

  return surface;
}

//
// 300 draws, each with its own transform (in the constants), wrap the 64 KB
// constant ring twice: every one must land where its transform puts it. The
// quads are placed on a 16 x 16 grid of cells across the layer by a
// translation in the 3D layer, as the game places its objects.
//

void CheckDrawsWithTheirOwnTransforms()
{
  constexpr int DRAWS = 300;
  constexpr int CELLS_PER_ROW = 16;
  constexpr float CELL_IMAGE = 2.0f / CELLS_PER_ROW; // a cell's width in image units

  // three quarters of a cell across, at NEAR_Z
  std::vector<VertexL> quad = ColoredQuad(0.375f * CELL_IMAGE * -NEAR_Z, NEAR_Z, LINE_COLOR);

  auto cellCentre = [&](int _cell, float& _x, float& _y)
  {
    _x = (_cell % CELLS_PER_ROW + 0.5f) * CELL_IMAGE - 1.0f;
    _y = (_cell / CELLS_PER_ROW + 0.5f) * CELL_IMAGE - 1.0f;
  };

  TRef<Surface> surface = RenderLayer(
    [&](Context* _context)
    {
      for (int draw = 0; draw < DRAWS; draw++)
      {
        float x;
        float y;
        cellCentre(draw % (CELLS_PER_ROW * CELLS_PER_ROW), x, y);

        _context->PushState();
        _context->Translate(Vector(x * -NEAR_Z, y * -NEAR_Z, 0.0f));
        DrawQuad(_context, quad);
        _context->PopState();
      }
    });

  for (int cell = 0; cell < CELLS_PER_ROW * CELLS_PER_ROW; cell++)
  {
    float x;
    float y;
    cellCentre(cell, x, y);

    if (CountDrawnRows(surface, ImageToPixel(x, y), 1) == 0)
    {
      Assert::Fail((L"nothing drawn in cell " + std::to_wstring(cell)).c_str());
    }
  }
}

TEST_CLASS(SceneLayer)
{
public:
  TEST_CLASS_INITIALIZE(CreateTheEngine)
  {
    g_engine = CreateEngine();
  }

  TEST_CLASS_CLEANUP(TerminateTheEngine)
  {
    g_engine->Terminate();
    g_engine = nullptr;
  }

  // The engine finds a Direct3D 11 device (WARP at worst); the log names it
  TEST_METHOD(HasADevice)
  {
    std::string name = g_engine->GetDeviceName();
    Logger::WriteMessage(("Direct3D 11 device: " + std::string(name.c_str())).c_str());

    Assert::AreNotEqual("no Direct3D 11 device", name.c_str(), false);
  }

  // A vertex-coloured quad (VertexL, transformed and lit in the vertex
  // shader) covers its part of the layer in its own colour, and the
  // background shows around it
  TEST_METHOD(ColoredQuadKeepsItsColor)
  {
    std::vector<VertexL> quad = ColoredQuad(1.0f, NEAR_Z, QUAD_COLOR); // image -0.5 to 0.5

    TRef<Surface> surface = RenderLayer([&](Context* _context) { DrawQuad(_context, quad); });

    AssertColor(surface, ImageToPixel(0.0f, 0.0f), QUAD_COLOR, L"quad centre");
    AssertColor(surface, ImageToPixel(-0.35f, 0.35f), QUAD_COLOR, L"quad corner");
    AssertColor(surface, ImageToPixel(-0.85f, 0.0f), BACKGROUND_COLOR, L"left of the quad");
    AssertColor(surface, ImageToPixel(0.0f, -0.85f), BACKGROUND_COLOR, L"below the quad");
  }

  // Image y is up: a quad above the axis lands in the top rows
  TEST_METHOD(ImageYIsUp)
  {
    std::vector<VertexL> quad = ColoredQuad(0.5f, NEAR_Z, QUAD_COLOR);

    for (VertexL& vertex : quad)
    {
      vertex.y += 1.0f; // image 0.25 to 0.75
    }

    TRef<Surface> surface = RenderLayer([&](Context* _context) { DrawQuad(_context, quad); });

    AssertColor(surface, ImageToPixel(0.0f, 0.5f), QUAD_COLOR, L"above the axis");
    AssertColor(surface, ImageToPixel(0.0f, -0.5f), BACKGROUND_COLOR, L"below the axis");
    Assert::IsTrue(ImageToPixel(0.0f, 0.5f).Y() < SURFACE_PIXELS / 2, L"image y up is a row in the top half");
  }

  // The nearer quad hides the farther one where they overlap, though it is
  // drawn first
  TEST_METHOD(DepthTestKeepsTheNearerSurface)
  {
    std::vector<VertexL> nearQuad = ColoredQuad(0.5f, NEAR_Z, NEAR_COLOR); // image -0.25 to 0.25
    std::vector<VertexL> farQuad = ColoredQuad(2.0f, FAR_Z, FAR_COLOR);    // image -0.5 to 0.5

    TRef<Surface> surface = RenderLayer(
      [&](Context* _context)
      {
        DrawQuad(_context, nearQuad);
        DrawQuad(_context, farQuad);
      });

    AssertColor(surface, ImageToPixel(0.0f, 0.0f), NEAR_COLOR, L"overlap");
    AssertColor(surface, ImageToPixel(0.375f, 0.0f), FAR_COLOR, L"far quad only");
    AssertColor(surface, ImageToPixel(0.75f, 0.0f), BACKGROUND_COLOR, L"outside both");
  }

  // Per-pixel lighting (Vertex): with the light at right angles to the
  // surface, neither the directional term nor the highlight adds anything,
  // and the surface shows the ambient level, which is linear
  TEST_METHOD(LitQuadShowsTheAmbientLevel)
  {
    constexpr float AMBIENT_LEVEL = 0.25f;
    std::vector<Vertex> quad = LitQuad(1.0f, NEAR_Z);

    TRef<Surface> surface = RenderLayer(
      [&](Context* _context)
      {
        _context->SetAmbientLevel(AMBIENT_LEVEL);
        _context->DirectionalLight(Vector(1.0f, 0.0f, 0.0f), Color(1.0f, 1.0f, 1.0f));
        DrawQuad(_context, quad);
      });

    float encoded = std::pow(AMBIENT_LEVEL, 1.0f / 2.2f);

    AssertColor(surface, ImageToPixel(0.0f, 0.0f), Color(encoded, encoded, encoded), L"lit quad");
  }

  // The global colour mode (Vertex) draws the global colour
  TEST_METHOD(GlobalColorQuadShowsTheGlobalColor)
  {
    std::vector<Vertex> quad = LitQuad(1.0f, NEAR_Z);

    TRef<Surface> surface = RenderLayer(
      [&](Context* _context)
      {
        _context->SetShadeMode(ShadeModeGlobalColor);
        _context->SetGlobalColor(QUAD_COLOR);
        DrawQuad(_context, quad);
      });

    AssertColor(surface, ImageToPixel(0.0f, 0.0f), QUAD_COLOR, L"global colour quad");
  }

  // An additive draw is deferred until the layer's opaque geometry is in,
  // leaves the coverage alone, and adds its light to what is behind the
  // layer: in gamma space, as the composite encodes it before blending
  TEST_METHOD(AdditiveQuadAddsToTheBackground)
  {
    std::vector<VertexL> quad = ColoredQuad(1.0f, NEAR_Z, ADDED_COLOR);

    TRef<Surface> surface = RenderLayer(
      [&](Context* _context)
      {
        _context->SetBlendMode(BlendModeAdd);
        DrawQuad(_context, quad);
      });

    Color sum(BACKGROUND_COLOR.R() + ADDED_COLOR.R(), BACKGROUND_COLOR.G() + ADDED_COLOR.G(), BACKGROUND_COLOR.B() + ADDED_COLOR.B());

    AssertColor(surface, ImageToPixel(0.0f, 0.0f), sum, L"background plus the added light");
    AssertColor(surface, ImageToPixel(-0.85f, 0.0f), BACKGROUND_COLOR, L"outside the quad");
  }

  // A one-pixel line (transformed in the vertex shader) is drawn along its
  // length and nowhere else
  TEST_METHOD(ThinLineIsDrawn)
  {
    const VertexL ends[] = {VertexL(-1.5f, 0.0f, NEAR_Z, LINE_COLOR.R(), LINE_COLOR.G(), LINE_COLOR.B(), 1.0f, 0.0f, 0.0f),
                            VertexL(1.5f, 0.0f, NEAR_Z, LINE_COLOR.R(), LINE_COLOR.G(), LINE_COLOR.B(), 1.0f, 0.0f, 0.0f)};
    const MeshIndex indices[] = {0, 1};

    TRef<Surface> surface = RenderLayer([&](Context* _context) { _context->DrawLines(ends, 2, indices, 2); });

    int rows = CountDrawnRows(surface, WorldToPixel(0.0f, 0.0f, NEAR_Z), 3);

    Assert::IsTrue(rows >= 1 && rows <= 2, (L"line rows at the centre: " + std::to_wstring(rows)).c_str());
    Assert::AreEqual(0, CountDrawnRows(surface, ImageToPixel(-0.9f, 0.0f), 3), L"line rows past its end");
  }

  // A line wider than a pixel (built from triangles in screen space on the
  // CPU) covers its width
  TEST_METHOD(WideLineCoversItsWidth)
  {
    const VertexL ends[] = {VertexL(-1.5f, 0.0f, NEAR_Z, LINE_COLOR.R(), LINE_COLOR.G(), LINE_COLOR.B(), 1.0f, 0.0f, 0.0f),
                            VertexL(1.5f, 0.0f, NEAR_Z, LINE_COLOR.R(), LINE_COLOR.G(), LINE_COLOR.B(), 1.0f, 0.0f, 0.0f)};
    const MeshIndex indices[] = {0, 1};

    TRef<Surface> surface = RenderLayer(
      [&](Context* _context)
      {
        _context->SetLineWidth(4.0f);
        _context->DrawLines(ends, 2, indices, 2);
      });

    WinPoint centre = WorldToPixel(0.0f, 0.0f, NEAR_Z);
    int rows = CountDrawnRows(surface, centre, 5);
    int solidRows = CountRows(surface, centre, 5, LINE_COLOR);

    Assert::IsTrue(rows >= 3 && rows <= 6, (L"wide line rows at the centre: " + std::to_wstring(rows)).c_str());
    Assert::IsTrue(solidRows >= 2, (L"wide line rows in its own colour: " + std::to_wstring(solidRows)).c_str());
  }

  // A model-space line that runs behind the eye: the geometry shader that
  // widens it cuts it off at the eye first, so only the part in front is
  // drawn. Left uncut, the part behind would project, upside down, onto the
  // same column below the axis.
  TEST_METHOD(WideLineBehindTheEyeIsCut)
  {
    // x / -z is -0.5 all along it; y / -z runs from 0.1 up to 0.4 at the
    // near plane (0.5), and would be negative behind the eye
    const VertexL ends[] = {VertexL(-1.0f, 0.2f, -2.0f, LINE_COLOR.R(), LINE_COLOR.G(), LINE_COLOR.B(), 1.0f, 0.0f, 0.0f),
                            VertexL(1.0f, 0.2f, 2.0f, LINE_COLOR.R(), LINE_COLOR.G(), LINE_COLOR.B(), 1.0f, 0.0f, 0.0f)};
    const MeshIndex indices[] = {0, 1};

    TRef<Surface> surface = RenderLayer(
      [&](Context* _context)
      {
        _context->SetLineWidth(4.0f);
        _context->DrawLines(ends, 2, indices, 2);
      });

    Assert::IsTrue(CountDrawnColumns(surface, ImageToPixel(-0.5f, 0.25f), 5) >= 3, L"the part in front of the eye");
    Assert::AreEqual(0, CountDrawnColumns(surface, ImageToPixel(-0.5f, -0.25f), 5), L"where the part behind would land");
  }

  // A point in screen vertices, as the star field draws them, is plotted
  // where it is
  TEST_METHOD(PointIsPlotted)
  {
    VertexScreen point = {};
    point.x = HALF_PIXELS;
    point.y = HALF_PIXELS;
    point.z = 0.5f;
    point.qw = 1.0f;
    point.color = MakeD3DCOLOR(LINE_COLOR);

    TRef<Surface> surface = RenderLayer([&](Context* _context) { _context->DrawPoints(&point, 1); });

    WinPoint centre(static_cast<int>(HALF_PIXELS), static_cast<int>(HALF_PIXELS));
    int pixels = 0;

    for (int dx = -1; dx <= 1; dx++)
    {
      pixels += CountDrawnRows(surface, WinPoint(centre.X() + dx, centre.Y()), 1);
    }

    Assert::IsTrue(pixels >= 1 && pixels <= 4, (L"point pixels: " + std::to_wstring(pixels)).c_str());
  }

  // A wide line drawn in 2D, outside any 3D layer (the training overlay's
  // pointers): in surface pixels, y up, through the same geometry shader
  TEST_METHOD(WideLineIn2D)
  {
    const VertexL ends[] = {VertexL(8.0f, HALF_PIXELS, 0.0f, LINE_COLOR.R(), LINE_COLOR.G(), LINE_COLOR.B(), 1.0f, 0.0f, 0.0f),
                            VertexL(56.0f, HALF_PIXELS, 0.0f, LINE_COLOR.R(), LINE_COLOR.G(), LINE_COLOR.B(), 1.0f, 0.0f, 0.0f)};
    const MeshIndex indices[] = {0, 1};

    TRef<Surface> surface = Render2D(
      [&](Context* _context)
      {
        _context->SetLineWidth(3.0f);
        _context->DrawLines(ends, 2, indices, 2);
      });

    WinPoint centre(static_cast<int>(HALF_PIXELS), static_cast<int>(HALF_PIXELS));
    int rows = CountDrawnRows(surface, centre, 4);

    Assert::IsTrue(rows >= 2 && rows <= 4, (L"2D wide line rows: " + std::to_wstring(rows)).c_str());
    Assert::IsTrue(CountRows(surface, centre, 4, LINE_COLOR) >= 1, L"2D wide line rows in its own colour");
    Assert::AreEqual(0, CountDrawnRows(surface, WinPoint(4, centre.Y()), 4), L"2D wide line rows past its end");
  }

  // Two draws whose vertices (about 2 MB each, most of them unused padding)
  // overrun the 4 MB vertex ring, so the second wraps it: the first must
  // still draw from its own data
  TEST_METHOD(DrawsThatWrapTheVertexRing)
  {
    constexpr int PADDED_VERTICES = 60000;

    std::vector<VertexL> nearQuad = ColoredQuad(0.5f, NEAR_Z, NEAR_COLOR);
    std::vector<VertexL> farQuad = ColoredQuad(2.0f, FAR_Z, FAR_COLOR);
    nearQuad.resize(PADDED_VERTICES, nearQuad[0]);
    farQuad.resize(PADDED_VERTICES, farQuad[0]);

    TRef<Surface> surface = RenderLayer(
      [&](Context* _context)
      {
        DrawQuad(_context, nearQuad);
        DrawQuad(_context, farQuad);
      });

    AssertColor(surface, ImageToPixel(0.0f, 0.0f), NEAR_COLOR, L"the first draw");
    AssertColor(surface, ImageToPixel(0.375f, 0.0f), FAR_COLOR, L"the second draw");
  }

  // 300 draws with their own transforms wrap the constant ring twice
  // (CheckDrawsWithTheirOwnTransforms); on WARP, as in CI, the constants are
  // bound at offsets in the ring
  TEST_METHOD(DrawsThatWrapTheConstantRing)
  {
    CheckDrawsWithTheirOwnTransforms();
    Logger::WriteMessage(D3D11ConstantOffsetsInUse() ? "constants: ring, bound at offsets" : "constants: one buffer, discarded per draw");
  }

  // The same draws where the device cannot bind constants at an offset: one
  // buffer, discarded for every draw (CI's WARP never takes this path unless
  // told to)
  TEST_METHOD(ConstantFallbackDrawsTheSame)
  {
    struct Restore
    {
      ~Restore()
      {
        D3D11AllowConstantOffsets(true);
      }
    } restore;

    D3D11AllowConstantOffsets(false);
    CheckDrawsWithTheirOwnTransforms();
    Assert::IsFalse(D3D11ConstantOffsetsInUse(), L"the fallback is in use");
  }

  // A 2D translation (outside any 3D layer) moves model-space geometry too:
  // it goes into the perspective matrix Device3D composes. (Culling is off:
  // the default, counter-clockwise, culls these quads once y is flipped.)
  TEST_METHOD(TranslateIn2DMovesTheGeometry)
  {
    std::vector<VertexL> quad = ColoredQuad(3.0f, 0.0f, QUAD_COLOR);

    TRef<Surface> surface = Render2D(
      [&](Context* _context)
      {
        _context->SetCullMode(CullModeNone);
        _context->Translate(Point(40.0f, 20.0f));
        DrawQuad(_context, quad);
      });

    AssertColor(surface, WinPoint(40, SURFACE_PIXELS - 20), QUAD_COLOR, L"where the translation puts the quad");
    AssertColor(surface, WinPoint(1, SURFACE_PIXELS - 2), BACKGROUND_COLOR, L"by the origin, inside the quad untranslated");
  }

  // 2D fills on a surface the GPU drew into are quads too, streamed through
  // their own 1 MB ring: four passes over every pixel (16384 quads of 80
  // bytes) wrap it, and the last pass is what shows
  TEST_METHOD(FillsThatWrapTheQuadRing)
  {
    const Color passColors[] = {NEAR_COLOR, FAR_COLOR, LINE_COLOR, QUAD_COLOR};

    TRef<Surface> surface = RenderLayer([&](Context* _context) {});

    for (const Color& color : passColors)
    {
      for (int y = 0; y < SURFACE_PIXELS; y++)
      {
        for (int x = 0; x < SURFACE_PIXELS; x++)
        {
          surface->FillRect(WinRect(x, y, x + 1, y + 1), color);
        }
      }
    }

    AssertColor(surface, WinPoint(0, 0), QUAD_COLOR, L"the first pixel");
    AssertColor(surface, WinPoint(SURFACE_PIXELS / 2, SURFACE_PIXELS / 2), QUAD_COLOR, L"the centre");
    AssertColor(surface, WinPoint(SURFACE_PIXELS - 1, SURFACE_PIXELS - 1), QUAD_COLOR, L"the last pixel");
  }

  // A mesh (TMeshGeo) is drawn from its GPU copy: made on the first draw,
  // the size of its arrays, kept for the next frame, and freed with the mesh
  TEST_METHOD(MeshStaysOnTheGpu)
  {
    std::vector<VertexL> vertices = ColoredQuad(1.0f, NEAR_Z, QUAD_COLOR);
    std::vector<MeshIndex> indices(QUAD_INDICES, QUAD_INDICES + 6);
    INT64 meshBytes = static_cast<INT64>(vertices.size() * sizeof(VertexL) + indices.size() * sizeof(MeshIndex));
    INT64 before = g_d3d11Stats.bytesResident3D;

    {
      TRef<Geo> mesh = Geo::CreateMesh(vertices, indices);

      TRef<Surface> first = RenderLayer([&](Context* _context) { mesh->Render(_context); });
      AssertColor(first, ImageToPixel(0.0f, 0.0f), QUAD_COLOR, L"first frame");
      Assert::AreEqual(before + meshBytes, g_d3d11Stats.bytesResident3D, L"resident after the first frame");

      TRef<Surface> second = RenderLayer([&](Context* _context) { mesh->Render(_context); });
      AssertColor(second, ImageToPixel(0.0f, 0.0f), QUAD_COLOR, L"second frame");
      Assert::AreEqual(before + meshBytes, g_d3d11Stats.bytesResident3D, L"resident after the second frame");
    }

    Assert::AreEqual(before, g_d3d11Stats.bytesResident3D, L"resident after the mesh is gone");
  }

  // An additive mesh is deferred, and replayed from its GPU copy
  TEST_METHOD(AdditiveMeshIsReplayedFromTheGpu)
  {
    std::vector<VertexL> vertices = ColoredQuad(1.0f, NEAR_Z, ADDED_COLOR);
    std::vector<MeshIndex> indices(QUAD_INDICES, QUAD_INDICES + 6);
    TRef<Geo> mesh = Geo::CreateMesh(vertices, indices);

    TRef<Surface> surface = RenderLayer(
      [&](Context* _context)
      {
        _context->SetBlendMode(BlendModeAdd);
        mesh->Render(_context);
      });

    Color sum(BACKGROUND_COLOR.R() + ADDED_COLOR.R(), BACKGROUND_COLOR.G() + ADDED_COLOR.G(), BACKGROUND_COLOR.B() + ADDED_COLOR.B());

    AssertColor(surface, ImageToPixel(0.0f, 0.0f), sum, L"background plus the mesh's light");
  }
};

} // namespace RenderTests
