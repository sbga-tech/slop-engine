#include "mcp/prelude.h"

#include <algorithm>
#include <format>
#include <string>
#include <vector>
#include "mcp/organize.h"
#include "mcp/tools.h"

namespace {
using mcp::json;
hm::VisGroup *resolve(hm::MapDoc *d,const json &value) {
	hm::VisGroup *g=nullptr;
	if(value.is_number_integer()) {auto n=value.get<int64_t>();if(n>0&&n<=0xffffffffLL)g=hm::visgroup::find(d,static_cast<unsigned>(n));}
	else if(value.is_string())g=hm::visgroup::find(d,value.get<std::string>());
	else throw mcp::ToolError("Visgroup must be a numeric id or an exact name.");
	if(!g)throw mcp::ToolError("Visgroup not found; use visgroup_list to get an existing id or name.");return g;
}
hm::VisGroup *arg(hm::MapDoc *d,const json &a) {if(!a.contains("visgroup"))throw mcp::ToolError("Provide visgroup as its numeric id or exact name.");return resolve(d,a["visgroup"]);}
std::vector<hm::MapClass *> objects(hm::MapDoc *d,const json &a) {
	std::vector<hm::MapClass *> out;for(int id:mcp::args::ids(a,"ids")){auto *o=hm::obj::require_by_id(d,id);if(std::find(out.begin(),out.end(),o)==out.end())out.push_back(o);}return out;
}
json ids(const std::vector<hm::MapClass *> &v){json out=json::array();for(auto *o:v)out.push_back(hm::obj::id(o));return out;}
json describe(hm::VisGroup *g,bool tree=false) {
	auto *p=hm::visgroup::parent(g);json j={{"id",hm::visgroup::id(g)},{"name",hm::visgroup::name(g)},{"auto",hm::visgroup::automatic(g)},{"parent",p?json(hm::visgroup::id(p)):json(nullptr)},{"visible",hm::visgroup::visible(g)==1},{"visibility",hm::visgroup::visible(g)}};
	if(tree){j["children"]=json::array();for(auto *c:hm::visgroup::children(g))j["children"].push_back(describe(c,true));}return j;
}
void add(const char *name,const char *description,json schema,mcp::Handler handler,bool read_only=false){mcp::Tool t;t.name=name;t.description=description;t.input_schema=std::move(schema);t.handler=std::move(handler);t.read_only=read_only;mcp::register_tool(std::move(t));}
void register_visgroup_tools(){using namespace mcp::schema;
	auto ref=[](){return any("ID/exact name");};
	add("visgroup_list","visibility: -1 undefined, 0 hidden, 1 shown, 2 partial.",object({}),[](const json &){auto *d=hm::doc::require();json tree=json::array(),all=json::array();for(auto *g:hm::visgroup::all(d)){all.push_back(describe(g));if(!hm::visgroup::parent(g))tree.push_back(describe(g,true));}return mcp::Result().json({{"tree",tree},{"visgroups",all}});},true);
	add("visgroup_create","User only; no undo.",object({{"name",string("1..127 bytes")},{"parent",ref()},{"ids",mcp::schema::ids("Grouped children: use group/entity")},{"hide",mcp::schema::boolean("Default false")}}, {"name"}),[](const json &a){auto *d=hm::doc::require();auto objs=a.contains("ids")?objects(d,a):std::vector<hm::MapClass *>{};auto *parent=a.contains("parent")?resolve(d,a["parent"]):nullptr;for(auto *o:objs)if(!d->VisGroups_ObjectCanBelongToVisGroup(o))throw mcp::ToolError(std::format("Object {} cannot belong to a visgroup; use its group/entity.",hm::obj::id(o)));auto *g=hm::visgroup::create(d,mcp::args::str(a,"name"),parent);if(!objs.empty())hm::visgroup::add_objects(d,g,objs,mcp::args::boolean_or(a,"hide",false),false);auto out=describe(g);out["ids"]=ids(hm::visgroup::members(d,g));return mcp::Result().json(out);});
	add("visgroup_add","User only; no undo.",object({{"visgroup",ref()},{"ids",mcp::schema::ids("Grouped children: use group/entity")},{"hide",mcp::schema::boolean("Default false")},{"remove_from_others",mcp::schema::boolean("User visgroups; default false")}}, {"visgroup","ids"}),[](const json &a){auto *d=hm::doc::require();auto *g=arg(d,a);auto objs=objects(d,a);hm::visgroup::add_objects(d,g,objs,mcp::args::boolean_or(a,"hide",false),mcp::args::boolean_or(a,"remove_from_others",false));return mcp::Result().json({{"id",hm::visgroup::id(g)},{"ids",ids(hm::visgroup::members(d,g))}});});
	add("visgroup_remove","User membership only; objects kept; no undo.",object({{"visgroup",ref()},{"ids",mcp::schema::ids("")}}, {"visgroup","ids"}),[](const json &a){auto *d=hm::doc::require();auto *g=arg(d,a);auto objs=objects(d,a);hm::visgroup::remove_objects(d,g,objs);return mcp::Result().json({{"id",hm::visgroup::id(g)},{"ids",ids(hm::visgroup::members(d,g))}});});
	add("visgroup_set_visible","User/auto; propagates; no undo.",object({{"visgroup",ref()},{"visible",mcp::schema::boolean("")}}, {"visgroup","visible"}),[](const json &a){auto *d=hm::doc::require();auto *g=arg(d,a);hm::visgroup::set_visible(d,g,mcp::args::boolean_or(a,"visible",true));auto j=describe(g);j["ids"]=ids(hm::visgroup::members(d,g));return mcp::Result().json(j);});
	add("visgroup_delete","User only; objects kept; no undo.",object({{"visgroup",ref()}}, {"visgroup"}),[](const json &a){auto *d=hm::doc::require();auto *g=arg(d,a);auto n=hm::visgroup::id(g);auto members=ids(hm::visgroup::members(d,g));hm::visgroup::remove(d,g);return mcp::Result().json({{"id",n},{"deleted",true},{"ids",members}});});
	add("visgroup_rename","User only; no undo.",object({{"visgroup",ref()},{"name",string("1..127 bytes")}}, {"visgroup","name"}),[](const json &a){auto *d=hm::doc::require();auto *g=arg(d,a);hm::visgroup::rename(d,g,mcp::args::str(a,"name"));return mcp::Result().json(describe(g));});
	add("visgroup_members","Direct; includes hidden.",object({{"visgroup",ref()}}, {"visgroup"}),[](const json &a){auto *d=hm::doc::require();auto *g=arg(d,a);return mcp::Result().json({{"id",hm::visgroup::id(g)},{"ids",ids(hm::visgroup::members(d,g))}});},true);
}
}
HMCP_REGISTER_TOOLS(register_visgroup_tools);
