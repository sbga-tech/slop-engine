#include "mcp/prelude.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <format>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <string_view>
#include <unordered_map>
#include <unordered_set>


#include "chunkfile.h"
#include "saveinfo.h"

#include "mcp/core.h"
#include "mcp/tools.h"

namespace hm::vmf
{
namespace
{
class TempFile
{
public:
	TempFile()
	{
		char directory[MAX_PATH + 1];
		DWORD length = GetTempPathA(sizeof(directory), directory);
		if (!length || length >= sizeof(directory) || !GetTempFileNameA(directory, "hmc", 0, m_path))
			throw mcp::ToolError(std::format("Cannot create a temporary VMF file (Windows error {}).", GetLastError()));
	}
	~TempFile() { DeleteFileA(m_path); }
	TempFile(const TempFile &) = delete;
	TempFile &operator=(const TempFile &) = delete;
	const char *path() const { return m_path; }

	void write(const std::string &text)
	{
		std::ofstream stream(m_path, std::ios::binary | std::ios::trunc);
		stream.write(text.data(), static_cast<std::streamsize>(text.size()));
		stream.close();
		if (!stream)
			throw mcp::ToolError("Cannot write the temporary VMF file; check free disk space and temporary-directory permissions.");
	}

	std::string read() const
	{
		std::ifstream stream(m_path, std::ios::binary);
		if (!stream)
			throw mcp::ToolError("Cannot read Hammer's temporary VMF output.");
		std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
		if (stream.bad())
			throw mcp::ToolError("Failed while reading Hammer's temporary VMF output.");
		return text;
	}

private:
	char m_path[MAX_PATH + 1]{};
};

void check(const char *operation, ChunkFileResult_t result, CChunkFile &file)
{
	if (result != ChunkFile_Ok)
		throw mcp::ToolError(std::format("{}: {}", operation, file.GetErrorText(result)));
}

class HandlerScope
{
public:
	HandlerScope(CChunkFile &file, CChunkHandlerMap &handlers) : m_file(file) { file.PushHandlers(&handlers); }
	~HandlerScope() { m_file.PopHandlers(); }
	HandlerScope(const HandlerScope &) = delete;
	HandlerScope &operator=(const HandlerScope &) = delete;

private:
	CChunkFile &m_file;
};

// Constructors consume active-document IDs even while loading a separate world. A failed
// parse must not leave those counters (or the global delayed-update flag) changed.
class LoadState
{
public:
	explicit LoadState(MapDoc *d) : m_doc(d), m_object_id(d->PeekNextMapObjectID()),
		m_face_id(d->GetMapWorld()->FaceID_PeekNext()), m_loading(CMapClass::s_bLoadingVMF)
	{
		// Objects join auto visgroups when they enter the document, not while they are in the temporary world.
		d->SetLoading(true);
	}
	~LoadState()
	{
		loaded();
		CMapClass::s_bLoadingVMF = m_loading;
		if (!m_committed)
		{
			m_doc->SetNextMapObjectID(m_object_id);
			m_doc->GetMapWorld()->FaceID_SetNext(m_face_id);
		}
	}
	int next_object_id() const { return m_object_id; }
	int next_face_id() const { return m_face_id; }
	void loaded() { m_doc->SetLoading(false); }
	void commit() { m_committed = true; }

private:
	MapDoc *m_doc;
	int m_object_id;
	int m_face_id;
	bool m_loading;
	bool m_committed = false;
};

bool equal_name(std::string_view a, std::string_view b)
{
	return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](unsigned char x, unsigned char y) {
		if (x >= 'A' && x <= 'Z') x += 'a' - 'A';
		if (y >= 'A' && y <= 'Z') y += 'a' - 'A';
		return x == y;
	});
}

struct Chunk
{
	std::string_view name;
	size_t begin = 0, end = 0;
	int id = 0;
	int group_id = 0;
	std::vector<Chunk> children;
};

