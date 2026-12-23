#pragma once
// Displacements are owned by Hammer's handle manager and tracked per world.
//
// CMapDisp objects live by value in a CUtlLinkedList inside CEditDispMgr: creating a displacement
// (including CHistory::Keep of a solid with displacements, which copies them) can reallocate the list.
// Never hold a MapDisp* across such calls - keep the handle (or the face) and fetch again.
#include <utility>
#include <vector>

#include "dispmanager.h"
#include "mcp/core.h"

class CMapDisp;
struct CoreDispVert_t;

namespace hm::disp
{
using MapDisp = ::CMapDisp;
using Handle = EditDispHandle_t;
constexpr Handle kInvalidHandle = EDITDISPHANDLE_INVALID;

Handle handle(MapFace *f);         // kInvalidHandle when the face has no displacement
MapDisp *get(Handle h);            // EditDispMgr()->GetDisp; nullptr for invalid handles
MapDisp *of(MapFace *f);           // nullptr when the face has no displacement
MapDisp *require(MapFace *f);      // or throw ToolError naming the face
MapFace *face(MapDisp *d);         // parent face

int power(MapDisp *d);
int width(MapDisp *d);             // (1 << power) + 1
int vert_count(MapDisp *d);        // width * width
float elevation(MapDisp *d);
int flags(MapDisp *d);
void set_flags(MapDisp *d, int flags);
Vec3 start_position(MapDisp *d);   // VMF "startposition"
void bounds(MapDisp *d, Vec3 &mins, Vec3 &maxs);
// Edge neighbours W, N, E, S (kInvalidHandle when none); filled by Hammer when displacements share an edge.
void edge_neighbors(MapDisp *d, Handle out[4]);
// Vertex array in row order: index = row * width + col; row 0 starts at the start position.
CoreDispVert_t *verts(MapDisp *d);

// All displacement faces in the document (world and entity solids), in world traversal order.
std::vector<MapFace *> all_faces(MapDoc *d);

// --- Editing ---------------------------------------------------------------------------------
// Callers record undo first (hm::Undo::keep on each owning solid) and fetch MapDisp* afterwards.

// Validate the entire batch before opening undo or creating anything; throws unless the face is an undisplaced quad.
void validate_create(MapFace *f);
// Face edit sheet "Create": call validate_create() first; `power` is 2..4.
MapDisp *create(MapDoc *doc, MapFace *f, int power, float elevation);
// Face edit sheet "Destroy": removes the displacement from the world and the face.
void destroy(MapDoc *doc, MapFace *f);
// CMapDisp::Resample to a new power (2..4), keeping the shape.
void resample(MapDisp *d, int power);
void set_elevation(MapDisp *d, float elevation); // then update()
// Apply Hammer's Perlin noise along the field vectors or subdivision normals.
void noise(MapDisp *d, float min, float max);
// CMapDisp::Create: rebuild positions, normals, bounds, neighbours and walkable data after editing verts().
void update(MapDisp *d);
// Moves vertices to world positions through Hammer's paint canvas (field vector/distance recomputed from
// flat position, elevation and subdivision offset exactly like the displacement paint tool).
void paint_positions(MapDisp *d, const std::vector<std::pair<int, Vec3>> &positions);
void paint_alphas(MapDisp *d, const std::vector<std::pair<int, float>> &alphas);
// IWorldEditDispMgr::CatmullClarkSubdivide over the given faces (records its own "Subdivision" undo step).
void subdivide(const std::vector<MapFace *> &faces);
// FaceListSewEdges over the given faces (displacement and plain faces): makes shared edges/corners match.
// Leaves the faces in the face-edit sheet's face list.
void sew(MapDoc *doc, const std::vector<MapFace *> &faces);
// CMapSolid::PostUpdate(Notify_Changed) + auto-visgroup refresh for the face's solid.
void post_update(MapDoc *doc, MapFace *f);
} // namespace hm::disp
