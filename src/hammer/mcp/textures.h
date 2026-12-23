#pragma once
// Texture / material layer: CTextureSystem (g_Textures), IEditorTexture, the texture bar's current
// texture, and CMapFace texture mapping (axes, shift, scale, rotation, justification, alignment).
//
// Everything runs on Hammer's UI thread. IEditorTexture pointers are stable for the lifetime of the
// game configuration (the texture system never frees them while a config is active).
#include <cstdint>
#include <string>
#include <vector>

#include "mcp/core.h"

namespace hm::tex
{
using EditorTexture = ::IEditorTexture;

// --- texture system ----------------------------------------------------------------------------
// Every texture of the active game configuration ("All Textures" group), in Hammer's order.
std::vector<EditorTexture *> all();
// CTextureSystem::FindActiveTexture without placeholder creation; nullptr when unknown.
EditorTexture *find(const std::string &name);
// find() or throw ToolError("unknown material ...").
EditorTexture *require(const std::string &name);
// All keywords Hammer has registered so far (from materials whose header was loaded).
std::vector<std::string> keywords_all();

std::string name(EditorTexture *t);     // short name, e.g. "dev/dev_measuregeneric01b"
int width(EditorTexture *t);            // loads the material header on first use
int height(EditorTexture *t);
std::string keywords(EditorTexture *t); // "%keywords" of the VMT, comma separated
bool is_dummy(EditorTexture *t);        // placeholder for a material missing on disk
// RGB8 preview image (rows top-down, tightly packed); empty when the material has no image.
std::vector<uint8_t> image_rgb(EditorTexture *t, int &w, int &h);

// --- current texture (texture bar / Edit > Apply Current Texture) ------------------------------
std::string current();
// Selects t in the texture bar (MRU + picture) and makes it the default texture for new brushes.
void set_current(EditorTexture *t);

// --- face texture mapping ----------------------------------------------------------------------
// CMapFace::texture (TEXTURE in MapFace.h), serialized as the VMF "side" keys.
using Texture = ::TEXTURE;
using Alignment = ::TextureAlignment_t;
using Justify = ::TextureJustification_t;
using Extents = ::Extents_t;

Texture &texture(MapFace *f);
EditorTexture *face_texture(MapFace *f);

// CMapFace::SetTexture(name, rescale): keeps the apparent mapping when rescale and the sizes differ.
void set_face_texture(MapFace *f, const std::string &name, bool rescale);
int alignment(MapFace *f); // Alignment bit mask (0 = neither)
// Re-initializes the axes for the given alignment (face edit sheet "Align World/Face" buttons).
void align(MapFace *f, Alignment a);
void face_extents(MapFace *f, Extents out);
// Grows ext (which must have been produced by face_extents) by f's extents - "treat as one face".
void merge_extents(Extents ext, MapFace *f);
void justify(MapFace *f, Justify j, const Extents ext);
void rotate_axes(MapFace *f, float degrees); // rotates the axes around the texture normal
void calc_coords(MapFace *f);                // CMapFace::CalcTextureCoords after editing Texture
// Re-sorts the parent solid into the automatic visgroups (nodraw, ...) after a material change.
void update_auto_visgroups(MapDoc *d, MapClass *solid);
} // namespace hm::tex