// Scan only VMF structure and IDs; the native loader remains responsible for object data.
// Keeping source spans avoids re-encoding materials, entity outputs, and displacement data.
class Scanner
{
public:
	explicit Scanner(std::string_view text) : m_text(text)
	{
		if (text.size() >= 3 && text.substr(0, 3) == "\xef\xbb\xbf")
			m_position = 3;
	}
	std::vector<Chunk> chunks()
	{
		std::vector<Chunk> result;
		for (Token name = next(); name.type != Type::End; name = next())
		{
			if (name.type != Type::Text)
				fail("expected a top-level chunk name", name.begin);
			Token open = next();
			if (open.type != Type::Open)
				fail("expected '{' after the chunk name", open.begin);
			result.push_back(chunk(name, 1));
		}
		return result;
	}

private:
	enum class Type { Text, Open, Close, End };
	struct Token { Type type; std::string_view text; size_t begin; };

	[[noreturn]] void fail(const char *message, size_t position) const
	{
		size_t line = 1 + std::count(m_text.begin(), m_text.begin() + position, '\n');
		throw mcp::ToolError(std::format("Malformed VMF at line {}: {}.", line, message));
	}

	Token next()
	{
		while (m_position < m_text.size())
		{
			unsigned char ch = m_text[m_position];
			if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n')
			{
				++m_position;
				continue;
			}
			if (ch == '/' && m_position + 1 < m_text.size() && m_text[m_position + 1] == '/')
			{
				while (m_position < m_text.size() && m_text[m_position] != '\n')
					++m_position;
				continue;
			}
			break;
		}
		size_t begin = m_position;
		if (begin == m_text.size())
			return {Type::End, {}, begin};
		char ch = m_text[m_position++];
		if (ch == '{') return {Type::Open, {}, begin};
		if (ch == '}') return {Type::Close, {}, begin};
		if (ch == '"')
		{
			size_t start = m_position;
			while (m_position < m_text.size() && m_text[m_position] != '"')
			{
				if (m_text[m_position] == '\0' || m_text[m_position] == '\r' || m_text[m_position] == '\n')
					fail("unterminated quoted string", begin);
				++m_position;
			}
			if (m_position == m_text.size())
				fail("unterminated quoted string", begin);
			std::string_view value = m_text.substr(start, m_position++ - start);
			return {Type::Text, value, begin};
		}
		if (ch == '\0')
			fail("embedded NUL byte", begin);
		while (m_position < m_text.size())
		{
			ch = m_text[m_position];
			if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '{' || ch == '}')
				break;
			if (ch == '\0' || ch == '"')
				fail("unexpected character in a token", m_position);
			++m_position;
		}
		return {Type::Text, m_text.substr(begin, m_position - begin), begin};
	}

	int id(const Token &value) const
	{
		int result = 0;
		auto parsed = std::from_chars(value.text.data(), value.text.data() + value.text.size(), result);
		if (parsed.ec != std::errc{} || parsed.ptr != value.text.data() + value.text.size() || result < 0 || result == std::numeric_limits<int>::max())
			fail("id must be an integer between 0 and 2147483646", value.begin);
		return result;
	}

	Chunk chunk(const Token &name, int depth)
	{
		// Native CChunkFile has an 80-entry handler stack. Leave room for its internal handlers.
		if (depth >= 80)
			fail("chunk nesting exceeds Hammer's 79-level limit", name.begin);
		Chunk result{name.text, name.begin};
		while (true)
		{
			Token key = next();
			if (key.type == Type::End)
				fail("unexpected end of file; missing '}'", key.begin);
			if (key.type == Type::Close)
			{
				result.end = m_position;
				return result;
			}
			if (key.type != Type::Text)
				fail("expected a key or chunk name", key.begin);
			Token value = next();
			if (value.type == Type::Open)
			{
				Chunk child = chunk(key, depth + 1);
				if (equal_name(child.name, "editor"))
					result.group_id = child.group_id;
				result.children.push_back(std::move(child));
			}
			else if (value.type == Type::Text)
			{
				if (equal_name(key.text, "id") && (equal_name(name.text, "world") || equal_name(name.text, "solid") ||
					equal_name(name.text, "entity") || equal_name(name.text, "group") || equal_name(name.text, "side")))
					result.id = id(value);
				else if (equal_name(key.text, "groupid") && equal_name(name.text, "editor"))
					result.group_id = id(value);
			}
			else
				fail("expected a value or '{' after the key", value.begin);
		}
	}

	std::string_view m_text;
	size_t m_position = 0;
};

