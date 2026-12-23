#pragma once
// Hammer map views: enumeration, 3D camera, 2D center/zoom, render modes and off-screen capture.
// Everything here runs on Hammer's UI thread. View pointers are only valid during one tool call.
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "mapview.h"
#include "mcp/core.h"

namespace hm::view
{
enum class Kind
{
	View3D,
	Top,     // 2D X/Y
	Front,   // 2D Y/Z
	Side,    // 2D X/Z
	Logical,
	Other
};
const char *kind_name(Kind k); // "3d", "top", "front", "side", "logical", "other"

using RenderMode = ::DrawType_t;
const char *render_mode_name(RenderMode m);
// Parses the supported capture modes: "wireframe", "flat", "textured", "textured_shaded",
// "lightmap_grid", "smoothing_groups", "lighting_preview"; throws ToolError listing valid names.
RenderMode parse_render_mode(const std::string &name);

struct View
{
	CView *cview = nullptr;
	Kind kind = Kind::Other;
	int index = 0; // position in the document's view list
	CMapView *mapview() const;
};

std::vector<View> list(MapDoc *d); // CDocument view list order
// "3d" | "top" | "front" | "side" | "logical" | "<index>"; throws ToolError listing the available views.
View require(MapDoc *d, const std::string &spec);
void *hwnd(const View &v);
void client_size(const View &v, int &w, int &h);
void update(const View &v); // CMapView::UpdateView(MAPVIEW_UPDATE_OBJECTS): redraw on the next frame

// ---- 3D camera -------------------------------------------------------------
struct Camera
{
	Vec3 pos;
	float yaw, pitch, roll; // Hammer convention (see above), degrees
	float fov;              // horizontal, degrees
	float near_clip, far_clip;
};
Camera camera_get(const View &v);          // 3D views only
void camera_set(const View &v, const Camera &c);
void camera_look_at(const View &v, Vec3 target); // CCamera::SetViewTarget from the current position
Vec3 camera_forward(const View &v);
RenderMode render_mode(const View &v);
void set_render_mode(const View &v, RenderMode m);
// Hammer camera angles <-> Source QAngle (pitch down+, yaw CCW from +X) / forward vectors.
Vec3 forward_from_qangles(float pitch, float yaw);
void qangles_from_forward(Vec3 fwd, float &pitch, float &yaw);
float hammer_yaw_from_qyaw(float qyaw); // 90 - yaw
float qyaw_from_hammer_yaw(float hyaw);

// ---- 2D views ---------------------------------------------------------------
struct View2D
{
	int ax_horz, ax_vert, ax_third; // 0 = X, 1 = Y, 2 = Z
	Vec3 center;                    // world point at the view center (third axis is Hammer's fixed depth)
	float zoom;                     // pixels per world unit
	float min_zoom;
	int client_w, client_h;
};
View2D view2d_get(const View &v); // 2D / logical views only
void view2d_set(const View &v, Vec3 center, float zoom); // zoom clamped to [min_zoom, 256]

// Centers every 2D, 3D and logical view on `p` exactly like View > Center Views on Selection.
void center_all_views(MapDoc *d, Vec3 p);
Vec3 best_visible_point(MapDoc *d); // CMapDoc::GetBestVisiblePoint (selection center / tool bounds)

// ---- capture ----------------------------------------------------------------
struct Image
{
	int width = 0, height = 0;
	std::vector<uint8_t> rgb; // top-down, 3 bytes per pixel
};
struct CaptureOptions
{
	float model_distance = 100000;
	bool hide_tools = false;
	bool hide_helpers = false;
	bool hide_entities = false;
};
// The renderer creates pipelines and loads texture mips in the background. Repeats the drawing until both
// have arrived, then calls it once more with last = true for the picture to read back.
void draw_settled(const std::function<void(bool last)> &draw);
// Renders exactly width x height into an offscreen target, independent of window size or visibility.
Image capture(const View &v, int width, int height, const CaptureOptions &options = {});
void max_capture_size(int &w, int &h); // GPU render target dimensions
} // namespace hm::view
