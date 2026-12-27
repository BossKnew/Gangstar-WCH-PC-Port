#pragma once
namespace population {
// libsanangeles.so 3.1.2, SpawnPoint::s_carSpawnCst / s_civSpawnCst.
// [type, cap, retryMin, retryMax, cooldownMin, cooldownMax, ...distances]
static constexpr U car=0x4a24a4, civ=0x4a24cc;
static constexpr U models=0x4a5970, lengths=0x4a5974, configs=0x4a5978;
static constexpr U pool=0x4a556c, poolSize=256;
// Only explicit baseline replays need the exact pre-menu allocation plan.
static bool stockPoolComparison=false;
static array<U,poolSize> reserves{};
static U configure(U address,U type,float scale){
    // Always start from the APK data image, including when restoring 1x.
    U base[6];
    memcpy(base,armImage+address,sizeof base);
    if(base[0]!=type || !WorldSettings::validDensity(scale))fail("Invalid spawn settings");
    w(address+4)=U(lroundf(base[1]*scale));
    for(U i=2;i<6;i++)w(address+4*i)=U(lroundf(base[i]/scale));
    return w(address+4)-base[1];
}
static void apply(const WorldSettings& settings){
    U extraCars=configure(car,3,settings.traffic);
    U extraPeople=configure(civ,5,settings.pedestrians);
    // canSpawn rejects totals strictly greater than 20. Preserve the
    // existing headroom for parked cars and prisoners at all densities.
    w(spawnThreshold)=20+extraCars+extraPeople;
    report("Density traffic=%.9g pedestrians=%.9g caps=%u/%u shared=%u",
           settings.traffic,settings.pedestrians,w(car+4),w(civ+4),w(spawnThreshold)+1);
}
static void preparePool(U plan){
    reserves.fill(0);
    // The original plan has one instance per ordinary model. Work from
    // the loaded spawn lists, since several districts share the same IDs.
    if(!w(lengths) || !w(models) || !w(configs))return;
    U original=0;
    array<U,poolSize> copies{};
    // A saved 1x setting still needs reserves to switch to 4x while paused.
    const U amount=stockPoolComparison?1u:U(WorldSettings::maxDensity);
    for(U i=0;i<poolSize;i++){
        original+=w(plan+4*i);
        U n=ram[w(lengths)+i];
        if(!n)continue;
        U table=w(w(models)+4*i);
        U cfg=w(w(configs)+4*i);
        if(cfg!=car && cfg!=civ)continue;
        for(U j=0;j<n;j++){
            U id=ram[table+j];
            // Preserve special reserves (police car and officers) and
            // never introduce a model absent from the game's own plan.
            if(w(plan+4*id)==1)copies[id]=max(copies[id],amount);
        }
    }
    U total=original;
    // Fill one layer at a time, without exceeding s_spawnPool[256].
    for(U layer=2;layer<=WorldSettings::maxDensity;layer++){
        for(U i=0;i<poolSize && total<poolSize;i++){
            if(copies[i]<layer)continue;
            ++w(plan+4*i);
            ++reserves[i];
            ++total;
        }
    }
    report("Spawn pool original=%u planned=%u capacity=%u",original,total,poolSize);
}
// getSpawnObject has found the first free instance. At 1x, leave the
// extra copies idle so a busy model fails the same requests as in 3.1.2.
// Count free instances, not slots: releaseSpawnObject reorders the pool.
static bool canTake(U model,U slot){
    if(worldSettings.traffic!=1 || worldSettings.pedestrians!=1 ||
       model>=poolSize || !reserves[model])return true;
    U needed=reserves[model];
    for(U i=slot+1;i<poolSize;++i){
        U object=w(pool+4*i);
        // LevelObject::GetMetatype caches the model byte at +0x44.
        if(object && ram[object+0x44]==model && --needed==0)return true;
    }
    return false;
}
// Test runs only. Read the same counters as canSpawn, not scene draws.
static void sample(FILE* csv){
    U manager=w(guest::objectManager); // GameObjectManager::s_gom
    auto valid=[](U p,U bytes){return p>=0x1000010 && p<=heapEnd-bytes && w(p-8)==0x47574348;};
    U counts=valid(manager,0x41c)?w(manager+0x418):0;
    if(!valid(counts,0x48))fputs(",,,,",csv);
    else fprintf(csv,",%d,%d,%d,%d",int(w(counts+3*4)),int(w(counts+5*4)),
                 int(w(counts+11*4)),int(w(counts+16*4)));
}
}
