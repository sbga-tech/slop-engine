#include "mcp/prelude.h"

#include <algorithm>
#include <cctype>
#include <functional>
#include <string>

#include "mcp/core.h"
#include "mcp/automation.h"
#include "mcp/host.h"
#include "mcp/server.h"
#include "mcp/tools.h"

namespace
{
std::string lower(std::string s) {for(auto &c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return s;}
std::string caption(std::string s)
{
    auto tab=s.find('\t');if(tab!=std::string::npos)s.resize(tab);
    s.erase(std::remove(s.begin(),s.end(),'&'),s.end());return s;
}
mcp::json commands()
{
    auto window=static_cast<HWND>(host::main_hwnd());
    auto menu=GetMenu(window);
    mcp::json result=mcp::json::array();
    std::function<void(HMENU,const std::string &)> walk=[&](HMENU parent,const std::string &prefix){
        const int count=GetMenuItemCount(parent);
        for(int i=0;i<count;++i){
            MENUITEMINFOA mi{};mi.cbSize=sizeof(mi);mi.fMask=MIIM_FTYPE|MIIM_ID|MIIM_STATE|MIIM_SUBMENU|MIIM_STRING;
            char text[1024]{};mi.dwTypeData=text;mi.cch=sizeof(text)-1;
            if(!GetMenuItemInfoA(parent,i,TRUE,&mi)||(mi.fType&MFT_SEPARATOR))continue;
            std::string name=caption(text);if(name.empty())continue;
            std::string path=prefix.empty()?name:prefix+" > "+name;
            if(mi.hSubMenu){SendMessageA(window,WM_INITMENUPOPUP,reinterpret_cast<WPARAM>(mi.hSubMenu),MAKELPARAM(i,FALSE));walk(mi.hSubMenu,path);}
            else if(mi.wID&&mi.wID!=UINT(-1))result.push_back({{"id",mi.wID},{"path",path},{"enabled",(mi.fState&(MFS_DISABLED|MFS_GRAYED))==0},{"checked",(mi.fState&MFS_CHECKED)!=0}});
        }
    };
    if(menu)walk(menu,"");return result;
}
std::string normalize_path(std::string s)
{
    std::string out;bool space=false;
    for(auto c:caption(s)){
        if(c=='/'||c=='>'){while(!out.empty()&&out.back()==' ')out.pop_back();out+='>';space=false;}
        else if(std::isspace(static_cast<unsigned char>(c))){space=true;}
        else{if(space&&!out.empty()&&out.back()!='>')out+=' ';out+=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));space=false;}
    }
    return out;
}
void add(const char *name,const char *description,mcp::json schema,mcp::Handler handler,bool read_only)
{
    mcp::Tool t;t.name=name;t.description=description;t.input_schema=std::move(schema);t.handler=std::move(handler);t.requires_doc=false;t.read_only=read_only;mcp::register_tool(std::move(t));
}
void register_session_tools()
{
    using namespace mcp::schema;
    add("hammer_status","",object({{"detail",enumeration({"summary","full"},"Default summary; full: documents/environment")}}),[](const auto &a){
        mcp::json counts={{"solid",0},{"entity",0},{"group",0}};auto d=hm::doc::active();auto docs=hm::doc::all();
        if(d)hm::obj::for_each_descendant(hm::doc::world(d),[&](auto o){auto key=hm::kind_name(hm::obj::kind(o));if(counts.contains(key))counts[key]=counts[key].get<int>()+1;return true;});
        mcp::json out={{"ready",host::ready()},{"headless",host::headless()},{"open_documents",docs.size()},{"active_map_path",d?hm::doc::path(d):""},{"object_counts",counts},{"selection_count",d?hm::sel::objects(d).size():0}};
        out["instance"]={{"pid",GetCurrentProcessId()},{"shared_sessions",mcp::shared_sessions()},{"attached",mcp::attached_session()}};
        if(mcp::args::str_or(a,"detail","summary")=="full"){
            mcp::json documents=mcp::json::array();for(auto doc:docs)documents.push_back({{"path",hm::doc::path(doc)},{"title",hm::doc::title(doc)},{"modified",hm::doc::modified(doc)},{"active",doc==d}});
            out["documents"]=std::move(documents);out["hammer_bin"]=host::hammer_bin();
            out["grid_spacing"]=d?mcp::json(hm::doc::grid_spacing(d)):mcp::json(nullptr);out["snap"]=d?mcp::json(hm::doc::snap_enabled(d)):mcp::json(nullptr);
        }
        return mcp::Result().json(out);
    },true);
    add("command_list","",object({
        {"filter",string("Case-insensitive menu path/decimal-id substring")},
        {"limit",integer("1..10000; default 50")},
        {"offset",integer("Matches to skip; default 0")}}),[](const auto &a){
        auto limit=mcp::args::integer_or(a,"limit",50),offset=mcp::args::integer_or(a,"offset",0);
        if(limit<1||limit>10000||offset<0)throw mcp::ToolError("limit must be 1..10000 and offset must be nonnegative");
        auto list=commands();auto filter=lower(mcp::args::str_or(a,"filter",""));mcp::json out=mcp::json::array();int64_t total=0;
        for(auto &c:list)if(filter.empty()||lower(c["path"].get<std::string>()).find(filter)!=std::string::npos||std::to_string(c["id"].get<unsigned>()).find(filter)!=std::string::npos){if(total>=offset&&out.size()<static_cast<size_t>(limit))out.push_back(c);++total;}
        return mcp::Result().json({{"commands",std::move(out)},{"total",total},{"offset",offset},{"truncated",total>offset&&total-offset>limit}});
    },true);
    add("command_run","Enabled command_list entry; id XOR path. Modal dialogs cancelled unless area-tool-handled.",object({{"id",integer("")},{"path",string("Exact; ' > ' or '/' separators")}}),[](const auto &a){
        if(a.contains("id")==a.contains("path"))throw mcp::ToolError("Provide exactly one of id or path");
        auto list=commands();int id=0;std::string selected_path;bool found=false;
        if(a.contains("id"))id=static_cast<int>(mcp::args::integer(a,"id"));
        auto wanted=a.contains("path")?normalize_path(mcp::args::str(a,"path")):"";
        for(auto &c:list)if((id&&c["id"].get<int>()==id)||(!wanted.empty()&&normalize_path(c["path"].get<std::string>())==wanted)){
            if(!c["enabled"].get<bool>())throw mcp::ToolError("Command is disabled: "+c["path"].get<std::string>());
            id=c["id"].get<int>();selected_path=c["path"].get<std::string>();found=true;break;
        }
        if(!found)throw mcp::ToolError("Command not found in the current menu; use command_list to find an available id/path");
        if(!hm::doc::send_command(id))throw mcp::ToolError("Hammer did not handle command "+std::to_string(id));
        return mcp::Result().json({{"id",id},{"path",selected_path},{"handled",true}});
    },false);
    add("messages_get","Captured messages/suppressed dialogs.",object({{"limit",integer("0..2048 recent; default 10")},{"clear",mcp::schema::boolean("Clear after read; default false")}}),[](const auto &a){auto limit=mcp::args::integer_or(a,"limit",10);if(limit<0||limit>2048)throw mcp::ToolError("limit must be from 0 to 2048");return mcp::Result().json({{"messages",automation::recent_messages(static_cast<size_t>(limit),mcp::args::boolean_or(a,"clear",false))}});},true);
}
}
HMCP_REGISTER_TOOLS(register_session_tools)