struct SourceObjects
{
	size_t solids = 0, entities = 0, groups = 0;
	std::unordered_map<int, int> group_ids;

	void add(const Chunk &chunk)
	{
		bool entity_chunk = equal_name(chunk.name, "entity");
		bool object = entity_chunk || equal_name(chunk.name, "solid") || equal_name(chunk.name, "group");
		if (equal_name(chunk.name, "solid")) ++solids;
		if (entity_chunk) ++entities;
		if (equal_name(chunk.name, "group")) ++groups;
		if (object && chunk.id && chunk.group_id)
			group_ids.emplace(chunk.id, chunk.group_id);
		if (entity_chunk || equal_name(chunk.name, "world") || equal_name(chunk.name, "hidden"))
		{
			for (const Chunk &child : chunk.children)
				if (equal_name(child.name, "solid") || equal_name(child.name, "hidden") ||
					(!entity_chunk && (equal_name(child.name, "entity") || equal_name(child.name, "group"))))
					add(child);
		}
	}
};

std::string normalize(const std::string &text, SourceObjects &source)
{
	std::vector<Chunk> chunks = Scanner(text).chunks();
	std::string roots, world;
	auto append = [&text](std::string &out, const Chunk &chunk) {
		out.append(text, chunk.begin, chunk.end - chunk.begin);
		out += '\n';
	};
	for (const Chunk &chunk : chunks)
	{
		if (equal_name(chunk.name, "world") || equal_name(chunk.name, "entity"))
		{
			append(roots, chunk);
			source.add(chunk);
		}
		else if (equal_name(chunk.name, "solid") || equal_name(chunk.name, "group"))
		{
			append(world, chunk);
			source.add(chunk);
		}
		else if (equal_name(chunk.name, "hidden"))
		{
			// Full maps hide entities at the root, but object fragments can hide solids.
			std::string hidden_entities, hidden_solids;
			for (const Chunk &child : chunk.children)
			{
				if (equal_name(child.name, "entity")) append(hidden_entities, child);
				else if (equal_name(child.name, "solid")) append(hidden_solids, child);
				else if (equal_name(child.name, "group")) append(world, child);
				else throw mcp::ToolError("A top-level hidden VMF chunk must contain entity, solid, or group chunks.");
				source.add(child);
			}
			if (!hidden_entities.empty()) roots += "hidden\n{\n" + hidden_entities + "}\n";
			if (!hidden_solids.empty()) world += "hidden\n{\n" + hidden_solids + "}\n";
		}
		else if (!equal_name(chunk.name, "versioninfo") && !equal_name(chunk.name, "visgroups") &&
			!equal_name(chunk.name, "cameras") && !equal_name(chunk.name, "cordon") && !equal_name(chunk.name, "cordons") &&
			!equal_name(chunk.name, "viewsettings") && !equal_name(chunk.name, "autosave") && !equal_name(chunk.name, "quickhide"))
			throw mcp::ToolError(std::format("Unsupported top-level VMF chunk '{}'; insert world, entity, solid, or group chunks.", chunk.name));
	}
	if (!world.empty())
		roots += "world\n{\n\"id\" \"1\"\n\"classname\" \"worldspawn\"\n" + world + "}\n";
	if (source.solids + source.entities + source.groups == 0)
		throw mcp::ToolError("The VMF contains no insertable solids, entities, or groups.");
	return roots;
}

ChunkFileResult_t load_world(CChunkFile *file, void *world)
{
	return static_cast<CMapWorld *>(world)->LoadVMF(file);
}

