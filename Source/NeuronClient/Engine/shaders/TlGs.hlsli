//////////////////////////////////////////////////////////////////////////////
//
// Lines wider than a pixel, for model-space geometry (Context::SetLineWidth
// above 1): each line of the transformed list becomes a quad its width in
// pixels across, perpendicular to the line on the screen. This is what
// Device3D's DrawLinesWithPolygons builds from screen vertices, and what the
// CPU transform did for model-space lines before it went: no joins and no
// caps, texture v 0 on the line's left (y down) and 1 on its right, u along
// it as the vertices have it.
//
// The part of a line behind the eye (w <= 0, where the projection turns
// over) is cut off before the line is widened; the rasterizer clips the rest
// of it to the frustum and the extra clip planes, as it clips triangles.
//
// g_params: y half the width in pixels, zw 2 / the surface size (pixels to
// clip space). Define TL_NORMAL and TL_FLAT as for Tl.hlsli.
//
//////////////////////////////////////////////////////////////////////////////

#define TL_GEOMETRY
#include "Tl.hlsli"

//
// The smallest w kept: a point at w = 0 projects to infinity
//

static const float MIN_W = 1e-5;

VertexOut Interpolate(VertexOut _from, VertexOut _to, float _t)
{
    VertexOut result;
    result.position = lerp(_from.position, _to.position, _t);
    result.color    = lerp(_from.color, _to.color, _t);
    result.uv       = lerp(_from.uv, _to.uv, _t);
#ifdef TL_NORMAL
    result.normal   = lerp(_from.normal, _to.normal, _t);
    result.eye      = lerp(_from.eye, _to.eye, _t);
#endif
    result.clip     = lerp(_from.clip, _to.clip, _t);
    return result;
}

//
// One corner: the end moved by _offset (clip space per unit of w, so a
// constant distance in pixels), on the side _v of the line. Flat shading
// takes the line's first vertex for the whole quad.
//

VertexOut Corner(VertexOut _end, float2 _offset, float _v, VertexOut _first)
{
    _end.position.xy += _offset * _end.position.w;
    _end.uv.y         = _v;
#ifdef TL_FLAT
    _end.color        = _first.color;
#ifdef TL_NORMAL
    _end.normal       = _first.normal;
#endif
#endif
    return _end;
}

[maxvertexcount(4)]
void main(line VertexOut _line[2], inout TriangleStream<VertexOut> _quad)
{
    VertexOut a = _line[0];
    VertexOut b = _line[1];

    if (a.position.w < MIN_W && b.position.w < MIN_W) {
        return;
    }

    if (a.position.w < MIN_W) {
        a = Interpolate(a, b, (MIN_W - a.position.w) / (b.position.w - a.position.w));
    } else if (b.position.w < MIN_W) {
        b = Interpolate(b, a, (MIN_W - b.position.w) / (a.position.w - b.position.w));
    }

    //
    // The line on the screen, in pixels with y down, and its left side
    //

    float2 pixelsPerUnit = float2(1, -1) / g_params.zw;
    float2 forward       = (b.position.xy / b.position.w - a.position.xy / a.position.w) * pixelsPerUnit;
    float  length2       = dot(forward, forward);

    if (length2 == 0) {
        return;
    }

    float2 left   = float2(-forward.y, forward.x) * (g_params.y * rsqrt(length2));
    float2 offset = left * g_params.zw * float2(1, -1);

    _quad.Append(Corner(a,  offset, 0, _line[0]));
    _quad.Append(Corner(a, -offset, 1, _line[0]));
    _quad.Append(Corner(b,  offset, 0, _line[0]));
    _quad.Append(Corner(b, -offset, 1, _line[0]));
}
