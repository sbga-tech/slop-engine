#include "mcp/prelude.h"

#include <algorithm>
#include <format>
#include <set>
#include <string>
#include <vector>
#include "mcp/organize.h"
#include "mcp/tools.h"

namespace {
using mcp::json;
std::vector<hm::MapClass *> objects(hm::MapDoc *d,const json &a,bool fallback=false) {
	std::vector<hm::MapClass *> out;
	if(!a.contains("ids") && fallback) out=hm::sel::objects(d);
	else for(int id:mcp::args::ids(a,"ids")) { auto *o=hm::obj::require_by_id(d,id); if(std::find(out.begin(),out.end(),o)==out.end()) out.push_back(o); }
	if(out.empty()) throw mcp::ToolError("No objects selected; provide explicit ids or select map objects first.");
	for(auto *o:out) {
		auto kind=hm::obj::kind(o);
		if(kind!=hm::ObjKind::Solid && kind!=hm::ObjKind::Entity && kind!=hm::ObjKind::Group)
			throw mcp::ToolError(std::format("Object {} is not an editable brush, entity, or group.",hm::obj::id(o)));
	}
	return out;
}
json ids(const std::vector<hm::MapClass *> &v) { json out=json::array(); for(auto *o:v) out.push_back(hm::obj::id(o)); return out; }
json vec(hm::Vec3 p) { return json::array({p.x,p.y,p.z}); }
json cordon_json(hm::MapDoc *d) { auto s=hm::cordon::get(d); return {{"mins",vec(s.mins)},{"maxs",vec(s.maxs)},{"enabled",s.enabled}}; }
void add(const char *name,const char *description,json schema,mcp::Handler handler,bool read_only=false) {
	mcp::Tool t; t.name=name;t.description=description;t.input_schema=std::move(schema);t.handler=std::move(handler);t.read_only=read_only;mcp::register_tool(std::move(t));
}
void register_group_tools() {
	using namespace mcp::schema;
	add("group_create","",object({{"ids",mcp::schema::ids("")}}, {"ids"}),[](const json &a){auto *d=hm::doc::require();auto *g=hm::group::create(d,objects(d,a));return mcp::Result().json({{"id",hm::obj::id(g)},{"ids",ids(hm::obj::children(g))}});});
	add("group_ungroup","",object({{"ids",mcp::schema::ids("Groups, not child solids")}}, {"ids"}),[](const json &a){auto *d=hm::doc::require();return mcp::Result().json({{"ids",ids(hm::group::ungroup(d,objects(d,a)))}});});
	add("group_list","Hidden/nested too.",object({}),[](const json &){auto *d=hm::doc::require();json out=json::array();hm::obj::for_each_descendant(hm::doc::world(d),[&](hm::MapClass *o){if(hm::obj::kind(o)==hm::ObjKind::Group){auto *p=hm::obj::parent(o);out.push_back({{"id",hm::obj::id(o)},{"parent",p?json(hm::obj::id(p)):json(nullptr)},{"ids",ids(hm::obj::children(o))}});}return true;});return mcp::Result().json({{"groups",out}});},true);
	add("group_ignore","",object({{"enabled",mcp::schema::boolean("Omit to query")}}),[](const json &a){auto *d=hm::doc::require();if(a.contains("enabled"))hm::group::set_ignored(d,mcp::args::boolean_or(a,"enabled",false));return mcp::Result().json({{"enabled",hm::group::ignored(d)}});});
	add("quickhide","ids or selection:true (default); not both. No undo.",object({{"ids",mcp::schema::ids("")},{"selection",mcp::schema::boolean("")},{"unselected",mcp::schema::boolean("Hide others; default false")}}),[](const json &a){auto *d=hm::doc::require();bool selection=mcp::args::boolean_or(a,"selection",!a.contains("ids"));if(selection==a.contains("ids"))throw mcp::ToolError("Provide ids or selection:true, not both.");auto selected=objects(d,a,true);if(a.contains("ids"))hm::sel::set(d,selected);hm::quickhide::hide(d,mcp::args::boolean_or(a,"unselected",false));return mcp::Result().json({{"ids",ids(selected)},{"hidden_count",hm::quickhide::count(d)}});});
	add("quickhide_unhide","All; no undo.",object({}),[](const json &){auto *d=hm::doc::require();hm::quickhide::unhide(d);return mcp::Result().json({{"hidden_count",hm::quickhide::count(d)}});});
	add("cordon_get","",object({}),[](const json &){return mcp::Result().json(cordon_json(hm::doc::require()));},true);
	add("cordon_set","mins+maxs together; immediate visibility; no undo.",object({{"mins",vec3("")},{"maxs",vec3("")},{"enabled",mcp::schema::boolean("Omit: unchanged")}}),[](const json &a){auto *d=hm::doc::require();auto s=hm::cordon::get(d);if(a.contains("mins")!=a.contains("maxs"))throw mcp::ToolError("Provide both mins and maxs to change cordon bounds.");if(a.contains("mins")){auto lo=mcp::args::vec3(a,"mins"),hi=mcp::args::vec3(a,"maxs");s.mins={lo.x,lo.y,lo.z};s.maxs={hi.x,hi.y,hi.z};}s.enabled=mcp::args::boolean_or(a,"enabled",s.enabled);hm::cordon::set(d,s);return mcp::Result().json(cordon_json(d));});
	add("pointfile_load","Leak path; no undo.",object({{"path",string(".lin/.pts; omitted: saved map's match")}}),[](const json &a){auto points=hm::pointfile::load(hm::doc::require(),mcp::args::str_or(a,"path",""));json out=json::array();for(auto p:points)out.push_back(vec(p));return mcp::Result().json({{"count",points.size()},{"points",out}});});
	add("pointfile_unload","No undo.",object({}),[](const json &){hm::pointfile::unload(hm::doc::require());return mcp::Result().json({{"count",0}});});
	add("portalfile_load","Saved map's .prt; no undo.",object({}),[](const json &){auto portals=hm::portalfile::load(hm::doc::require());json out=json::array();for(auto &portal:portals){json p=json::array();for(auto v:portal)p.push_back(vec(v));out.push_back(p);}return mcp::Result().json({{"count",out.size()},{"portals",out}});});
	add("portalfile_unload","No undo.",object({}),[](const json &){hm::portalfile::unload(hm::doc::require());return mcp::Result().json({{"count",0}});});
	add("entity_report","Exact optional filters.",object({{"classname",string("")},{"targetname",string("")}}),[](const json &a){auto *d=hm::doc::require();json out=json::array(),counts=json::object();auto cls=mcp::args::str_or(a,"classname",""),name=mcp::args::str_or(a,"targetname","");hm::obj::for_each_descendant(hm::doc::world(d),[&](hm::MapClass *o){if(auto *e=hm::entity::cast(o)){auto c=hm::entity::classname(e),n=hm::entity::get(e,"targetname").value_or("");if((cls.empty()||c==cls)&&(name.empty()||n==name)){out.push_back({{"id",hm::obj::id(o)},{"classname",c},{"targetname",n},{"origin",vec(hm::entity::origin(e))}});counts[c]=counts.value(c,0)+1;}}return true;});return mcp::Result().json({{"entities",out},{"counts",counts}});},true);
}
}
HMCP_REGISTER_TOOLS(register_group_tools);