ChunkFileResult_t load_entity(CChunkFile *file, void *world)
{
	auto entity = std::make_unique<CMapEntity>();
	ChunkFileResult_t result = entity->LoadVMF(file);
	if (result == ChunkFile_Ok)
		static_cast<CMapWorld *>(world)->AddChild(entity.release());
	return result;
}

ChunkFileResult_t load_hidden(CChunkFile *file, void *world)
{
	CChunkHandlerMap handlers;
	handlers.AddHandler("entity", load_entity, world);
	HandlerScope scope(*file, handlers);
	return file->ReadChunk();
}

std::vector<MapClass *> descendants_including(MapClass *root)
{
	std::vector<MapClass *> objects{root};
	obj::for_each_descendant(root, [&](MapClass *object) { objects.push_back(object); return true; });
	return objects;
}

void assign_groups(MapWorld *world, const SourceObjects &source)
{
	auto *root = static_cast<MapClass *>(world);
	std::vector<MapClass *> children = obj::children(root);
	std::unordered_map<int, MapClass *> groups;
	for (MapClass *child : children)
		if (obj::kind(child) == ObjKind::Group)
			groups.emplace(obj::id(child), child);
	std::unordered_map<MapClass *, MapClass *> parents;
	for (MapClass *child : children)
	{
		auto membership = source.group_ids.find(obj::id(child));
		if (membership == source.group_ids.end()) continue;
		auto group = groups.find(membership->second);
		if (group != groups.end()) parents.emplace(child, group->second);
	}
	for (auto [child, group] : parents)
	{
		MapClass *ancestor = group;
		size_t depth = 0;
		while (ancestor)
		{
			if (ancestor == child || ++depth > parents.size())
				throw mcp::ToolError("Malformed VMF: groupid relationships contain a cycle.");
			auto parent = parents.find(ancestor);
			ancestor = parent == parents.end() ? nullptr : parent->second;
		}
	}
	for (MapClass *child : children)
	{
		auto parent = parents.find(child);
		if (parent == parents.end()) continue;
		root->RemoveChild(child, false);
		parent->second->AddChild(child);
	}
}

int next_after(int id)
{
	if (id >= std::numeric_limits<int>::max() - 1)
		throw mcp::ToolError("The document has exhausted Hammer's object or face ID range.");
	return id + 1;
}

int allocate_id(int &next, std::unordered_set<int> &used)
{
	while (used.contains(next)) next = next_after(next);
	int result = next;
	next = next_after(next);
	used.insert(result);
	return result;
}
} // namespace

std::string serialize(MapDoc *d, const std::vector<MapClass *> &objects)
{
	if (!d || !doc::world(d))
		throw mcp::ToolError("No map document is open; create or open a map before exporting VMF.");
	auto live_objects = descendants_including(static_cast<MapClass *>(doc::world(d)));
	std::unordered_set<MapClass *> live(live_objects.begin(), live_objects.end());
	std::unordered_set<MapClass *> requested;
	for (MapClass *object : objects)
	{
		if (!live.contains(object))
			throw mcp::ToolError("A VMF export object is not part of the requested document; resolve its ID again.");
		requested.insert(object);
	}
	TempFile temporary;
	CChunkFile file;
	check("Opening VMF", file.Open(temporary.path(), ChunkFile_Write), file);
	CSaveInfo save_info;
	auto save = [&](auto &&self, MapClass *object) -> void {
		ObjKind kind = obj::kind(object);
		if (kind == ObjKind::World)
		{
			// The world serializer writes worldspawn keys, world solids/groups, and then
			// entity chunks (including their solids). Do not serialize its children twice.
			check("Exporting VMF", static_cast<CMapWorld *>(object)->SaveVMF(&file, &save_info, 0), file);
			return;
		}
		if (kind != ObjKind::Solid && kind != ObjKind::Entity && kind != ObjKind::Group)
			throw mcp::ToolError("VMF export accepts solids, entities, and groups, not editor helper objects.");
		check("Exporting VMF", object->SaveVMF(&file, &save_info), file);
		// Entity serializers already write their solid descendants; groups do not.
		if (kind == ObjKind::Group)
			for (MapClass *child : obj::children(object)) self(self, child);
	};
	std::unordered_set<MapClass *> written;
	for (MapClass *object : objects)
	{
		if (!written.insert(object).second) continue;
		bool covered = false;
		for (MapClass *parent = obj::parent(object); parent; parent = obj::parent(parent))
			if (requested.contains(parent)) { covered = true; break; }
		if (!covered) save(save, object);
	}
	check("Closing VMF", file.Close(), file);
	return temporary.read();
}

