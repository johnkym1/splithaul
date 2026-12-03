#include "profile_catalog_context.h"
#include "ats_catalog.h"
#include <iostream>
#include <fstream>
static unsigned checks=0;
static void check(bool ok,const char* message){++checks;if(!ok)throw std::runtime_error(message);}
int main(int argc,char** argv) {
    try {
        const std::string preview="0 : New profile selected: 'Old'\n0 : [mods] Active 1 mods (local: 1, workshop: 0)\n0 : [fs] device C:/wrong.scs mounted to mod pool.\n0 : [mod_package_manager] Mod \"Wrong\" has been mounted. (package_name: Wrong, version: 1, source: User mods)\n0 : Map '/map/europe.mbd' loading started ....\n";
        const std::string selected="1 : New profile selected: 'Australia'\n";
        const std::string active="1 : [mods] Active 1 mods (local: 1, workshop: 0)\n1 : [fs] device C:/Australia.scs mounted to mod pool.\n1 : [mod_package_manager] Mod \"Australia\" has been mounted. (package_name: Australia, version: 2, source: User mods)\n1 : Map '/map/aus.mbd' loading started ....\n";
        check(profileCatalog::fromLog(preview+selected).empty(),"Previous profile map leaked during loading");
        const auto context=profileCatalog::fromLog(preview+selected+active);
        check(context.at("mods").size()==1&&context.at("mods")[0].at("package")=="Australia","Preview mods leaked into active list");
        check(context.at("profile")=="Australia"&&context.at("map")=="/map/aus.mbd","Wrong profile/map");
        check(profileCatalog::fromLog(preview+selected+active.substr(0,active.size()-1)).empty(),"Partial map line accepted");
        const live::Json database={{"builder_format",1},{"source_context",context}};
        check(profileCatalog::matches(database,context),"Matching cache rejected");
        auto changed=context;changed["profile"]="Europe";check(!profileCatalog::matches(database,changed),"Profile isolation failed");
        changed=context;changed["mods"][0]["version"]="3";check(!profileCatalog::matches(database,changed),"Mod changes did not invalidate cache");
        changed=context;changed["map"]="/map/europe.mbd";check(!profileCatalog::matches(database,changed),"Map changes did not invalidate cache");
        if(argc==2) {
            dispatchGame::select(true);const auto root=live::fs::u8path(argv[1]);
            const auto result=live::readJson(root/"tools/catalog-build/australia-result.json");
            ats::Catalog catalog(result.at("database"),ats::Catalog::FromSnapshot{});
            check(catalog.locations.size()==25&&catalog.positions.size()==25,"Australia catalogue has incomplete cities/coordinates");
            check(!catalog.locations.count("london")&&!catalog.locations.count("berlin"),"European depots leaked into Australia");
            unsigned routes=0;
            for(const auto& city:catalog.sourceCities("curtainside"))for(const auto& depot:catalog.companies(city.id,"curtainside","",true))for(const auto& cargo:catalog.cargoes(depot.id,"curtainside"))for(const auto& target:catalog.destinationCities(cargo.id))if(target.id!=city.id){const auto companies=catalog.companies(target.id,"curtainside",cargo.id,false);if(!companies.empty()&&catalog.valid({cargo.id,city.id,depot.id,target.id,companies[0].id},"curtainside")){++routes;break;}}
            check(routes>0,"Imported Australia data produced no valid dispatch routes");
        }
        std::cout<<"PASS: "<<checks<<" profile catalogue checks\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
