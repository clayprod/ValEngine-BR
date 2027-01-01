// Pass an installed Ascent.map to also check collisions and navigation on that version.
#include "game/drills/practice.h"
#include "game/drills/drill_code.h"
#include "game/drills/spike_routes.h"
#include "game/drills/attack_drill.h"
#include "game/drills/defense_drill.h"
#include "game/maps/ways.h"
#include "game/spike/spike.h"
#include <array>
#include "engine/assets/map_file.h"
#include <algorithm>
#include <cstdio>
#include <cmath>
#include <set>
#include <stdexcept>

namespace {
    int checked=0, starts=0, routes=0, openings=0, spikes=0, total=0;
    void check(bool condition, const char* what) {
        if (!condition) throw std::runtime_error(what);
    }
    void inspect(const std::string& id, const World& world, Vec3 root) {
        auto ways=std::make_shared<Ways>();
        ways->find(world,{root});
        std::set<int> distinct;
        for (const Practice& item : practices()) {
            const DrillPlan& p=item.plan;
            if(p.map!=id) continue;
            try {
                auto ground=[&](Vec3 v) {
                    const auto h=world.raycast(v+Vec3{0,0,6},v-Vec3{0,0,6},true);
                    check(h.found && h.n.z>.7f,"missing floor");
                    check(world.deeper(v+Vec3{0,0,1},42,196).background<=1,"spawn obstructed");
                    check(ways->nearest(v)>=0,"not on walking mesh");
                };
                auto segment=[&](Vec3 from, Vec3 to){
                    int pieces=int(std::ceil(std::sqrt(dot(to-from,to-from))/18));
                    float z=from.z;
                    for(int i=1;i<=pieces;++i) {
                        auto v=from+(to-from)*(float(i)/pieces);
                        v.z=z;
                        const auto h=world.raycast(v+Vec3{0,0,43},v-Vec3{0,0,45},true);
                        check(h.found && h.n.z>.70f,"step too high");
                        v.z=z+=43-h.t*88;
                        check(world.deeper(v+Vec3{0,0,45},42,151).background<=1,"path clips wall");
                    }
                    check(std::abs(z-to.z)<45,"unreachable end");
                };
                const int start=ways->nearest(p.start);
                check(distinct.insert(start).second,"reused spawn");
                ground(p.start);
                ++starts;
                std::vector<Vec3> wanted;
                int visible=0;
                for (const auto& s:p.spots) {
                    ground(s.pos);
                    if (world.sees(s.pos+Vec3{0,0,162},p.start+Vec3{0,0,162})) ++visible;
                    if(p.defense) {
                        check(!s.path.empty(),"missing approach");
                        auto at=s.pos;
                        for(auto v:s.path) {
                            segment(at,v);
                            at=v;
                        }
                        ground(at);
                        if (!p.spike) check(world.sees(at+Vec3{0,0,162},p.start+Vec3{0,0,162}),"blind path");
                        ++routes;
                    } else {
                        check(!ways->route(start,ways->nearest(s.pos),8000).empty(),"isolated opponent");
                        if(s.opens){
                            ground(*s.opens);
                            segment(s.pos,*s.opens);
                            ++openings;
                        }
                    }
                    wanted.push_back(p.defense?s.looksFrom():s.pos);
                    ++total;
                }
                check(!p.defense || !visible,"visible enemy spawn");
                check(item.group==0 || visible<=1,"multiple exposed opponents");
                if(p.spike) {
                    ground(p.spike->pos);
                    check(!ways->route(start,ways->nearest(p.spike->pos),9000).empty(),"isolated spike");
                    SpikeRoutes sr;
                    sr.find(world,p.spike->pos,wanted);
                    for(auto v:wanted) check(sr.length(v)>=0,"missing spike route");
                    ++spikes;
                }
                std::unique_ptr<Drill> d;
                if(p.defense) d=std::make_unique<DefenseDrill>(p,world,ways);
                else d=std::make_unique<AttackDrill>(p,world,ways);
                for(unsigned seed=1;seed<=12;seed++) {
                    d->reset(seed);
                    if(p.defense) check(d->remaining()==(p.spike?p.enemies:-1),"defense rules");
                    else check(d->remaining()>=p.bots().first && d->remaining()<=p.bots().second,"attack rules");
                }
            } catch (const std::exception& e) {
                std::printf("FAIL %s / %s / %s\n",id.c_str(),item.file.string().c_str(),e.what());
                ++checked;
            }
        }
        check(distinct.size()==96,"missing plan");
        std::printf("%s: %zu distinct starts\n",id.c_str(),distinct.size());
    }
}

int wmain(int argc, wchar_t** argv) try {
    check(practices().size()==96,"book size");
    std::set<std::filesystem::path> files;
    std::set<std::string> titles;
    std::array<int,8> groups{};
    int a=0, b=0, mid=0, defense=0;
    const BombSite siteA{"Ascent","A",{5100,-7800,500},{7100,-6600,600}};
    const BombSite siteB{"Ascent","B",{-4000,-8700,-100},{-2300,-6850,-25}};
    for(const Practice& entry:practices()) {
        DrillPlan p;
        check(files.insert(entry.file).second,"duplicate");
        check(readPlayable(p,entry.file) && p.spots.size()>=4,"preset not playable");
        check(!p.title.empty() && titles.insert(p.title).second, "missing or duplicate preset title");
        check(p.map=="Ascent","expected Ascent");
        ++groups.at(entry.group);
        if(p.site=="A") ++a;
        else if(p.site=="B") ++b;
        else if(p.site=="Mid") ++mid;
        else check(false,"unknown site");
        if(p.defense) ++defense;
        if(p.spike) check((p.site=="A" && siteA.holds(p.spike->pos)) ||
            (p.site=="B" && siteB.holds(p.spike->pos)),"invalid plant");
        check(p.defense==(entry.group>=4),"wrong side");
        check(p.spike.has_value()==(entry.group==3||entry.group==7),"wrong objective");
        std::string why;
        auto code=writeDrillCode(p);
        const auto title = p.title;
        check(readDrillCode(code,p,why) && p.title==title && writeDrillCode(p)==code,"round-trip mismatch");
    }
    for(int count:groups) check(count==12,"uneven objective count");
    check(a==32 && b==32 && mid==32 && defense==48,"zone or side count");
    if(argc>1) {
        MapCpu m;
        std::string why;
        check(loadMap(argv[1],m,why) && !m.spawnPoints.empty(),"Ascent not loaded");
        inspect("Ascent",m.collision,m.spawnPoints.front().pos);
    }
    std::printf("%d starts, %d positions, %d paths, %d swings, %d spikes. %d failed.\n",starts,total,routes,openings,spikes,checked);
    return checked>0 ? 1:0;
} catch(const std::exception& e) {
    std::puts(e.what());
    return 2;
}