std::vector<MapClass *> insert(MapDoc *d, const std::string &text, const InsertOptions &options)
{
	if (!d || d != doc::active() || !doc::world(d))
		throw mcp::ToolError("VMF insertion requires the active map document; create or open a map first.");
	if (!std::isfinite(options.offset.x) || !std::isfinite(options.offset.y) || !std::isfinite(options.offset.z))
		throw mcp::ToolError("VMF insertion offset must contain finite coordinates.");
	auto *destination = static_cast<MapClass *>(doc::world(d));
	std::vector<MapClass *> existing = descendants_including(destination);
	if (options.parent && std::find(existing.begin(), existing.end(), options.parent) == existing.end())
		throw mcp::ToolError("The insertion parent is not in the active document; resolve its ID again.");
	ObjKind parent_kind = options.parent ? obj::kind(options.parent) : ObjKind::World;
	if (parent_kind != ObjKind::World && parent_kind != ObjKind::Entity && parent_kind != ObjKind::Group)
		throw mcp::ToolError("The insertion parent must be the world, an entity, or a group.");

	SourceObjects source;
	std::string normalized = normalize(text, source);
	TempFile temporary;
	temporary.write(normalized);
	LoadState state(d);
	auto temporary_world = std::make_unique<CMapWorld>(d);
	{
		CChunkFile file;
		check("Opening VMF", file.Open(temporary.path(), ChunkFile_Read), file);
		CChunkHandlerMap handlers;
		handlers.AddHandler("world", load_world, temporary_world.get());
		handlers.AddHandler("entity", load_entity, temporary_world.get());
		handlers.AddHandler("hidden", load_hidden, temporary_world.get());
		HandlerScope scope(file, handlers);
		ChunkFileResult_t result;
		do { result = file.ReadChunk(); } while (result == ChunkFile_Ok);
		if (result != ChunkFile_EOF) check("Loading VMF", result, file);
	}
	auto *temporary_root = static_cast<MapClass *>(temporary_world.get());
	std::vector<MapClass *> loaded;
	obj::for_each_descendant(temporary_root, [&](MapClass *object) { loaded.push_back(object); return true; });
	size_t solids = 0, entities = 0, groups = 0;
	for (MapClass *object : loaded)
	{
		if (obj::kind(object) == ObjKind::Solid) ++solids;
		if (obj::kind(object) == ObjKind::Entity) ++entities;
		if (obj::kind(object) == ObjKind::Group) ++groups;
	}
	if (solids != source.solids || entities != source.entities || groups != source.groups)
		throw mcp::ToolError("Malformed VMF: Hammer rejected one or more objects. Check solid planes and object chunk nesting.");
	assign_groups(temporary_world.get(), source);
	temporary_world->PostloadWorld();
	state.loaded();
	std::vector<MapClass *> roots = obj::children(temporary_root);
	if (parent_kind == ObjKind::Entity)
		for (MapClass *root : roots)
			if (obj::kind(root) != ObjKind::Solid)
				throw mcp::ToolError("An entity parent can only receive solid VMF objects; insert entities and groups into the world or a group.");

	loaded.clear();
	obj::for_each_descendant(temporary_root, [&](MapClass *object) { loaded.push_back(object); return true; });
	std::unordered_set<int> used_objects, used_faces;
	int next_object = std::max(1, state.next_object_id());
	int next_face = std::max(1, state.next_face_id());
	for (MapClass *object : existing)
	{
		int id = obj::id(object);
		used_objects.insert(id);
		if (id >= next_object) next_object = next_after(id);
		if (MapSolid *solid = hm::solid::cast(object))
			for (int i = 0; i < hm::solid::face_count(solid); ++i)
			{
				int id = face::id(hm::solid::face(solid, i));
				used_faces.insert(id);
				if (id >= next_face) next_face = next_after(id);
			}
	}
	// Reserve all preservable input IDs before allocating replacements, so a collision
	// early in the file cannot steal a later object's otherwise-unused original ID.
	std::unordered_set<MapClass *> preserved_objects;
	std::vector<std::pair<MapFace *, int>> preserved_faces;
	size_t inserted_face_count = 0;
	for (MapClass *object : loaded)
	{
		int id = obj::id(object);
		if (options.keep_ids && id > 0 && used_objects.insert(id).second)
		{
			preserved_objects.insert(object);
			if (id >= next_object) next_object = next_after(id);
		}
		if (MapSolid *solid = hm::solid::cast(object))
			for (int i = 0; i < hm::solid::face_count(solid); ++i)
			{
				MapFace *face = hm::solid::face(solid, i);
				++inserted_face_count;
				int id = hm::face::id(face);
				if (options.keep_ids && id > 0 && used_faces.insert(id).second)
				{
					preserved_faces.emplace_back(face, id);
					if (id >= next_face) next_face = next_after(id);
				}
				else face->SetFaceID(0); // OnAddToWorld allocates from the destination world.
			}
	}
	for (MapClass *object : loaded)
		if (!preserved_objects.contains(object)) object->SetID(allocate_id(next_object, used_objects));
	if (inserted_face_count > static_cast<size_t>(std::numeric_limits<int>::max() - 1 - next_face))
		throw mcp::ToolError("The inserted faces would exhaust Hammer's face ID range.");
	d->SetNextMapObjectID(next_object);
	d->GetMapWorld()->FaceID_SetNext(next_face);

	const float translation[4][4] = {
		{1, 0, 0, options.offset.x}, {0, 1, 0, options.offset.y},
		{0, 0, 1, options.offset.z}, {0, 0, 0, 1}
	};
	if (options.offset.x != 0 || options.offset.y != 0 || options.offset.z != 0)
		for (MapClass *root : roots) obj::transform(root, translation);

	Undo undo(d, options.undo_name ? options.undo_name : "Insert VMF");
	for (MapClass *root : roots)
	{
		temporary_root->RemoveChild(root, false);
		// Retain ownership until AddObjectToWorld succeeds; all other roots remain owned
		// by temporary_world on an exception.
		std::unique_ptr<MapClass> detached(root);
		doc::add_object(d, root, options.parent);
		detached.release();
		state.commit();
		// Entity AddChild does not recolor new solids; inherit the final parent's
		// color now, just as PostloadWorld does when the saved map is reopened.
		root->UpdateObjectColor();
		undo.keep_new(root);
		root->PostloadVisGroups(false);
	}
	// Hammer may reassign nonzero face IDs during OnAddToWorld. Their reserved IDs
	// cannot collide with the fresh range above, so restore the keep_ids contract.
	for (auto [face, id] : preserved_faces) face->SetFaceID(id);
	// Native OnAddToWorld may have assigned face IDs or created helper objects.
	obj::for_each_descendant(destination, [&](MapClass *object) {
		int id = obj::id(object);
		if (id >= d->PeekNextMapObjectID()) d->SetNextMapObjectID(next_after(id));
		if (MapSolid *solid = hm::solid::cast(object))
			for (int i = 0; i < hm::solid::face_count(solid); ++i)
			{
				int id = face::id(hm::solid::face(solid, i));
				if (id >= d->GetMapWorld()->FaceID_PeekNext()) d->GetMapWorld()->FaceID_SetNext(next_after(id));
			}
		return true;
	});
	if (options.select) sel::set(d, roots);
	doc::set_modified(d);
	doc::update_all_views(d, MAPVIEW_UPDATE_OBJECTS | MAPVIEW_UPDATE_SELECTION | MAPVIEW_UPDATE_VISGROUP_STATE);
	return roots;
}
} // namespace hm::vmf
