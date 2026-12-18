#pragma once
#include <windows.h>
#include <filesystem>
#include <stdexcept>

// One preference per game, shared by the UI and that game's existing IPC folder.
namespace garageSettings {
inline bool enabled(const std::filesystem::path& folder) {
    if(folder.empty())return false;
    return GetPrivateProfileIntW(L"GarageRepairs",L"Enabled",1,(folder/L"garage_repairs.ini").c_str())==1;
}
inline void save(const std::filesystem::path& folder,bool value) {
    if(folder.empty())throw std::runtime_error("Cannot locate garage repair settings.");
    std::filesystem::create_directories(folder);
    if(!WritePrivateProfileStringW(L"GarageRepairs",L"Enabled",value?L"1":L"0",(folder/L"garage_repairs.ini").c_str())||enabled(folder)!=value)
        throw std::runtime_error("Could not save the garage repair setting.");
}
}
