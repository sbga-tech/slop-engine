#pragma once
// Brush (CMapSolid) creation and CSG built on Hammer's own solid/face code.
//
// Everything runs on Hammer's UI thread. Solids returned by the create_* functions are not in a
// world yet: add them with doc::add_object + Undo::keep_new, or free them with destroy().
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "mcp/core.h"

namespace hm::brush
{
// Hammer plane: the solid lies on the back side (normal . p - dist <= 0); normals point outward.
struct Plane
{
	Vec3 normal;
	float dist;
};
// GetNormalFromPoints convention (hammer_mathlib.cpp): normal = normalize((a - b) x (c - b)), dist = a . normal.
// Same point order as a VMF "plane" key.
Plane plane_from_points(const Vec3 &a, const Vec3 &b, const Vec3 &c);
float plane_distance(const Plane &p, const Vec3 &v);

// Shared outward-normal direction filters for brush/texture tools.
struct FaceFilter
{
	Vec3 normal{0, 0, 1};
	float min_dot = 0.9f;
	bool sides = false;
	bool matches(Vec3 outward) const;
};
FaceFilter face_filter(const std::string &direction); // top/bottom/sides and signed x/y/z

// Explicit texture axes for a face (VMF side semantics).
struct FaceUV
{
	std::array<float, 4> uaxis{1, 0, 0, 0}; // xyz + shift
	std::array<float, 4> vaxis{0, -1, 0, 0};
	std::array<float, 2> scale{0.25f, 0.25f};
	float rotation = 0;
	int lightmap_scale = 0; // 0 = keep Hammer's default
};

// One input face for create_from_planes / create_from_windings.
struct FaceSpec
{
	std::vector<Vec3> points;      // winding (>= 3 points) or exactly the 3 VMF plane points when `plane` is unset
	std::optional<Plane> plane;    // normal + dist form
	std::string material;          // empty = solid default
	std::optional<FaceUV> uv;      // unset = Hammer's InitializeTextureAxes
};

// Detached solid ownership.
MapSolid *new_solid();
void destroy(MapClass *o);
MapSolid *copy_solid(MapSolid *s); // CMapSolid::CopyFrom clone (parent nullptr)

std::string default_material();   // GetDefaultTextureName()
int texture_alignment();          // COptions::GetTextureAlignment()
void set_material(MapSolid *s, const std::string &material, int faceIndex = -1); // CMapSolid::SetTexture
void set_face_material(MapFace *f, const std::string &material);               // CMapFace::SetTexture(name)
void apply_uv(MapFace *f, const FaceUV &uv);                                   // writes TEXTURE axes, recalcs coords
void init_texture_axes(MapFace *f, uint32_t flags = INIT_TEXTURE_ALL | INIT_TEXTURE_FORCE);
int face_id(MapFace *f);
void set_face_id(MapFace *f, int id);
int next_face_id(MapDoc *d);      // CMapWorld::FaceID_GetNext
bool valid(MapSolid *s);

// --- creation (Hammer-initialised color, texture axes initialised, bounds calculated) ---
enum class Primitive
{
	Block,
	Wedge,
	Cylinder,
	Spike,
	Sphere
};
// Hammer stock topology inside [mins,maxs]; sphere latitude rings retain float precision
// so their quads stay planar instead of inheriting StockSphere's integer rounding.
// `sides` is the side count (cylinder/spike) or subdivisions (sphere).
MapSolid *create_primitive(Primitive type, const Vec3 &mins, const Vec3 &maxs, int sides, const std::string &material);
// Exact box windings, retaining fractional coordinates.
MapSolid *create_box(const Vec3 &mins, const Vec3 &maxs, const std::string &material);
// Vertical convex prism from counter-clockwise XY base corners at a common Z.
MapSolid *create_prism(const std::vector<Vec3> &base, float height, const std::string &material, std::string &error);
// CreateArch / CreateTorus; returns the CMapGroup holding the segments (material applied to every solid).
MapClass *create_arch(const Vec3 &mins, const Vec3 &maxs, float startAngle, int sides, float arc, int wallWidth, int addHeight,
                      const std::string &material);
MapClass *create_torus(const Vec3 &mins, const Vec3 &maxs, float startAngle, int sides, float arc, int wallWidth,
                       float crossSectionRadius, float rotationStartAngle, int rotationSides, float rotationArc, int addHeight,
                       const std::string &material);
// Solid from half-spaces (CMapSolid::CreateFromPlanes). Every spec needs `plane` or 3 `points`.
// On failure returns nullptr with a message in `error`; `unused` receives indices of planes that did not contribute a face.
MapSolid *create_from_planes(const std::vector<FaceSpec> &faces, const std::string &material, std::string &error,
                             std::vector<int> *unused = nullptr);
// Solid from explicit face polygons (each spec needs >= 3 coplanar `points` in Hammer winding order).
MapSolid *create_from_windings(const std::vector<FaceSpec> &faces, const std::string &material, std::string &error);
// Outward planes of the convex hull of a point set (brute force; fine up to a few hundred points).
std::vector<Plane> convex_hull_planes(const std::vector<Vec3> &points, std::string &error);

// --- queries ---
struct Topology
{
	std::vector<Vec3> vertices;                 // unique vertices (merged within 0.01)
	std::vector<std::array<int, 2>> edges;      // vertex index pairs, a < b
	std::vector<std::vector<int>> faces;        // per face: vertex indices in winding order
};
Topology topology(MapSolid *s);
void bounds(MapSolid *s, Vec3 &mins, Vec3 &maxs); // from the face points
double volume(MapSolid *s);                        // signed volume from outward planes (positive for valid solids)
std::vector<MapSolid *> solids_in(MapClass *o);    // o itself if a solid, plus every solid descendant
std::vector<MapSolid *> world_solids(MapDoc *d);

// --- CSG (Hammer's own code) ---
// CMapSolid::Subtract: pieces of `from` outside `with` (solid, or group/entity containing solids) are appended to
// `outside` as new temporary solids. Returns false when the objects did not intersect (outside stays empty).
bool subtract(MapSolid *from, MapClass *with, std::vector<MapSolid *> &outside);
// CMapSolid::Split. Returns 2 when split, 1 when the solid was entirely on the requested side (a rebuilt copy is
// returned on that side), -1 when it was entirely on a side that was not requested.
int split(MapSolid *s, const Plane &plane, MapSolid **front, MapSolid **back);

// --- transforms (CMapClass::DoTransform + PostUpdate(Notify_Transform), texture lock honoured) ---
void trans_move(MapClass *o, const Vec3 &delta);
void trans_scale(MapClass *o, const Vec3 &pivot, const Vec3 &scale);
void trans_rotate(MapClass *o, const Vec3 &pivot, float pitch, float yaw, float roll); // Hammer TransRotate (degrees)

// --- vertex editing ---
struct VertexMove
{
	int index; // into Topology::vertices
	Vec3 to;
};
// Rebuilds `s` from its vertices with the given moves applied (Topology from topology(s)). Non-planar faces are
// split into triangles (each piece keeps the face's texture), the convexity of the result is verified before
// anything is touched. Faces with displacements are refused. Call Undo::keep(s) before.
// Returns false and sets `error` when the result would not be a valid convex solid.
// A null document supports detached preflight without world/face-id updates.
bool move_vertices(MapDoc *d, MapSolid *s, const std::vector<VertexMove> &moves, bool allowMerge, std::string &error);
} // namespace hm::brush
