#pragma once
#include "profile_files.h"
#include "ats_profile_welcome.h"
#include "dlc_filter.h"
#include <regex>
#include <sstream>
#include <algorithm>

namespace profileCatalog {
using live::Json;
// Only mounts made after the selected profile's final Active-mods declaration
// are authoritative. Earlier mount messages include Mod Manager previews.
inline Json fromLog(const std::string& log) {
    std::istringstream lines(log);std::string line,profile,path,map;
    Json mods=Json::array();int expected=-1;bool collecting=false;
    static const std::regex active(R"(\[mods\] Active ([0-9]+) mods )"),
        device(R"(\[fs\] device (.+) mounted to mod pool\.)"),
        mounted(R"(has been mounted\. \(package_name: (.*?), version: (.*?), source:)"),
        mapLine(R"(Map '(/map/[a-zA-Z0-9_-]+\.mbd)' loading started)");
    while(std::getline(lines,line)) {
        // Ignore incomplete trailing writes.
        if(lines.eof()&&!log.empty()&&log.back()!='\n')break;
        const auto selected=ats::selectedProfileFromLog(line+"\n");
        if(!selected.empty()){profile=selected;mods=Json::array();expected=-1;collecting=false;map.clear();path.clear();}
        std::smatch m;
        if(std::regex_search(line,m,active)){expected=std::stoi(m[1]);mods=Json::array();map.clear();collecting=true;path.clear();}
        if(collecting&&std::regex_search(line,m,device))path=m[1];
        if(collecting&&std::regex_search(line,m,mounted)) {
            if(path.empty())return Json::object();
            mods.push_back({{"package",m[1].str()},{"version",m[2].str()},{"path",path}});path.clear();
        }
        if(std::regex_search(line,m,mapLine)){map=m[1];collecting=false;}
    }
    if(profile.empty()||map.empty()||expected<0||static_cast<size_t>(expected)!=mods.size())return Json::object();
    return {{"profile",profile},{"map",map},{"mods",mods},{"dlcs",ats::mountedDlcs(log)}};
}
inline std::string stamp(const live::fs::path& path) {
    if(!live::fs::exists(path))throw std::runtime_error("Enabled map/mod file is unavailable: "+path.u8string());
    if(!live::fs::is_directory(path))return std::to_string(live::fs::file_size(path))+":"+std::to_string(live::fs::last_write_time(path).time_since_epoch().count());
    std::vector<std::string> entries;
    for(const auto* folder:{"def","map"})if(live::fs::is_directory(path/folder))for(const auto& file:live::fs::recursive_directory_iterator(path/folder))if(file.is_regular_file()) {
        const auto ext=file.path().extension().u8string();
        if(ext==".sii"||ext==".sui"||ext==".base"||ext==".mbd")entries.push_back(file.path().lexically_relative(path).u8string()+":"+std::to_string(file.file_size())+":"+std::to_string(file.last_write_time().time_since_epoch().count()));
    }
    std::sort(entries.begin(),entries.end());uint64_t hash=14695981039346656037ULL;
    for(const auto& entry:entries){for(unsigned char c:entry){hash^=c;hash*=1099511628211ULL;}hash^=0;hash*=1099511628211ULL;}
    return std::to_string(hash);
}
inline bool matches(const Json& database,const Json& context) {
    return !context.empty()&&database.value("builder_format",0)==1&&database.value("source_context",Json::object())==context;
}
}
