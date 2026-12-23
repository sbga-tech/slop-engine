#include "mcp/prelude.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <memory>
#include <set>
#include <utility>

#include "boundbox.h"
#include "stocksolids.h"
#include "options.h"
#include "mcp/brushes.h"
#include "mcp/tools.h"

CMapClass *CreateArch(BoundBox *box, float startAngle, int sides, float arc, int wallWidth, int addHeight, BOOL preview);
CMapClass *CreateTorus(BoundBox *box, float startAngle, int sides, float arc, int wallWidth, float crossSectionRadius,
                      float rotationStartAngle, int rotationSides, float rotationArc, int addHeight, BOOL preview);

namespace hm::brush
{
namespace
{
constexpr float epsilon = 0.01f;
constexpr int max_faces = 512;
Vec3 add(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 sub(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 mul(Vec3 a, float b) { return {a.x * b, a.y * b, a.z * b}; }
float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float length(Vec3 a) { return std::sqrt(dot(a, a)); }
bool close(Vec3 a, Vec3 b) { return dot(sub(a, b), sub(a, b)) < epsilon * epsilon; }
bool finite(Vec3 p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
bool inside_world(Vec3 p) { return finite(p) && std::abs(p.x) <= 32768 && std::abs(p.y) <= 32768 && std::abs(p.z) <= 32768; }

void create_face(MapFace &face, const std::vector<Vec3> &points, std::vector<Vector> &winding)
{
    winding.clear();
    winding.reserve(points.size());
    for (const auto &p : points)
        winding.emplace_back(p.x, p.y, p.z);
    face.CreateFace(winding.data(), static_cast<int>(winding.size()));
}

bool geometry_valid(MapSolid *s, std::string &error)
{
    if (!valid(s) || solid::face_count(s) < 4)
    {
        error = "The planes do not enclose a valid three-dimensional convex solid.";
        return false;
    }
    for (int i = 0; i < solid::face_count(s); ++i)
    {
        const auto points = face::points(solid::face(s, i));
        if (points.size() < 3)
        {
            error = "The solid contains an empty or degenerate face.";
            return false;
        }
        for (auto p : points)
            if (!inside_world(p))
            {
                error = "The solid is unbounded or extends beyond Hammer's +/-32768 coordinate range.";
                return false;
            }
    }
    if (volume(s) <= 0.001)
    {
        error = "The solid has no positive enclosed volume.";
        return false;
    }
    return true;
}

bool closed_surface(MapSolid *s, std::string &error)
{
    const auto topo = topology(s);
    for (const auto edge : topo.edges)
    {
        int incidence = 0;
        for (const auto &polygon : topo.faces)
            for (size_t i = 0; i < polygon.size(); ++i)
            {
                int a = polygon[i], b = polygon[(i + 1) % polygon.size()];
                incidence += (std::min(a, b) == edge[0] && std::max(a, b) == edge[1]);
            }
        if (incidence != 2)
        {
            error = "Face windings must form a closed surface with exactly two faces at every edge.";
            return false;
        }
    }
    return true;
}

void finish_created(MapClass *o, const std::string &material)
{
    if (!o) throw mcp::ToolError("Hammer could not create the requested primitive; check its dimensions and side counts.");
    const std::string resolvedMaterial = material.empty() ? default_material() : material;
    for (auto *s : solids_in(o))
    {
        set_material(s, resolvedMaterial);
        // Stock builders add explicit windings without setting the solid's validity.
        s->SetValid(true);
        std::string error;
        if (!geometry_valid(s, error))
            throw mcp::ToolError(error);
    }
    obj::calc_bounds(o);
}

bool supporting(const Plane &p, const std::vector<Vec3> &points)
{
    return std::all_of(points.begin(), points.end(), [&](Vec3 v) { return plane_distance(p, v) <= epsilon; });
}
} // namespace

Plane plane_from_points(const Vec3 &a, const Vec3 &b, const Vec3 &c)
{
    auto n = cross(sub(a, b), sub(c, b));
    const float size = length(n);
    if (!finite(a) || !finite(b) || !finite(c) || size < 0.000001f)
        throw mcp::ToolError("Plane points must be finite and non-collinear.");
    n = mul(n, 1.0f / size);
    return {n, dot(a, n)};
}
float plane_distance(const Plane &p, const Vec3 &v) { return dot(p.normal, v) - p.dist; }

bool FaceFilter::matches(Vec3 outward) const
{
    return sides ? std::abs(outward.z) <= 0.1f : dot(normal, outward) >= min_dot;
}
FaceFilter face_filter(const std::string &direction)
{
    FaceFilter out;
    if (direction == "top" || direction == "+z") out.normal = {0, 0, 1};
    else if (direction == "bottom" || direction == "-z") out.normal = {0, 0, -1};
    else if (direction == "+x") out.normal = {1, 0, 0};
    else if (direction == "-x") out.normal = {-1, 0, 0};
    else if (direction == "+y") out.normal = {0, 1, 0};
    else if (direction == "-y") out.normal = {0, -1, 0};
    else if (direction == "sides") out.sides = true;
    else throw mcp::ToolError("face direction must be top, bottom, sides, +x, -x, +y, -y, +z or -z");
    return out;
}

MapSolid *new_solid() { return new CMapSolid; }
void destroy(MapClass *o) { delete o; }
MapSolid *copy_solid(MapSolid *s)
{
    auto *copy = static_cast<MapSolid *>(s->Copy(false));
    copy->SetParent(nullptr);
    copy->SetValid(s->IsValid());
    return copy;
}
std::string default_material()
{
    const char *name = GetDefaultTextureName();
    return name ? name : "";
}
int texture_alignment() { return Options.GetTextureAlignment(); }
void set_material(MapSolid *s, const std::string &material, int faceIndex)
{
    s->SetTexture(material.c_str(), faceIndex);
}
void set_face_material(MapFace *f, const std::string &material) { f->SetTexture(material.c_str()); }
void apply_uv(MapFace *f, const FaceUV &uv)
{
    auto &texture = f->texture;
    texture.UAxis.Init(uv.uaxis[0], uv.uaxis[1], uv.uaxis[2], uv.uaxis[3]);
    texture.VAxis.Init(uv.vaxis[0], uv.vaxis[1], uv.vaxis[2], uv.vaxis[3]);
    texture.rotate = uv.rotation;
    texture.scale[0] = uv.scale[0];
    texture.scale[1] = uv.scale[1];
    if (uv.lightmap_scale > 0) texture.nLightmapScale = uv.lightmap_scale;
    f->CalcTextureCoords();
}
void init_texture_axes(MapFace *f, uint32_t flags) { f->InitializeTextureAxes(Options.GetTextureAlignment(), flags); }
int face_id(MapFace *f) { return f->GetFaceID(); }
void set_face_id(MapFace *f, int id) { f->SetFaceID(id); }
int next_face_id(MapDoc *d) { return doc::world(d)->FaceID_GetNext(); }
bool valid(MapSolid *s) { return s->IsValid(); }

MapSolid *create_box(const Vec3 &mins, const Vec3 &maxs, const std::string &material)
{
    const Vec3 a0{mins.x, mins.y, mins.z}, a1{maxs.x, mins.y, mins.z};
    const Vec3 a2{maxs.x, maxs.y, mins.z}, a3{mins.x, maxs.y, mins.z};
    const Vec3 a4{mins.x, mins.y, maxs.z}, a5{maxs.x, mins.y, maxs.z};
    const Vec3 a6{maxs.x, maxs.y, maxs.z}, a7{mins.x, maxs.y, maxs.z};
    std::vector<FaceSpec> specs(6);
    specs[0].points = {a7, a6, a5, a4};
    specs[1].points = {a0, a1, a2, a3};
    specs[2].points = {a7, a4, a0, a3};
    specs[3].points = {a2, a1, a5, a6};
    specs[4].points = {a6, a7, a3, a2};
    specs[5].points = {a1, a0, a4, a5};
    std::string error;
    auto *s = create_from_windings(specs, material, error);
    if (!s) throw mcp::ToolError(error);
    return s;
}

MapSolid *create_prism(const std::vector<Vec3> &base, float height, const std::string &material, std::string &error)
{
    if (base.size() < 3 || !std::isfinite(height) || height <= 0)
    {
        error = "A prism needs at least three convex base corners and positive height.";
        return nullptr;
    }
    std::vector<FaceSpec> faces(base.size() + 2);
    faces[0].points = base;
    faces[1].points.reserve(base.size());
    for (auto i = base.rbegin(); i != base.rend(); ++i)
        faces[1].points.push_back(add(*i, {0, 0, height}));
    for (size_t i = 0; i < base.size(); ++i)
    {
        const Vec3 a = base[i], b = base[(i + 1) % base.size()];
        faces[i + 2].points = {a, add(a, {0, 0, height}), add(b, {0, 0, height}), b};
    }
    return create_from_windings(faces, material, error);
}

MapSolid *create_primitive(Primitive type, const Vec3 &mins, const Vec3 &maxs, int sides, const std::string &material)
{
    if (type == Primitive::Sphere)
    {
        // Hammer's n-by-n latitude/longitude topology, without StockSphere's
        // independent integer rounding of rings (which produces non-planar quads).
        constexpr double pi = 3.14159265358979323846;
        const auto center = mul(add(mins, maxs), 0.5f), half = mul(sub(maxs, mins), 0.5f);
        const auto point = [&](int latitude, int longitude) -> Vec3 {
            if (latitude == 0) return {center.x, center.y, maxs.z};
            if (latitude == sides) return {center.x, center.y, mins.z};
            const double theta = pi * latitude / sides, phi = 2 * pi * (longitude % sides) / sides;
            return {center.x + static_cast<float>(half.x * std::sin(theta) * std::cos(phi)),
                    center.y + static_cast<float>(half.y * std::sin(theta) * std::sin(phi)),
                    center.z + static_cast<float>(half.z * std::cos(theta))};
        };
        std::vector<FaceSpec> faces;
        faces.reserve(sides * sides);
        for (int row = 0; row < sides; ++row)
            for (int column = 0; column < sides; ++column)
            {
                FaceSpec face;
                if (row > 0) face.points.push_back(point(row, column + 1));
                face.points.push_back(point(row, column));
                face.points.push_back(point(row + 1, column));
                if (row + 1 < sides) face.points.push_back(point(row + 1, column + 1));
                const auto plane = plane_from_points(face.points[0], face.points[1], face.points[2]);
                if (plane_distance(plane, center) > 0) std::reverse(face.points.begin(), face.points.end());
                faces.push_back(std::move(face));
            }
        std::string error;
        auto *s = create_from_windings(faces, material, error);
        if (!s) throw mcp::ToolError(error);
        return s;
    }
    BoundBox box(mins, maxs);
    auto s = std::make_unique<CMapSolid>();
    const auto alignment = Options.GetTextureAlignment();
    const auto build = [&](auto &&stock) {
        stock.SetFromBox(&box);
        if constexpr (requires { stock.fieldSideCount; })
            stock.SetFieldData(stock.fieldSideCount, sides);
        stock.CreateMapSolid(s.get(), alignment);
    };
    switch (type)
    {
    case Primitive::Block: build(StockBlock{}); break;
    case Primitive::Wedge: build(StockWedge{}); break;
    case Primitive::Cylinder: build(StockCylinder{}); break;
    case Primitive::Spike: build(StockSpike{}); break;
    case Primitive::Sphere: break; // handled by the planar winding generator above
    }
    finish_created(s.get(), material);
    return s.release();
}
MapClass *create_arch(const Vec3 &mins, const Vec3 &maxs, float startAngle, int sides, float arc, int wallWidth, int addHeight,
                      const std::string &material)
{
    BoundBox box(mins, maxs);
    std::unique_ptr<MapClass> o(CreateArch(&box, startAngle, sides, arc, wallWidth, addHeight, FALSE));
    finish_created(o.get(), material);
    return o.release();
}
MapClass *create_torus(const Vec3 &mins, const Vec3 &maxs, float startAngle, int sides, float arc, int wallWidth,
                       float crossSectionRadius, float rotationStartAngle, int rotationSides, float rotationArc, int addHeight,
                       const std::string &material)
{
    BoundBox box(mins, maxs);
    std::unique_ptr<MapClass> o(CreateTorus(&box, startAngle, sides, arc, wallWidth, crossSectionRadius,
                                           rotationStartAngle, rotationSides, rotationArc, addHeight, FALSE));
    finish_created(o.get(), material);
    return o.release();
}

MapSolid *create_from_planes(const std::vector<FaceSpec> &faces, const std::string &material, std::string &error, std::vector<int> *unused)
{
    error.clear();
    if (faces.size() < 4 || faces.size() > max_faces)
    {
        error = "Provide between 4 and 512 outward-facing bounding planes.";
        return nullptr;
    }
    auto s = std::make_unique<CMapSolid>();
    const std::string resolvedMaterial = material.empty() ? default_material() : material;
    for (size_t i = 0; i < faces.size(); ++i)
    {
        const auto &spec = faces[i];
        Plane p;
        if (spec.plane)
        {
            p = *spec.plane;
            const float n = length(p.normal);
            if (!finite(p.normal) || !std::isfinite(p.dist) || n < 0.000001f)
            {
                error = "Each plane needs a finite non-zero normal and finite distance.";
                return nullptr;
            }
            p.normal = mul(p.normal, 1 / n);
            p.dist /= n;
        }
        else
        {
            if (spec.points.size() < 3)
            {
                error = "Each face needs normal/dist or at least three plane points.";
                return nullptr;
            }
            p = plane_from_points(spec.points[0], spec.points[1], spec.points[2]);
        }
        MapFace f;
        f.plane.normal = p.normal;
        f.plane.dist = p.dist;
        set_face_material(&f, spec.material.empty() ? resolvedMaterial : spec.material);
        // Store input index across CreateFromPlanes' removal of redundant planes.
        set_face_id(&f, static_cast<int>(i) + 1);
        init_texture_axes(&f);
        s->AddFace(&f);
    }
    if (!s->CreateFromPlanes(CREATE_BUILD_PLANE_POINTS) || !geometry_valid(s.get(), error))
    {
        if (error.empty()) error = "Hammer rejected these planes; ensure their normals point outward and they enclose non-zero volume.";
        return nullptr;
    }
    std::vector<bool> used(unused ? faces.size() : 0, false);
    for (int i = 0; i < solid::face_count(s.get()); ++i)
    {
        auto *f = solid::face(s.get(), i);
        const int input = face_id(f) - 1;
        if (input >= 0 && input < static_cast<int>(faces.size()))
        {
            if (unused) used[input] = true;
            if (faces[input].uv) apply_uv(f, *faces[input].uv);
        }
        set_face_id(f, 0);
    }
    if (unused)
    {
        unused->clear();
        for (size_t i = 0; i < used.size(); ++i) if (!used[i]) unused->push_back(static_cast<int>(i));
    }
    obj::calc_bounds(s.get());
    return s.release();
}

MapSolid *create_from_windings(const std::vector<FaceSpec> &faces, const std::string &material, std::string &error)
{
    error.clear();
    if (faces.size() < 4 || faces.size() > max_faces)
    { error = "Provide between 4 and 512 face windings."; return nullptr; }
    auto s = std::make_unique<CMapSolid>();
    const std::string resolvedMaterial = material.empty() ? default_material() : material;
    std::vector<Vector> winding;
    for (const auto &spec : faces)
    {
        if (spec.points.size() < 3) { error = "Each face winding requires at least three points."; return nullptr; }
        const auto p = plane_from_points(spec.points[0], spec.points[1], spec.points[2]);
        for (auto v : spec.points)
        {
            if (!inside_world(v)) { error = "Winding points must be finite and within +/-32768."; return nullptr; }
            if (std::abs(plane_distance(p, v)) > epsilon)
            { error = "Face windings must be planar; triangulate non-planar faces before creating the solid."; return nullptr; }
        }
        for (const auto &other : faces)
            for (auto v : other.points)
                if (plane_distance(p, v) > epsilon)
                { error = "The face windings do not describe a convex solid with outward-facing normals."; return nullptr; }
        for (size_t i = 0; i < spec.points.size(); ++i)
        {
            const auto a = spec.points[i], edge = sub(spec.points[(i + 1) % spec.points.size()], a);
            for (auto v : spec.points)
                if (dot(cross(edge, sub(v, a)), p.normal) > epsilon * length(edge))
                { error = "Each face winding must be a convex polygon in Hammer winding order."; return nullptr; }
        }
        MapFace f;
        create_face(f, spec.points, winding);
        init_texture_axes(&f);
        set_face_material(&f, spec.material.empty() ? resolvedMaterial : spec.material);
        if (spec.uv) apply_uv(&f, *spec.uv);
        s->AddFace(&f);
    }
    if (!closed_surface(s.get(), error)) return nullptr;
    s->SetValid(true);
    if (!geometry_valid(s.get(), error)) return nullptr;
    obj::calc_bounds(s.get());
    return s.release();
}

std::vector<Plane> convex_hull_planes(const std::vector<Vec3> &input, std::string &error)
{
    error.clear();
    std::vector<Vec3> points;
    for (auto p : input)
    {
        if (!inside_world(p)) { error = "Hull points must be finite and within +/-32768."; return {}; }
        if (std::none_of(points.begin(), points.end(), [&](Vec3 q) { return close(p, q); })) points.push_back(p);
    }
    if (points.size() < 4) { error = "A convex solid needs at least four distinct non-coplanar points."; return {}; }
    std::vector<Plane> planes;
    for (size_t a = 0; a + 2 < points.size(); ++a)
        for (size_t b = a + 1; b + 1 < points.size(); ++b)
            for (size_t c = b + 1; c < points.size(); ++c)
            {
                Vec3 n = cross(sub(points[a], points[b]), sub(points[c], points[b]));
                const float size = length(n);
                if (size < 0.000001f) continue;
                n = mul(n, 1 / size);
                Plane p{n, dot(n, points[a])};
                bool front = false, back = false;
                for (auto q : points)
                {
                    const float dist = plane_distance(p, q);
                    front |= dist > epsilon;
                    back |= dist < -epsilon;
                    if (front && back) break;
                }
                if (front == back) continue; // crosses the hull, or all points are coplanar
                if (front) { p.normal = mul(p.normal, -1); p.dist = -p.dist; }
                const bool duplicate = std::any_of(planes.begin(), planes.end(), [&](const Plane &q)
                    { return dot(p.normal, q.normal) > 0.99999f && std::abs(p.dist - q.dist) < epsilon; });
                if (!duplicate) planes.push_back(p);
            }
    if (planes.size() < 4) error = "The points are coplanar or cannot enclose a three-dimensional solid.";
    if (planes.size() > max_faces) { error = "The convex hull exceeds Hammer's 512-face limit; reduce the point count."; planes.clear(); }
    return planes;
}

Topology topology(MapSolid *s)
{
    Topology result;
    std::set<std::array<int, 2>> edges;
    result.faces.reserve(solid::face_count(s));
    for (int i = 0; i < solid::face_count(s); ++i)
    {
        std::vector<int> indices;
        for (auto p : face::points(solid::face(s, i)))
        {
            auto found = std::find_if(result.vertices.begin(), result.vertices.end(), [&](Vec3 q) { return close(p, q); });
            int index = static_cast<int>(found - result.vertices.begin());
            if (found == result.vertices.end()) result.vertices.push_back(p);
            indices.push_back(index);
        }
        for (size_t j = 0; j < indices.size(); ++j)
        {
            int a = indices[j], b = indices[(j + 1) % indices.size()];
            if (a != b) edges.insert({std::min(a, b), std::max(a, b)});
        }
        result.faces.push_back(std::move(indices));
    }
    result.edges.assign(edges.begin(), edges.end());
    return result;
}
void bounds(MapSolid *s, Vec3 &mins, Vec3 &maxs)
{
    mins = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    maxs = mul(mins, -1);
    for (int i = 0; i < solid::face_count(s); ++i)
        for (auto p : face::points(solid::face(s, i)))
        {
            mins = {std::min(mins.x, p.x), std::min(mins.y, p.y), std::min(mins.z, p.z)};
            maxs = {std::max(maxs.x, p.x), std::max(maxs.y, p.y), std::max(maxs.z, p.z)};
        }
}
double volume(MapSolid *s)
{
    // Shift to the center before summing tetrahedra to avoid cancellation far from the origin.
    Vec3 mins, maxs;
    bounds(s, mins, maxs);
    const Vec3 center = mul(add(mins, maxs), 0.5f);
    double result = 0;
    for (int i = 0; i < solid::face_count(s); ++i)
    {
        const auto pts = face::points(solid::face(s, i));
        if (pts.size() < 3) continue;
        const auto a = sub(pts[0], center);
        for (size_t j = 1; j + 1 < pts.size(); ++j)
        {
            const auto b = sub(pts[j], center), c = sub(pts[j + 1], center);
            // Hammer windings have the opposite handedness of the outward normal.
            result -= static_cast<double>(a.x) * (static_cast<double>(b.y) * c.z - static_cast<double>(b.z) * c.y) / 6.0;
            result -= static_cast<double>(a.y) * (static_cast<double>(b.z) * c.x - static_cast<double>(b.x) * c.z) / 6.0;
            result -= static_cast<double>(a.z) * (static_cast<double>(b.x) * c.y - static_cast<double>(b.y) * c.x) / 6.0;
        }
    }
    return result;
}
std::vector<MapSolid *> solids_in(MapClass *o)
{
    std::vector<MapSolid *> result;
    if (auto *s = solid::cast(o)) result.push_back(s);
    obj::for_each_descendant(o, [&](MapClass *child) { if (auto *s = solid::cast(child)) result.push_back(s); return true; });
    return result;
}
std::vector<MapSolid *> world_solids(MapDoc *d) { return solids_in(doc::world(d)); }

bool subtract(MapSolid *from, MapClass *with, std::vector<MapSolid *> &outside)
{
    CMapObjectList result;
    const bool intersected = from->Subtract(nullptr, &result, with);
    // Native Carve returns unchanged outside copies even when it reports no
    // intersection. Our wrapper keeps the caller's original in that case.
    if (!intersected)
    {
        for (int i = 0; i < result.Count(); ++i) destroy(result[i]);
        return false;
    }
    for (int i = 0; i < result.Count(); ++i)
        if (auto *s = solid::cast(result[i])) outside.push_back(s);
    return intersected;
}
int split(MapSolid *s, const Plane &input, MapSolid **front, MapSolid **back)
{
    const float n = length(input.normal);
    if (!finite(input.normal) || !std::isfinite(input.dist) || n < 0.000001f)
        throw mcp::ToolError("Clip plane needs a finite, non-zero normal and finite distance.");
    PLANE plane{mul(input.normal, 1 / n), input.dist / n, {}};
    return s->Split(&plane, front, back);
}

void trans_move(MapClass *o, const Vec3 &delta)
{
    o->TransMove(delta);
}
void trans_scale(MapClass *o, const Vec3 &pivot, const Vec3 &scale)
{
    o->TransScale(pivot, scale);
}
void trans_rotate(MapClass *o, const Vec3 &pivot, float pitch, float yaw, float roll)
{
    // Preserve the helper's positive world-axis rotations; Hammer reverses its Y input.
    o->TransRotate(pivot, QAngle(pitch, -yaw, roll));
}

bool move_vertices(MapDoc *d, MapSolid *s, const std::vector<VertexMove> &moves, bool allowMerge, std::string &error)
{
    error.clear();
    auto topo = topology(s);
    for (int i = 0; i < solid::face_count(s); ++i)
        if (face::has_displacement(solid::face(s, i)))
        { error = "Vertex editing a displacement brush is not supported; destroy its displacement first."; return false; }
    for (auto move : moves)
    {
        if (move.index < 0 || move.index >= static_cast<int>(topo.vertices.size()))
        { error = "Vertex index is out of range; obtain current indices with brush_info detail:full."; return false; }
        if (!inside_world(move.to)) { error = "Moved vertices must be finite and within +/-32768."; return false; }
        topo.vertices[move.index] = move.to;
    }
    if (!allowMerge)
        for (size_t i = 0; i < topo.vertices.size(); ++i)
            for (size_t j = i + 1; j < topo.vertices.size(); ++j)
                if (close(topo.vertices[i], topo.vertices[j]))
                { error = "This move merges vertices; pass allow_merge:true to permit collapsing edges/faces."; return false; }

    struct Polygon { int source; std::vector<Vec3> points; };
    std::vector<Polygon> polygons;
    for (size_t faceIndex = 0; faceIndex < topo.faces.size(); ++faceIndex)
    {
        std::vector<Vec3> pts;
        for (auto index : topo.faces[faceIndex])
        {
            auto p = topo.vertices[index];
            if (std::none_of(pts.begin(), pts.end(), [&](Vec3 q) { return close(p, q); })) pts.push_back(p);
        }
        if (pts.size() < 3)
        {
            if (allowMerge) continue;
            error = "The move collapses a face."; return false;
        }
        // Preserve collinear boundary vertices: deleting one from only this face
        // creates a T-junction against its neighbors. Rotate the cyclic winding
        // so native CreateFace receives a non-collinear first triple instead.
        size_t first = 0;
        while (first < pts.size() &&
               length(cross(sub(pts[first], pts[(first + 1) % pts.size()]),
                            sub(pts[(first + 2) % pts.size()], pts[(first + 1) % pts.size()]))) < 0.00001f)
            ++first;
        if (first == pts.size()) { if (allowMerge) continue; error = "The move collapses a face to a line."; return false; }
        std::rotate(pts.begin(), pts.begin() + first, pts.end());
        auto p = plane_from_points(pts[0], pts[1], pts[2]);
        const bool planar = std::all_of(pts.begin(), pts.end(), [&](Vec3 q) { return std::abs(plane_distance(p, q)) <= epsilon; });
        if (planar)
        {
            if (!supporting(p, topo.vertices)) { error = "The move would make the brush non-convex or invert a face."; return false; }
            polygons.push_back({static_cast<int>(faceIndex), std::move(pts)});
            continue;
        }
        // Choose the convex triangulation of a warped face. An arbitrary fixed diagonal can be concave.
        bool found = false;
        for (size_t start = 0; start < pts.size() && !found; ++start)
        {
            std::vector<Polygon> triangles;
            bool good = true;
            for (size_t j = 1; j + 1 < pts.size(); ++j)
            {
                std::vector<Vec3> tri{pts[start], pts[(start + j) % pts.size()], pts[(start + j + 1) % pts.size()]};
                if (length(cross(sub(tri[0], tri[1]), sub(tri[2], tri[1]))) < 0.00001f) continue;
                if (!supporting(plane_from_points(tri[0], tri[1], tri[2]), topo.vertices)) { good = false; break; }
                triangles.push_back({static_cast<int>(faceIndex), std::move(tri)});
            }
            if (good && !triangles.empty())
            {
                polygons.insert(polygons.end(), std::make_move_iterator(triangles.begin()), std::make_move_iterator(triangles.end()));
                found = true;
            }
        }
        if (!found) { error = "No convex triangulation exists for a moved face; reduce the move or split the brush first."; return false; }
    }
    if (polygons.size() < 4 || polygons.size() > max_faces)
    { error = "The resulting brush must contain 4..512 faces."; return false; }

    // Build and validate on a detached solid first: failures leave the original geometry untouched.
    auto candidate = std::make_unique<CMapSolid>();
    std::set<int> usedFaces;
    std::vector<Vector> winding;
    for (const auto &polygon : polygons)
    {
        MapFace f;
        f.CopyFrom(solid::face(s, polygon.source), 0, false);
        create_face(f, polygon.points, winding);
        if (!f.IsTextureAxisValid()) init_texture_axes(&f, INIT_TEXTURE_AXES | INIT_TEXTURE_FORCE);
        if (!usedFaces.insert(polygon.source).second) set_face_id(&f, 0);
        candidate->AddFace(&f);
    }
    // These exact windings already passed the supporting-plane/convexity checks.
    // Re-clipping huge seed planes here would perturb shared moved vertices.
    candidate->SetValid(true);
    if (!closed_surface(candidate.get(), error) || !geometry_valid(candidate.get(), error)) return false;

    // Preserve object identity, parent, visgroups, dependents and existing texture data. Only replace faces.
    s->SetFaceCount(solid::face_count(candidate.get()));
    const auto color = s->GetRenderColor();
    for (int i = 0; i < solid::face_count(candidate.get()); ++i)
    {
        auto *dst = solid::face(s, i), *src = solid::face(candidate.get(), i);
        dst->CopyFrom(src, COPY_FACE_POINTS, false);
        dst->SetParent(s);
        if (face_id(dst) == 0 && d) set_face_id(dst, next_face_id(d));
        dst->SetRenderColor(color);
    }
    s->SetValid(true);
    obj::calc_bounds(s);
    // Changed makes side-list/overlay dependents reacquire face pointers by id;
    // Rebuild alone assumes the old face objects are still at the same indices.
    if (d) obj::post_update(s, Notify_Changed);
    if (d && obj::parent(s)) doc::update_object(d, s);
    return true;
}
} // namespace hm::brush
