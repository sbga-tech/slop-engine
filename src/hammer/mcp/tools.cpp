#include "mcp/prelude.h"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <cmath>
#include <format>
#include <limits>
#include <string_view>
#include <unordered_set>

#include "mcp/tools.h"
#include "mcp/log.h"
#include "mcp/image.h"

namespace mcp
{
namespace
{
void append_compact(std::string &out, const json &value)
{
	if (value.is_object() || value.is_array())
	{
		const bool object = value.is_object();
		out += object ? '{' : '[';
		bool first = true;
		for (auto it = value.begin(); it != value.end(); ++it)
		{
			if (!first) out += ',';
			first = false;
			if (object)
			{
				out += json(it.key()).dump(-1, ' ', false, json::error_handler_t::replace);
				out += ':';
			}
			append_compact(out, it.value());
		}
		out += object ? '}' : ']';
	}
	else if (value.is_number_float())
	{
		const double number = value.get<double>();
		if (!std::isfinite(number)) { out += "null"; return; }
		char buffer[384];
		auto converted = std::to_chars(buffer, buffer + sizeof(buffer), number, std::chars_format::fixed, 3);
		char *end = converted.ptr;
		while (end > buffer && end[-1] == '0') --end;
		if (end > buffer && end[-1] == '.') --end;
		if (std::string_view(buffer, static_cast<size_t>(end - buffer)) == "-0") out += '0';
		else out.append(buffer, end);
	}
	else
		out += value.dump(-1, ' ', false, json::error_handler_t::replace);
}

std::string property_path(const std::string &path, const std::string &name)
{
	if (!name.empty() && std::all_of(name.begin(), name.end(), [](unsigned char c) { return std::isalnum(c) || c == '_'; }))
		return path + "." + name;
	return path + "[" + json(name).dump() + "]";
}

bool type_matches(const json &value, const std::string &type)
{
	if (type == "null") return value.is_null();
	if (type == "boolean") return value.is_boolean();
	if (type == "string") return value.is_string();
	if (type == "object") return value.is_object();
	if (type == "array") return value.is_array();
	if (type == "number") return value.is_number();
	if (type == "integer") return value.is_number_integer() || (value.is_number_float() && std::isfinite(value.get<double>()) && std::trunc(value.get<double>()) == value.get<double>());
	return false;
}

void violation(json &errors, const std::string &path, const std::string &message, json expected)
{
	errors.push_back({{"path", path}, {"message", message}, {"expected", std::move(expected)}});
}

void validate_value(const json &value, const json &schema, const std::string &path, json &errors)
{
	if (schema.is_boolean())
	{
		if (!schema.get<bool>()) violation(errors, path, "value is not allowed", false);
		return;
	}
	if (!schema.is_object()) return; // Reported by the startup schema self-check.
	for (const char *keyword : {"anyOf", "oneOf", "allOf"})
	{
		if (!schema.contains(keyword)) continue;
		size_t matches = 0;
		json branches = json::array();
		for (const auto &variant : schema[keyword])
		{
			json branch = json::array();
			validate_value(value, variant, path, branch);
			if (branch.empty()) ++matches;
			else for (auto &error : branch) branches.push_back(std::move(error));
		}
		const bool valid = std::string_view(keyword) == "anyOf" ? matches > 0 : std::string_view(keyword) == "oneOf" ? matches == 1 : matches == schema[keyword].size();
		if (!valid)
		{
			violation(errors, path, std::string(keyword) == "oneOf" ? "expected exactly one matching alternative" : std::string(keyword) == "anyOf" ? "expected at least one matching alternative" : "expected every schema to match", {{keyword, schema[keyword]}});
			if (!matches || std::string_view(keyword) == "allOf")
				for (auto &error : branches) errors.push_back(std::move(error));
		}
	}
	if (schema.contains("type"))
	{
		const auto &type = schema["type"];
		bool valid = false;
		if (type.is_string()) valid = type_matches(value, type.get<std::string>());
		else if (type.is_array()) for (const auto &t : type) valid |= type_matches(value, t.get<std::string>());
		if (!valid)
		{
			violation(errors, path, "incorrect value type", {{"type", type}});
			return;
		}
	}
	if (schema.contains("enum") && std::find(schema["enum"].begin(), schema["enum"].end(), value) == schema["enum"].end())
		violation(errors, path, "value is not in the accepted enumeration", {{"enum", schema["enum"]}});
	if (schema.contains("const") && value != schema["const"])
		violation(errors, path, "value must equal the constant", {{"const", schema["const"]}});
	if (value.is_object())
	{
		if (schema.contains("required"))
			for (const auto &name : schema["required"])
				if (!value.contains(name.get<std::string>()))
					violation(errors, property_path(path, name.get<std::string>()), "missing required property",
					          {{"required", json::array({name})}, {"properties", {{name.get<std::string>(), schema.value("properties", json::object()).value(name.get<std::string>(), json::object())}}}});
		for (auto it = value.begin(); it != value.end(); ++it)
		{
			const auto child = property_path(path, it.key());
			if (schema.contains("properties") && schema["properties"].contains(it.key()))
				validate_value(it.value(), schema["properties"][it.key()], child, errors);
			else if (schema.contains("additionalProperties"))
			{
				const auto &extra = schema["additionalProperties"];
				if (extra.is_boolean() && !extra.get<bool>())
					violation(errors, child, "unknown property", {{"additionalProperties", false}});
				else if (extra.is_object()) validate_value(it.value(), extra, child, errors);
			}
		}
	}
	if (value.is_array())
	{
		for (const char *keyword : {"minItems", "maxItems"})
			if (schema.contains(keyword) && (std::string_view(keyword) == "minItems" ? value.size() < schema[keyword].get<size_t>() : value.size() > schema[keyword].get<size_t>()))
				violation(errors, path, "incorrect array length", {{keyword, schema[keyword]}});
		if (schema.contains("items"))
			for (size_t i = 0; i < value.size(); ++i)
				validate_value(value[i], schema["items"], std::format("{}[{}]", path, i), errors);
	}
	if (value.is_number())
		for (const char *keyword : {"minimum", "maximum", "exclusiveMinimum", "exclusiveMaximum"})
		{
			if (!schema.contains(keyword)) continue;
			const double number = value.get<double>(), bound = schema[keyword].get<double>();
			const std::string_view key(keyword);
			if ((key == "minimum" && number < bound) || (key == "maximum" && number > bound) || (key == "exclusiveMinimum" && number <= bound) || (key == "exclusiveMaximum" && number >= bound))
				violation(errors, path, "number is outside the accepted range", {{keyword, schema[keyword]}});
		}
}

void inspect_schema(const json &schema, const std::string &path, json &errors)
{
	if (schema.is_boolean()) return;
	if (!schema.is_object()) { violation(errors, path, "schema must be an object or boolean", {{"type", json::array({"object", "boolean"})}}); return; }
	auto check = [&](const char *key, bool valid, const char *expected) {
		if (schema.contains(key) && !valid) violation(errors, property_path(path, key), "malformed schema keyword", expected);
	};
	if (schema.contains("type"))
	{
		const auto &type = schema["type"];
		auto known = [](const json &t) { return t.is_string() && (t == "null" || t == "boolean" || t == "string" || t == "number" || t == "integer" || t == "array" || t == "object"); };
		bool valid = known(type);
		if (type.is_array() && !type.empty())
		{
			valid = true;
			std::unordered_set<std::string> names;
			for (const auto &t : type) if (!known(t) || !names.insert(t.get<std::string>()).second) { valid = false; break; }
		}
		check("type", valid, "a JSON Schema type name or nonempty array of unique type names");
	}
	if (schema.contains("properties"))
	{
		check("properties", schema["properties"].is_object(), "object of property schemas");
		if (schema["properties"].is_object())
			for (auto it = schema["properties"].begin(); it != schema["properties"].end(); ++it) inspect_schema(it.value(), property_path(path + ".properties", it.key()), errors);
	}
	if (schema.contains("required"))
	{
		bool valid = schema["required"].is_array();
		std::unordered_set<std::string> names;
		if (valid) for (const auto &name : schema["required"]) if (!name.is_string() || !names.insert(name.get<std::string>()).second) { valid = false; break; }
		check("required", valid, "array of unique property names");
	}
	for (const char *key : {"items", "additionalProperties"}) if (schema.contains(key)) inspect_schema(schema[key], path + "." + key, errors);
	for (const char *key : {"anyOf", "oneOf", "allOf"})
		if (schema.contains(key))
		{
			check(key, schema[key].is_array() && !schema[key].empty(), "nonempty array of schemas");
			if (schema[key].is_array()) for (size_t i = 0; i < schema[key].size(); ++i) inspect_schema(schema[key][i], std::format("{}.{}[{}]", path, key, i), errors);
		}
	if (schema.contains("enum"))
	{
		bool valid = schema["enum"].is_array() && !schema["enum"].empty();
		if (valid) for (size_t i = 0; i < schema["enum"].size(); ++i) for (size_t j = 0; j < i; ++j) if (schema["enum"][i] == schema["enum"][j]) valid = false;
		check("enum", valid, "nonempty array of unique values");
	}
	for (const char *key : {"minItems", "maxItems"})
		if (schema.contains(key)) check(key, schema[key].is_number_integer() && schema[key].get<int64_t>() >= 0, "nonnegative integer");
	if (schema.contains("minItems") && schema.contains("maxItems") && schema["minItems"].is_number() && schema["maxItems"].is_number() && schema["minItems"] > schema["maxItems"])
		violation(errors, path, "minItems exceeds maxItems", {{"minItems", "<= maxItems"}});
	for (const char *key : {"minimum", "maximum", "exclusiveMinimum", "exclusiveMaximum"})
		if (schema.contains(key)) check(key, schema[key].is_number(), "number");
}
} // namespace

// ---------------------------------------------------------------------------
// Result
// ---------------------------------------------------------------------------
Result &Result::text(std::string s)
{
	m_content.push_back({{"type", "text"}, {"text", std::move(s)}});
	return *this;
}

Result &Result::json(const mcp::json &j)
{
	std::string output;
	append_compact(output, j);
	return text(std::move(output));
}

Result &Result::image_png(const std::vector<uint8_t> &png) { return image(png, "image/png"); }

Result &Result::image(const std::vector<uint8_t> &bytes, const std::string &mime)
{
	m_content.push_back({{"type", "image"}, {"data", util::base64(bytes.data(), bytes.size())}, {"mimeType", mime}});
	return *this;
}

// ---------------------------------------------------------------------------
// Registry
// ---------------------------------------------------------------------------
namespace
{
std::vector<Tool> &registry()
{
	static std::vector<Tool> r;
	return r;
}
std::function<bool()> &doc_check()
{
	static std::function<bool()> f;
	return f;
}
} // namespace

void register_tool(Tool tool)
{
	for (const auto &t : registry())
	{
		if (t.name == tool.name)
		{
			hlog::error("duplicate MCP tool name: {}", tool.name);
			return;
		}
	}
	if (tool.input_schema.is_null())
		tool.input_schema = schema::object({});
	registry().push_back(std::move(tool));
}

const std::vector<Tool> &tools() { return registry(); }

const Tool *find_tool(const std::string &name)
{
	for (const auto &t : registry())
		if (t.name == name)
			return &t;
	return nullptr;
}

void set_doc_check(std::function<bool()> fn) { doc_check() = std::move(fn); }
bool doc_available() { return doc_check() ? doc_check()() : true; }

json argument_error(const Tool &tool, const json &arguments)
{
	json errors = json::array();
	validate_value(arguments, tool.input_schema, "$", errors);
	if (errors.empty()) return nullptr;
	json accepted = json::array();
	if (tool.input_schema.contains("properties"))
		for (auto it = tool.input_schema["properties"].begin(); it != tool.input_schema["properties"].end(); ++it) accepted.push_back(it.key());
	return {{"error", "Invalid arguments for " + tool.name}, {"violations", std::move(errors)}, {"accepted_properties", std::move(accepted)}};
}

void check_tool_schemas()
{
	size_t malformed = 0;
	for (const auto &tool : tools())
	{
		json errors = json::array();
		inspect_schema(tool.input_schema, "$", errors);
		if (!tool.input_schema.is_object() || tool.input_schema.value("type", json()) != "object")
			violation(errors, "$", "tool arguments must have an object schema", {{"type", "object"}});
		if (!errors.empty()) { ++malformed; hlog::debug("MCP schema {} malformed: {}", tool.name, errors.dump()); }
	}
	hlog::debug("MCP schema self-check: {} tools checked, {} malformed schemas", tools().size(), malformed);
}

// ---------------------------------------------------------------------------
// Schema helpers
// ---------------------------------------------------------------------------
namespace schema
{
json object(std::initializer_list<std::pair<const char *, json>> props, std::initializer_list<const char *> required)
{
	json o = {{"type", "object"}};
	json p = json::object();
	for (auto &kv : props)
		p[kv.first] = kv.second;
	o["properties"] = p;
	if (required.size())
	{
		json r = json::array();
		for (auto *k : required)
			r.push_back(k);
		o["required"] = r;
	}
	o["additionalProperties"] = false;
	return o;
}
json string(const std::string &desc)
{
	json s = {{"type", "string"}};
	if (!desc.empty()) s["description"] = desc;
	return s;
}
json number(const std::string &desc)
{
	json s = {{"type", "number"}};
	if (!desc.empty()) s["description"] = desc;
	return s;
}
json integer(const std::string &desc)
{
	json s = {{"type", "integer"}};
	if (!desc.empty()) s["description"] = desc;
	return s;
}
json boolean(const std::string &desc)
{
	json s = {{"type", "boolean"}};
	if (!desc.empty()) s["description"] = desc;
	return s;
}
json enumeration(std::initializer_list<const char *> values, const std::string &desc)
{
	json e = json::array();
	for (auto *v : values)
		e.push_back(v);
	json s = {{"type", "string"}, {"enum", std::move(e)}};
	if (!desc.empty()) s["description"] = desc;
	return s;
}
json array(json items, const std::string &desc)
{
	json s = {{"type", "array"}, {"items", std::move(items)}};
	if (!desc.empty()) s["description"] = desc;
	return s;
}
json vec3(const std::string &desc)
{
	json s = {{"type", "array"}, {"items", {{"type", "number"}}}, {"minItems", 3}, {"maxItems", 3}};
	if (!desc.empty()) s["description"] = desc;
	return s;
}
json vec2(const std::string &desc)
{
	json s = {{"type", "array"}, {"items", {{"type", "number"}}}, {"minItems", 2}, {"maxItems", 2}};
	if (!desc.empty()) s["description"] = desc;
	return s;
}
json ids(const std::string &desc)
{
	json s = {{"type", "array"}, {"items", {{"type", "integer"}}}};
	if (!desc.empty()) s["description"] = desc;
	return s;
}
json any(const std::string &desc)
{
	json s = json::object();
	if (!desc.empty()) s["description"] = desc;
	return s;
}
} // namespace schema

// ---------------------------------------------------------------------------
// Argument helpers
// ---------------------------------------------------------------------------
namespace args
{
namespace
{
const json &need(const json &a, const char *key)
{
	if (!a.is_object() || !a.contains(key) || a.at(key).is_null())
		throw ToolError(std::format("missing required argument '{}'", key));
	return a.at(key);
}
} // namespace

bool has(const json &a, const char *key) { return a.is_object() && a.contains(key) && !a.at(key).is_null(); }

std::string str(const json &a, const char *key)
{
	const json &v = need(a, key);
	if (!v.is_string())
		throw ToolError(std::format("argument '{}' must be a string", key));
	return v.get<std::string>();
}

std::string str_or(const json &a, const char *key, const std::string &def) { return has(a, key) ? str(a, key) : def; }

double num(const json &a, const char *key)
{
	const json &v = need(a, key);
	if (!v.is_number())
		throw ToolError(std::format("argument '{}' must be a number", key));
	return v.get<double>();
}

double num_or(const json &a, const char *key, double def) { return has(a, key) ? num(a, key) : def; }

int64_t integer(const json &a, const char *key)
{
	const json &v = need(a, key);
	if (!type_matches(v, "integer") ||
	    (v.is_number_unsigned() && v.get<uint64_t>() > static_cast<uint64_t>(std::numeric_limits<int64_t>::max())) ||
	    (v.is_number_float() && (v.get<double>() < -0x1p63 || v.get<double>() >= 0x1p63)))
		throw ToolError(std::format("argument '{}' must be an integer in the signed 64-bit range", key));
	return v.get<int64_t>();
}

int64_t integer_or(const json &a, const char *key, int64_t def) { return has(a, key) ? integer(a, key) : def; }

bool boolean_or(const json &a, const char *key, bool def)
{
	if (!has(a, key))
		return def;
	const json &v = a.at(key);
	if (!v.is_boolean())
		throw ToolError(std::format("argument '{}' must be a boolean", key));
	return v.get<bool>();
}

V3 vec3(const json &a, const char *key)
{
	const json &v = need(a, key);
	if (!v.is_array() || v.size() != 3 || !v[0].is_number() || !v[1].is_number() || !v[2].is_number())
		throw ToolError(std::format("argument '{}' must be [x, y, z]", key));
	return {v[0].get<float>(), v[1].get<float>(), v[2].get<float>()};
}

V3 vec3_or(const json &a, const char *key, V3 def) { return has(a, key) ? vec3(a, key) : def; }

std::vector<int> ids_or_empty(const json &a, const char *key)
{
	std::vector<int> out;
	if (!has(a, key))
		return out;
	const json &v = a.at(key);
	auto valid_id = [](const json &id) { return type_matches(id, "integer") && id.get<long double>() >= std::numeric_limits<int>::min() && id.get<long double>() <= std::numeric_limits<int>::max(); };
	if (valid_id(v))
	{
		out.push_back(v.get<int>());
		return out;
	}
	if (!v.is_array())
		throw ToolError(std::format("argument '{}' must be an array of object ids", key));
	for (const auto &e : v)
	{
		if (!valid_id(e))
			throw ToolError(std::format("argument '{}' must contain integer object ids in the signed 32-bit range", key));
		out.push_back(e.get<int>());
	}
	return out;
}

std::vector<int> ids(const json &a, const char *key)
{
	need(a, key);
	auto out = ids_or_empty(a, key);
	if (out.empty())
		throw ToolError(std::format("argument '{}' must contain at least one object id", key));
	return out;
}
} // namespace args
} // namespace mcp
