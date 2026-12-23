#include "mcp/prelude.h"

#include <format>

#include "hammer.h"
#include "mainfrm.h"
#include "texturesystem.h"
#include "mcp/textures.h"
#include "mcp/tools.h"

namespace hm::tex
{
std::vector<EditorTexture *> all()
{
	auto *group = g_Textures.GetAllTextureGroup();
	if (!group)
		return {};
	std::vector<EditorTexture *> out;
	const int count = group->GetCount();
	out.reserve(count);
	for (int i = 0; i < count; ++i)
		out.push_back(group->GetTexture(i));
	return out;
}

EditorTexture *find(const std::string &name)
{
	return g_Textures.FindActiveTexture(name.c_str(), nullptr, FALSE);
}

EditorTexture *require(const std::string &name)
{
	EditorTexture *t = find(name);
	if (!t)
		throw mcp::ToolError(std::format("unknown material '{}' (use texture_search to find materials)", name));
	return t;
}

std::vector<std::string> keywords_all()
{
	std::vector<std::string> out;
	const int n = g_Textures.GetNumKeywords();
	out.reserve(n);
	for (int i = 0; i < n; ++i)
		out.emplace_back(g_Textures.GetKeyword(i));
	return out;
}

std::string name(EditorTexture *t) { return t->GetName(); }
int width(EditorTexture *t) { return t->GetWidth(); }
int height(EditorTexture *t) { return t->GetHeight(); }

std::string keywords(EditorTexture *t)
{
	std::string out(t->GetKeywords(nullptr), '\0');
	if (!out.empty())
	{
		t->GetKeywords(out.data());
		out.resize(std::char_traits<char>::length(out.c_str()));
	}
	return out;
}

bool is_dummy(EditorTexture *t) { return t->IsDummy(); }

std::vector<uint8_t> image_rgb(EditorTexture *t, int &w, int &h)
{
	w = t->GetPreviewImageWidth();
	h = t->GetPreviewImageHeight();
	if (w <= 0 || h <= 0)
		return {};
	std::vector<uint8_t> rgb(static_cast<size_t>(w) * h * 3);
	if (t->GetImageDataRGB(rgb.data()) == 0)
		return {};
	return rgb;
}

std::string current() { return GetDefaultTextureName(); }

void set_current(EditorTexture *t)
{
	if (auto *frame = GetMainWnd(); frame && frame->m_TextureBar.SelectTexture(t))
		return;
	char name[MAX_PATH];
	t->GetShortName(name);
	SetDefaultTextureName(name);
}

Texture &texture(MapFace *f) { return f->texture; }
EditorTexture *face_texture(MapFace *f) { return f->GetTexture(); }

void set_face_texture(MapFace *f, const std::string &name, bool rescale) { f->SetTexture(name.c_str(), rescale); }
int alignment(MapFace *f) { return f->GetTextureAlignment(); }
void align(MapFace *f, Alignment a) { f->InitializeTextureAxes(a, INIT_TEXTURE_AXES | INIT_TEXTURE_FORCE); }
void face_extents(MapFace *f, Extents out) { f->GetFaceExtents(out); }

void merge_extents(Extents ext, MapFace *f)
{
	// CFaceEditMaterialPage::GetAllFaceExtents: keep the extreme point per dimension across faces.
	Extents e;
	face_extents(f, e);
	if (e[0].x < ext[0].x) ext[0] = e[0];
	if (e[1].x > ext[1].x) ext[1] = e[1];
	if (e[2].y < ext[2].y) ext[2] = e[2];
	if (e[3].y > ext[3].y) ext[3] = e[3];
	if (e[4].z < ext[4].z) ext[4] = e[4];
	if (e[5].z > ext[5].z) ext[5] = e[5];
}

void justify(MapFace *f, Justify j, const Extents ext) { f->JustifyTextureUsingExtents(j, ext); }
void rotate_axes(MapFace *f, float degrees) { f->RotateTextureAxes(degrees); }
void calc_coords(MapFace *f) { f->CalcTextureCoords(); }

void update_auto_visgroups(MapDoc *d, MapClass *solid)
{
	d->RemoveFromAutoVisGroups(solid);
	d->AddToAutoVisGroup(solid);
}
} // namespace hm::tex
