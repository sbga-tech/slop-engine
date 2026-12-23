#include "mcp/prelude.h"

#include <string>

#include "mcp/core.h"
#include "mcp/tools.h"

namespace
{
mcp::json map_info(hm::MapDoc *d)
{
    mcp::json counts={{"world",1},{"solid",0},{"entity",0},{"group",0},{"helper",0},{"other",0}};
    hm::obj::for_each_descendant(hm::doc::world(d),[&](hm::MapClass *o){auto k=hm::kind_name(hm::obj::kind(o));counts[k]=counts[k].get<int>()+1;return true;});
    return {{"path",hm::doc::path(d)},{"title",hm::doc::title(d)},{"modified",hm::doc::modified(d)},{"world_id",hm::obj::id(hm::doc::world(d))},{"object_counts",counts},{"selection_count",hm::sel::objects(d).size()},{"grid_spacing",hm::doc::grid_spacing(d)},{"snap",hm::doc::snap_enabled(d)},{"show_grid",d->m_bShowGrid}};
}
void add(const char *name,const char *description,mcp::json schema,mcp::Handler handler,bool requires_doc=true,bool read_only=false)
{
    mcp::Tool t; t.name=name;t.description=description;t.input_schema=std::move(schema);t.handler=std::move(handler);t.requires_doc=requires_doc;t.read_only=read_only;mcp::register_tool(std::move(t));
}
void register_map_tools()
{
    using namespace mcp::schema;
    add("map_new","Activate using current game configuration.",object({}),[](const auto &){return mcp::Result().json(map_info(hm::doc::create()));},false);
    add("map_open","Activate map; no dialog.",object({{"path",string("Existing path; absolute recommended")}}, {"path"}),[](const auto &a){return mcp::Result().json(map_info(hm::doc::open(mcp::args::str(a,"path"))));},false);
    add("map_save","VMF, no dialog; unsaved maps require path.",object({{"path",string(".vmf; omitted uses current path")}}),[](const auto &a){auto d=hm::doc::require();hm::doc::save(d,mcp::args::str_or(a,"path",""));return mcp::Result().json(map_info(d));});
    add("map_close","No prompt; refuses unsaved changes unless discard_changes:true.",object({{"discard_changes",mcp::schema::boolean("Default false")}}),[](const auto &a){auto d=hm::doc::require();auto path=hm::doc::path(d);hm::doc::close(d,mcp::args::boolean_or(a,"discard_changes",false));return mcp::Result().json({{"closed",true},{"path",path},{"open_documents",hm::doc::all().size()}});});
    add("map_info","",object({}),[](const auto &){return mcp::Result().json(map_info(hm::doc::require()));},true,true);
    add("grid_set","Requires spacing and/or snap.",object({{"spacing",integer("Hammer units, power of two 1..512")},{"snap",mcp::schema::boolean("")}}),[](const auto &a){auto d=hm::doc::require();if(!a.contains("spacing")&&!a.contains("snap"))throw mcp::ToolError("Provide spacing and/or snap");if(a.contains("spacing"))hm::doc::set_grid_spacing(d,static_cast<int>(mcp::args::integer(a,"spacing")));if(a.contains("snap"))hm::doc::set_snap_enabled(d,mcp::args::boolean_or(a,"snap",false));return mcp::Result().json({{"spacing",hm::doc::grid_spacing(d)},{"snap",hm::doc::snap_enabled(d)}});});
    add("undo","",object({}),[](const auto &){auto d=hm::doc::require();hm::undo(d);return mcp::Result().json(map_info(d));});
    add("redo","",object({}),[](const auto &){auto d=hm::doc::require();hm::redo(d);return mcp::Result().json(map_info(d));});
}
}
HMCP_REGISTER_TOOLS(register_map_tools)
