#pragma once
// MCP tool registry.
//
// Each tools/*.cpp file registers its tools at static-init time:
//
//   static void register_view_tools()
//   {
//       mcp::Tool t;
//       t.name = "camera_get";
//       t.description = "...";
//       t.input_schema = mcp::schema::object({});
//       t.handler = [](const mcp::json &args) { ...; return mcp::Result().json(out); };
//       mcp::register_tool(std::move(t));
//   }
//   HMCP_REGISTER_TOOLS(register_view_tools);
//
// Handlers run on Hammer's UI thread by default (Thread::Main) inside an automation::Scope
// (dialogs / message boxes suppressed and captured). Throw mcp::ToolError for user-facing errors.
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "nlohmann/json.hpp"

#include "tier1/strtools.h"
#include "mcp/undef_macros.h"

namespace mcp
{
using json = nlohmann::ordered_json;

// User-facing failure: becomes a tool result with isError=true and this message.
struct ToolError : std::runtime_error
{
	using std::runtime_error::runtime_error;
};

class Result
{
public:
	Result &text(std::string s);
	// Compact JSON with output floats rounded to at most three decimal places.
	Result &json(const mcp::json &j);
	// PNG bytes -> base64 image content item.
	Result &image_png(const std::vector<uint8_t> &png);
	// Encoded image bytes with explicit mime type ("image/png", "image/jpeg").
	Result &image(const std::vector<uint8_t> &bytes, const std::string &mime);
	Result &error(bool isError = true)
	{
		m_isError = isError;
		return *this;
	}

	mcp::json &content() { return m_content; }
	const mcp::json &content() const { return m_content; }
	bool is_error() const { return m_isError; }

private:
	mcp::json m_content = mcp::json::array();
	bool m_isError = false;
};

using Handler = std::function<Result(const json &args)>;

enum class Thread
{
	Main,  // marshalled to Hammer's UI thread (default; required for anything touching Hammer state)
	Worker // runs on the MCP worker thread (pure computation, external processes, waiting)
};

struct Tool
{
	std::string name;
	std::string description;
	json input_schema;
	Handler handler;
	Thread thread = Thread::Main;
	bool requires_doc = true;   // fail early with a clear message when no map is open
	bool available_before_ready = false; // Worker-only startup tools that do not touch the UI object model
	bool read_only = false;     // MCP annotation readOnlyHint
	bool destructive = false;   // MCP annotation destructiveHint
	unsigned timeout_ms = 120000;
};

void register_tool(Tool tool);
const std::vector<Tool> &tools();
const Tool *find_tool(const std::string &name);

// Null when arguments are valid; otherwise a structured error with all JSON paths.
json argument_error(const Tool &tool, const json &arguments);
// Startup diagnostics for malformed registered input schemas.
void check_tool_schemas();

// Hook used by the dispatcher to check `requires_doc`; installed by the hammer core layer.
void set_doc_check(std::function<bool()> fn);
bool doc_available();

// ---------------------------------------------------------------------------
// JSON-schema helpers (draft 2020-12 subset accepted by MCP clients)
// ---------------------------------------------------------------------------
namespace schema
{
json object(std::initializer_list<std::pair<const char *, json>> props, std::initializer_list<const char *> required = {});
json string(const std::string &desc);
json number(const std::string &desc);
json integer(const std::string &desc);
json boolean(const std::string &desc);
json enumeration(std::initializer_list<const char *> values, const std::string &desc);
json array(json items, const std::string &desc);
json vec3(const std::string &desc);   // [x, y, z]
json vec2(const std::string &desc);   // [x, y]
json ids(const std::string &desc);    // [int, ...] map object ids
json any(const std::string &desc);    // free-form value
} // namespace schema

// ---------------------------------------------------------------------------
// Argument helpers; throw ToolError with the argument name on missing/invalid values.
// ---------------------------------------------------------------------------
namespace args
{
bool has(const json &a, const char *key);
std::string str(const json &a, const char *key);
std::string str_or(const json &a, const char *key, const std::string &def);
double num(const json &a, const char *key);
double num_or(const json &a, const char *key, double def);
int64_t integer(const json &a, const char *key);
int64_t integer_or(const json &a, const char *key, int64_t def);
bool boolean_or(const json &a, const char *key, bool def);
struct V3
{
	float x, y, z;
};
V3 vec3(const json &a, const char *key);
V3 vec3_or(const json &a, const char *key, V3 def);
std::vector<int> ids(const json &a, const char *key);       // required, non-empty
std::vector<int> ids_or_empty(const json &a, const char *key);
} // namespace args
} // namespace mcp

#define HMCP_REGISTER_TOOLS(fn)                                                                                                  \
	namespace                                                                                                                    \
	{                                                                                                                            \
	struct hmcp_registrar_##fn                                                                                                   \
	{                                                                                                                            \
		hmcp_registrar_##fn() { fn(); }                                                                                          \
	} hmcp_registrar_instance_##fn;                                                                                              \
	}
