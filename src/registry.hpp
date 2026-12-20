// Loaded file order, including ESP-FE overrides. Never guess the user's load order.
Catalog catalog;
Network extraWorld;
unsigned extraID=0;
unsigned prefixOf(const RE::TESFile* file){
    if(!file||file->GetCompileIndex()==0xff)return ~0u;
    return file->IsLight()?0xfe000000u|(unsigned(file->GetSmallFileCompileIndex())<<12):
        (unsigned(file->GetCompileIndex())<<24);
}
void buildCatalog(){
    auto data=RE::TESDataHandler::GetSingleton();
    if(auto sw=data->LookupForm<RE::TESWorldSpace>(0x800,"Dragonborn.esm"))
        catalog.dragonborn=solstheim=sw->GetFormID();
    for(auto f:data->files){
        auto own=prefixOf(f);
        if(own==~0u||f->masterCount>255||(f->masterCount&&!f->masterPtrs))continue;
        try{
            auto name=std::filesystem::path(f->GetFilename());
            if(name.has_parent_path()||name.empty())continue;
            Plugin plugin{std::filesystem::path("Data")/name};
            for(unsigned i=0;i<f->masterCount;i++)plugin.slots.push_back(prefixOf(f->masterPtrs[i]));
            plugin.slots.push_back(own);
            catalog.add(std::move(plugin));
        }catch(const std::exception& e){spdlog::warn("catalog {}: {}",f->GetFilename(),e.what());}
    }
    spdlog::info("active plugins {} meshes {} world references {} WETrigger {}",catalog.sources.size(),catalog.meshes.size(),catalog.refs.size(),catalog.events.size());
    auto init=[](Network& n,unsigned world,const char* fallback,unsigned local){
        try{
            auto skipped=n.load(catalog,world);
            if(n.size()<5000)throw std::runtime_error("incomplete navigation");
            spdlog::info("world {:X}: {} triangles, skipped {} records",world,n.size(),skipped);
        }catch(const std::exception& e){
            spdlog::warn("world {:X}: {}, trying base game",world,e.what());
            n=Network{};
            try{n.load(fallback,local);}catch(...){n=Network{};}
        }
    };
    init(mainland,60,"Data/Skyrim.esm",60);
    if(solstheim)init(island,solstheim,"Data/Dragonborn.esm",0x02000800);
}
Network& graphFor(unsigned id){
    if(id==60)return mainland;
    if(id==solstheim)return island;
    if(extraID!=id){
        extraWorld=Network{};extraID=id;
        try{
            auto skipped=extraWorld.load(catalog,id);
            spdlog::info("custom world {:X}: {} triangles, skipped {}",id,extraWorld.size(),skipped);
        }catch(const std::exception& ex){
            extraWorld=Network{};
            spdlog::warn("custom world {:X}: {}",id,ex.what());
        }
    }
    return extraWorld;
}
