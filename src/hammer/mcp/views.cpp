#include "mcp/prelude.h"

#include "hammer.h"
#include "bitmap/imageformat.h"
#include "camera.h"
#include "mapview2d.h"
#include "mapview3d.h"
#include "mapviewlogical.h"
#include "mapstudiomodel.h"
#include "materialsystem/imaterialsystem.h"
#include "material.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "materialsystem/itexture.h"
#include "options.h"
#include "render3dms.h"
#include "mcp/views.h"
#include "mcp/tools.h"

namespace hm::view
{
namespace
{
constexpr double kDeg = 3.14159265358979323846 / 180.0;

CMapView3D *need_3d(const View &v)
{
	if (auto *view = DYNAMIC_DOWNCAST(CMapView3D, v.cview))
		return view;
	throw mcp::ToolError(std::format("view {} ({}) is not a 3D view", v.index, kind_name(v.kind)));
}

CMapView2DBase *need_2d(const View &v)
{
	if (auto *view = DYNAMIC_DOWNCAST(CMapView2DBase, v.cview))
		return view;
	throw mcp::ToolError(std::format("view {} ({}) is not a 2D view", v.index, kind_name(v.kind)));
}

struct CaptureDistances
{
	int model = Options.view3d.nModelDistance;
	int detail = Options.view3d.nDetailDistance;
	bool fade = Options.view3d.bPreviewModelFade;
	float render = CMapStudioModel::GetRenderDistance();
	explicit CaptureDistances(float distance)
	{
		Options.view3d.nModelDistance = Options.view3d.nDetailDistance = static_cast<int>(distance);
		Options.view3d.bPreviewModelFade = false;
		CMapStudioModel::SetRenderDistance(distance);
	}
	~CaptureDistances()
	{
		Options.view3d.nModelDistance = model;
		Options.view3d.nDetailDistance = detail;
		Options.view3d.bPreviewModelFade = fade;
		CMapStudioModel::SetRenderDistance(render);
	}
};

struct CaptureTarget
{
	ITexture *texture;
	~CaptureTarget()
	{
		if (texture)
		{
			texture->DecrementReferenceCount();
			texture->DeleteIfUnreferenced();
		}
	}
};

struct CaptureFrame
{
	IMaterialSystem *system;
	bool owned;
	explicit CaptureFrame(IMaterialSystem *ms) : system(ms), owned(!ms->IsInFrame())
	{
		if (owned)
			system->BeginFrame(0.0f);
	}
	~CaptureFrame()
	{
		if (owned)
			system->EndFrame();
	}
};
} // namespace

const char *kind_name(Kind k)
{
	switch (k)
	{
	case Kind::View3D:
		return "3d";
	case Kind::Top:
		return "top";
	case Kind::Front:
		return "front";
	case Kind::Side:
		return "side";
	case Kind::Logical:
		return "logical";
	default:
		return "other";
	}
}

const char *render_mode_name(RenderMode m)
{
	switch (m)
	{
	case VIEW3D_WIREFRAME: return "wireframe";
	case VIEW3D_POLYGON: return "flat";
	case VIEW3D_TEXTURED: return "textured";
	case VIEW3D_TEXTURED_SHADED: return "textured_shaded";
	case VIEW3D_LIGHTMAP_GRID: return "lightmap_grid";
	case VIEW3D_SMOOTHING_GROUP: return "smoothing_groups";
	case VIEW3D_LIGHTING_PREVIEW: return "lighting_preview";
	default: return "unknown";
	}
}

RenderMode parse_render_mode(const std::string &name)
{
	static constexpr RenderMode modes[] = {VIEW3D_WIREFRAME, VIEW3D_POLYGON, VIEW3D_TEXTURED, VIEW3D_TEXTURED_SHADED,
	                                       VIEW3D_LIGHTMAP_GRID, VIEW3D_SMOOTHING_GROUP, VIEW3D_LIGHTING_PREVIEW};
	std::string valid;
	for (RenderMode mode : modes)
	{
		if (name == render_mode_name(mode))
			return mode;
		valid += valid.empty() ? "" : ", ";
		valid += render_mode_name(mode);
	}
	throw mcp::ToolError(std::format("unknown render mode '{}'; use one of: {}", name, valid));
}

CMapView *View::mapview() const { return dynamic_cast<CMapView *>(cview); }

std::vector<View> list(MapDoc *d)
{
	std::vector<View> out;
	for (POSITION pos = d->GetFirstViewPosition(); pos; )
	{
		View v;
		v.cview = d->GetNextView(pos);
		v.index = static_cast<int>(out.size());
		if (DYNAMIC_DOWNCAST(CMapView3D, v.cview))
			v.kind = Kind::View3D;
		else if (DYNAMIC_DOWNCAST(CMapViewLogical, v.cview))
			v.kind = Kind::Logical;
		else if (auto *ortho = DYNAMIC_DOWNCAST(CMapView2D, v.cview))
		{
			switch (ortho->axThird)
			{
			case 2: v.kind = Kind::Top; break;
			case 0: v.kind = Kind::Front; break;
			case 1: v.kind = Kind::Side; break;
			}
		}
		out.push_back(v);
	}
	return out;
}

View require(MapDoc *d, const std::string &spec)
{
	auto views = list(d);
	if (!spec.empty() && std::all_of(spec.begin(), spec.end(), [](unsigned char c) { return std::isdigit(c); }))
	{
		int idx = std::stoi(spec);
		if (idx >= 0 && idx < (int)views.size())
			return views[idx];
	}
	else
	{
		for (auto &v : views)
			if (spec == kind_name(v.kind))
				return v;
	}
	std::string avail;
	for (auto &v : views)
		avail += std::format("{}{} ({})", avail.empty() ? "" : ", ", v.index, kind_name(v.kind));
	throw mcp::ToolError(std::format("no view '{}'; available views: {}", spec, avail.empty() ? "none" : avail));
}

void *hwnd(const View &v) { return v.cview ? v.cview->GetSafeHwnd() : nullptr; }

void client_size(const View &v, int &w, int &h)
{
	RECT r{};
	GetClientRect(static_cast<HWND>(hwnd(v)), &r);
	w = r.right - r.left;
	h = r.bottom - r.top;
}

void update(const View &v)
{
	if (auto *view = v.mapview())
	{
		view->UpdateView(MAPVIEW_UPDATE_OBJECTS);
		APP()->SetForceRenderNextFrame();
	}
}

Camera camera_get(const View &v)
{
	CCamera *cam = need_3d(v)->GetCamera();
	Vector pos;
	cam->GetViewPoint(pos);
	return {vec3(pos), cam->GetYaw(), cam->GetPitch(), cam->GetRoll(), cam->GetFOV(), cam->GetNearClip(), cam->GetFarClip()};
}

void camera_set(const View &v, const Camera &c)
{
	CCamera *cam = need_3d(v)->GetCamera();
	cam->SetViewPoint(c.pos);
	cam->SetYaw(c.yaw);
	cam->SetPitch(c.pitch);
	cam->SetRoll(c.roll);
	if (c.fov != cam->GetFOV() || c.near_clip != cam->GetNearClip() || c.far_clip != cam->GetFarClip())
		cam->SetPerspective(c.fov, c.near_clip, c.far_clip);
}

void camera_look_at(const View &v, Vec3 target) { need_3d(v)->GetCamera()->SetViewTarget(target); }

Vec3 camera_forward(const View &v)
{
	Vector forward;
	need_3d(v)->GetCamera()->GetViewForward(forward);
	return vec3(forward);
}

RenderMode render_mode(const View &v) { return need_3d(v)->GetDrawType(); }
void set_render_mode(const View &v, RenderMode m) { need_3d(v)->SetDrawType(m); }

Vec3 forward_from_qangles(float pitch, float yaw)
{
	double p = pitch * kDeg, y = yaw * kDeg;
	return {(float)(std::cos(p) * std::cos(y)), (float)(std::cos(p) * std::sin(y)), (float)(-std::sin(p))};
}

void qangles_from_forward(Vec3 f, float &pitch, float &yaw)
{
	float len = std::sqrt(f.x * f.x + f.y * f.y + f.z * f.z);
	if (len < 1e-6f)
	{
		pitch = yaw = 0;
		return;
	}
	f.x /= len;
	f.y /= len;
	f.z /= len;
	pitch = (float)(-std::asin(std::clamp(f.z, -1.0f, 1.0f)) / kDeg);
	yaw = (float)(std::atan2(f.y, f.x) / kDeg);
	if (yaw < 0)
		yaw += 360;
}

float hammer_yaw_from_qyaw(float qyaw)
{
	float y = std::fmod(90.0f - qyaw, 360.0f);
	return y < 0 ? y + 360 : y;
}

float qyaw_from_hammer_yaw(float hyaw)
{
	float y = std::fmod(90.0f - hyaw, 360.0f);
	return y < 0 ? y + 360 : y;
}

View2D view2d_get(const View &v)
{
	auto *view = need_2d(v);
	CCamera *cam = view->GetCamera();
	Vector center;
	cam->GetViewPoint(center);
	View2D result{view->axHorz, view->axVert, view->axThird, vec3(center), cam->GetZoom(), view->GetMinZoom()};
	cam->GetViewPort(result.client_w, result.client_h);
	return result;
}

void view2d_set(const View &v, Vec3 center, float zoom)
{
	auto *view = need_2d(v);
	CCamera *cam = view->GetCamera();
	Vector old, pos = center;
	cam->GetViewPoint(old);
	pos[view->axThird] = old[view->axThird];
	cam->SetZoom(std::clamp(zoom, view->GetMinZoom(), 256.0f));
	cam->SetViewPoint(pos);
	view->UpdateClientView();
}

void center_all_views(MapDoc *d, Vec3 p)
{
	d->CenterViewsOn(p);
	d->CenterLogicalViewsOnSelection();
	APP()->SetForceRenderNextFrame();
}

Vec3 best_visible_point(MapDoc *d)
{
	Vector p(0, 0, 0);
	d->GetBestVisiblePoint(p);
	return vec3(p);
}

void max_capture_size(int &w, int &h)
{
	auto *hw = MaterialSystemHardwareConfig();
	w = hw ? hw->MaxTextureWidth() : 0;
	h = hw ? hw->MaxTextureHeight() : 0;
}

void draw_settled(const std::function<void(bool last)> &draw)
{
	const ULONGLONG deadline = GetTickCount64() + 5000;
	do
	{
		draw(false);
		if (!CMapView::RendererIsSettling())
			break;
		Sleep(1);
	} while (GetTickCount64() < deadline);
	draw(true);
}

Image capture(const View &v, int width, int height, const CaptureOptions &options)
{
	if (!::IsWindow(static_cast<HWND>(hwnd(v))))
		throw mcp::ToolError("the view has no window");
	int maxW, maxH;
	max_capture_size(maxW, maxH);
	if (width < 16 || height < 16 || width > maxW || height > maxH)
		throw mcp::ToolError(std::format("capture size {}x{} out of range (16x16 .. {}x{}, the render target limit)", width, height, maxW, maxH));

	auto *view3d = DYNAMIC_DOWNCAST(CMapView3D, v.cview);
	auto *view2d = view3d ? nullptr : need_2d(v);
	auto *ms = MaterialSystemInterface();
	CaptureTarget target{ms->CreateNamedRenderTargetTextureEx(nullptr, width, height, RT_SIZE_NO_CHANGE,
	    IMAGE_FORMAT_RGBA16161616F, MATERIAL_RT_DEPTH_SEPARATE)};
	if (!target.texture || target.texture->IsError() || target.texture->GetActualWidth() != width || target.texture->GetActualHeight() != height)
		throw mcp::ToolError("Hammer could not allocate the requested view capture render target; request a smaller size");

	const Render3DCaptureOptions filters{options.hide_tools, options.hide_helpers, options.hide_entities};
	struct RestoreViewport
	{
		CCamera *camera = nullptr;
		int width, height;
		~RestoreViewport()
		{
			if (camera)
				camera->SetViewPort(width, height);
		}
	} viewport;
	std::optional<CaptureDistances> distances;
	if (view3d)
	{
		distances.emplace(options.model_distance);
		viewport.camera = view3d->GetCamera();
		viewport.camera->GetViewPort(viewport.width, viewport.height);
		viewport.camera->SetViewPort(width, height);
	}

	Image image{width, height, std::vector<uint8_t>(static_cast<size_t>(width) * height * 3)};
	auto draw = [&](uint8_t *pixels) {
		CaptureFrame frame(ms);
		CMatRenderContextPtr ctx(ms);
		ctx->PushRenderTargetAndViewport(target.texture, 0, 0, width, height);
		for (auto mode : {MATERIAL_PROJECTION, MATERIAL_VIEW, MATERIAL_MODEL})
		{
			ctx->MatrixMode(mode);
			ctx->PushMatrix();
		}
		struct RestoreTarget
		{
			IMatRenderContext *ctx;
			~RestoreTarget()
			{
				for (auto mode : {MATERIAL_PROJECTION, MATERIAL_VIEW, MATERIAL_MODEL})
				{
					ctx->MatrixMode(mode);
					ctx->PopMatrix();
				}
				ctx->PopRenderTargetAndViewport();
			}
		} restore{ctx};
		if (!(view3d ? view3d->RenderForCapture(filters) : view2d->RenderForCapture(width, height)))
			throw mcp::ToolError(std::format("view {} ({}) did not render a frame; is the map document fully initialised?", v.index, kind_name(v.kind)));
		if (pixels)
			ctx->ReadPixels(0, 0, width, height, pixels, IMAGE_FORMAT_RGB888);
	};
	draw_settled([&](bool last) { draw(last ? image.rgb.data() : nullptr); });
	return image;
}
} // namespace hm::view
