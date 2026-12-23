#include "mcp/prelude.h"

#include <format>

#include "dispsew.h"
#include "mapdisp.h"
#include "mcp/displacements.h"
#include "mcp/tools.h"

namespace hm::disp
{
namespace
{
IWorldEditDispMgr *world_mgr(MapDoc *doc)
{
	MapWorld *world = doc ? hm::doc::world(doc) : nullptr;
	auto *mgr = world ? world->GetWorldEditDispManager() : nullptr;
	if (!mgr)
		throw mcp::ToolError("No active map document (world displacement manager missing)");
	return mgr;
}

template <class T, class ToVector>
void paint(MapDisp *d, int channel, const std::vector<std::pair<int, T>> &entries, ToVector to_vector)
{
	if (entries.empty())
		return;
	const int n = vert_count(d);
	d->Paint_Init(channel);
	for (const auto &[i, v] : entries)
	{
		if (i < 0 || i >= n)
			throw mcp::ToolError(std::format("vertex index {} out of range (displacement has {} vertices)", i, n));
		d->Paint_SetValue(i, to_vector(v));
	}
	d->Paint_Update(false);
}
} // namespace

Handle handle(MapFace *f) { return f->GetDisp(); }

MapDisp *get(Handle h)
{
	if (h == kInvalidHandle)
		return nullptr;
	return EditDispMgr()->GetDisp(h);
}

MapDisp *of(MapFace *f) { return get(handle(f)); }

MapDisp *require(MapFace *f)
{
	MapDisp *d = of(f);
	if (!d)
		throw mcp::ToolError(std::format("face {} (solid {}) has no displacement", hm::face::id(f), obj::id(hm::face::owner(f))));
	return d;
}

MapFace *face(MapDisp *d) { return static_cast<MapFace *>(d->GetParent()); }

int power(MapDisp *d) { return d->GetPower(); }
int width(MapDisp *d) { return d->GetWidth(); }
int vert_count(MapDisp *d) { return d->GetSize(); }
float elevation(MapDisp *d) { return d->GetElevation(); }
int flags(MapDisp *d) { return d->GetFlags(); }
void set_flags(MapDisp *d, int f) { d->SetFlags(f); }
Vec3 start_position(MapDisp *d)
{
	Vector start;
	d->GetSurfPoint(0, start);
	return vec3(start);
}

void bounds(MapDisp *d, Vec3 &mins, Vec3 &maxs)
{
	Vector lo, hi;
	d->GetBoundingBox(lo, hi);
	mins = vec3(lo);
	maxs = vec3(hi);
}

void edge_neighbors(MapDisp *d, Handle out[4])
{
	for (int i = 0; i < 4; ++i)
		out[i] = d->GetEdgeNeighbor(i);
}

CoreDispVert_t *verts(MapDisp *d) { return d->GetCoreDispInfo()->GetDispVertList(); }

std::vector<MapFace *> all_faces(MapDoc *doc)
{
	std::vector<MapFace *> out;
	obj::for_each_descendant(doc::world(doc), [&](MapClass *o) {
		if (MapSolid *s = solid::cast(o))
		{
			int n = solid::face_count(s);
			for (int i = 0; i < n; ++i)
			{
				MapFace *f = solid::face(s, i);
				if (handle(f) != kInvalidHandle)
					out.push_back(f);
			}
		}
		return true;
	});
	return out;
}

void validate_create(MapFace *f)
{
	int points = f->GetPointCount();
	if (points != 4)
		throw mcp::ToolError(std::format("face {} has {} vertices; displacements need 4-sided faces", hm::face::id(f), points));
	if (handle(f) != kInvalidHandle)
		throw mcp::ToolError(std::format("face {} already has a displacement", hm::face::id(f)));
}

MapDisp *create(MapDoc *doc, MapFace *f, int power, float elevation)
{
	auto *mgr = world_mgr(doc);
	Handle h = EditDispMgr()->Create();
	MapDisp *d = get(h);
	if (!d)
		throw mcp::ToolError(std::format("could not create displacement on face {}", hm::face::id(f)));
	f->SetDisp(h);
	d->SetParent(f);
	d->InitDispSurfaceData(f, true);
	d->InitData(power);
	d->SetElevation(elevation);
	mgr->AddToWorld(h); // Builds the initialized surface and finds its neighbors.
	post_update(doc, f);
	return get(h);
}

void destroy(MapDoc *doc, MapFace *f)
{
	Handle h = handle(f);
	if (h == kInvalidHandle)
		throw mcp::ToolError(std::format("face {} has no displacement", hm::face::id(f)));
	world_mgr(doc)->RemoveFromWorld(h);
	f->SetDisp(kInvalidHandle);
	post_update(doc, f);
}

void resample(MapDisp *d, int power) { d->Resample(power); }

void set_elevation(MapDisp *d, float elevation) { d->SetElevation(elevation); }

void noise(MapDisp *d, float min, float max) { d->ApplyNoise(min, max, 1.0f); }

void update(MapDisp *d) { d->Create(); }

void paint_positions(MapDisp *d, const std::vector<std::pair<int, Vec3>> &positions)
{
	paint(d, DISPPAINT_CHANNEL_POSITION, positions, [](const Vec3 &p) -> Vector { return p; });
}

void paint_alphas(MapDisp *d, const std::vector<std::pair<int, float>> &alphas)
{
	paint(d, DISPPAINT_CHANNEL_ALPHA, alphas, [](float a) { return Vector(a, 0, 0); });
}

void subdivide(const std::vector<MapFace *> &faces)
{
	auto *wm = world_mgr(doc::active());
	wm->SelectClear();
	for (MapFace *f : faces)
	{
		Handle h = handle(f);
		if (h == kInvalidHandle)
			continue;
		wm->AddToSelect(h);
		get(h)->ResetTexelHitIndex();
	}
	wm->CatmullClarkSubdivide();
}

void sew(MapDoc *doc, const std::vector<MapFace *> &faces)
{
	sel::set_faces(doc, faces);
	FaceListSewEdges();
	for (MapFace *f : faces)
		if (handle(f) != kInvalidHandle)
			hm::face::owner(f)->PostUpdate(Notify_Rebuild);
}

void post_update(MapDoc *doc, MapFace *f)
{
	auto *solid = hm::face::owner(f);
	solid->PostUpdate(Notify_Changed);
	doc->RemoveFromAutoVisGroups(solid);
	doc->AddToAutoVisGroup(solid);
}
} // namespace hm::disp
