#include "game/ui/language.h"
#include "app/app.h"
#include "game/drills/practice.h"
#include <array>
#include "engine/core/safe_file.h"
#include <algorithm>
#include <fstream>
#include <random>
#include <span>
#include <sstream>

namespace {
    constexpr const char* kGroups[]{"All objectives", "1v1 duels", "Entry", "Clearing", "Post-plant",
        "Holding", "Crossfires", "Waves", "Retakes"};
    // In the language of the moment, for the list of a choice.
    std::vector<std::string> translated(std::span<const char* const> all) { 
        std::vector<std::string> names;
        for (const char* name : all) names.emplace_back(tr(name));
        return names;
    }
    const char* const tips[] = {
        "Stop before your first shot. Your opponent may change positions each round.",
        "Clear one corner at a time and take cover between duels.",
        "Clear each area in turn. Leave time to check the last angle.",
        "Protect the spike. Play for time and peek when you hear the defuse.",
        "Hold an angle and reset your crosshair after each kill. Try to beat your best streak.",
        "Use cover to fight one opponent at a time.",
        "Bots keep coming. Fall back behind cover when you reload.",
        "Retake the site and defuse the spike. Leave seven seconds for the defuse."
    };
    std::wstring wideName(const std::string& id) { return {id.begin(),id.end()}; }
    HudColor tint(unsigned rgb,float a=1) {
        return {float(rgb>>16)/255.f,float(rgb>>8&255)/255.f,float(rgb&255)/255.f,a};
    }
    HudColor colorOf(const std::string& id) {
        if (id=="A") return tint(0xffa5aa);
        if (id=="B") return tint(0xffd69a);
        return tint(0x93d9ff);
    }
    std::string detail(const DrillPlan& p) {
        std::string result;
        if (p.defense) result = p.spike ? std::to_string(p.enemies)+trPlural(" bot",size_t(p.enemies)) :
            std::to_string(p.atOnce)+tr(" at a time");
        else {
            auto [lo,hi]=p.bots();
            result = std::to_string(lo) + (lo==hi ? "" : "-"+std::to_string(hi)) + trPlural(" bot",size_t(hi));
        }
        return result+"   /   "+(p.spike ? std::to_string(int(p.spike->seconds))+" s" :
            p.defense ? tr("Endless") : std::to_string(p.seconds)+" s");
    }
    bool installed(const std::filesystem::path& data, const std::string& id) {
        std::error_code e;
        return std::filesystem::is_regular_file(data/(id+".map"),e);
    }
}

void App::loadRoutine() {
    if(program.routineRead)return;
    program.routineRead=true;
    const auto read=[&](std::istream& in) {
        std::string name;
        while(in >> name) {
            const auto* d=practiceFor(name);
            if(!d || d->group<0 || !installed(dataFolder,d->plan.map))continue;
            int idx=int(d-practices().data());
            auto& list=program.routine;
            if(std::find(list.begin(),list.end(),idx)==list.end())list.push_back(idx);
        }
    };
    if(test.on) {
        char buffer[4096]{};
        size_t length=0;
        if(!getenv_s(&length,buffer,"VAL_ROUTINE") && length>1) {
            std::istringstream testList(buffer);
            read(testList);
        }
        return;
    }
    std::ifstream file(drillsFolder()/"practice-session.txt");
    read(file);
}
void App::saveRoutine() {
    if(test.on) return;
    std::error_code e;
    const auto folder=drillsFolder();
    std::filesystem::create_directories(folder,e);
    const auto tmp=folder/"practice-session.txt.tmp";
    std::ofstream out(tmp);
    for(int i:program.routine) out<<practices()[size_t(i)].file.string()<<'\n';
    out.close();
    if(!out || !settleFile(tmp,folder/"practice-session.txt")) tellOfDrills(tr("Could not save your practice session."));
}
void App::launchPractice(int index) {
    const Practice& item=practices().at(size_t(index));
    if(!installed(dataFolder,item.plan.map)) return tellOfDrills(tr("This map is no longer available."));
    program.map=wideName(item.plan.map);
    program.side=item.plan.defense?Program::Side::Defense:Program::Side::Attack;
    if(level.name==program.map && takesDrills()) playDrill(item.file);
    else go(program.map,item.file);
}
void App::practiceSession() {
    const auto& list=program.routine;
    auto here=std::find_if(list.begin(),list.end(),[&](int i){return practices()[size_t(i)].file==drillFile;});
    if(here!=list.end() && list.size()>1) {
        size_t next=(size_t(here-list.begin())+1)%list.size();
        auto label=std::string(next?tr("NEXT DRILL"):tr("REPLAY SESSION"))+"   "+std::to_string(next+1)+" / "+std::to_string(list.size());
        if(kit.side(label.c_str(),MenuKit::Look::Green)) return launchPractice(list[next]);
        kit.tip(practices()[size_t(list[next])].plan.title.c_str());
    }
    if(kit.side(tr("DRILLS"))) {
        program.showPractice=true;
        go(L"Menu");
    }
}

void App::practicePage() {
    using M=MenuKit;
    using H=HudArt;
    auto& art=kit.art;
    const auto& all=practices();
    auto& queue=program.routine;
    auto& location=program.siteFilter;
    auto& goal=program.skillFilter;
    auto& side=program.sideFilter;
    static const std::array<std::string,4> sites{"","A","Mid","B"};
    static const char* const labels[]{"ALL AREAS","A SITE","MID","B SITE"};
    static const char* const areas[]{"A, Mid and B","Main, Tree and Heaven","Courtyard, Catwalk and Market","Main, Lane and Stairs"};
    if(!installed(dataFolder,"Ascent")) {
        art.text(H::Title,29,{76,162},"ASCENT",M::cream());
        art.text(H::Medium,16,{76,225},tr("Install Ascent to play these drills."),M::cream());
        return;
    }
    const bool compact=kit.width()<1650;
    const float margin=compact?43.f:76.f, left=compact?227.f:309.f, right=compact?331.f:415.f;
    const float x=margin+left+28, rx=kit.width()-margin-right, width=rx-x-28;
    art.text(H::Title,29,{margin,162},"ASCENT",M::cream());
    art.cover(art.find("mode:Ascent"),{margin,224},{left,190});
    for(size_t j=0;j<sites.size();++j) {
        const float y=428+float(j)*133;
        const auto top=ImVec2{margin,y}, dims=ImVec2{left,124};
        ImGui::PushID(int(j));
        if(kit.zone("zone",top,dims)) location=int(j);
        ImGui::PopID();
        const bool current=int(j)==location;
        const auto color=j?colorOf(sites[j]):M::green();
        art.rect(top,dims,M::dark(.67f));
        art.rect(top,dims,color.faded(current?.18f:kit.warm(.03f,.12f)));
        art.rect(top,{4,dims.y},color);
        if(current) kit.border(top,dims,color);
        art.text(H::Title,23,{margin+18,y+13},tr(labels[j]),M::cream());
        art.text(H::Regular,11,{margin+19,y+54},areas[j],M::cream(.85f));
        const auto count=std::count_if(all.begin(),all.end(),[&](const Practice& d){
            return !j || d.plan.site==sites[j];
        });
        art.text(H::Medium,11,{margin+19,y+85},std::to_string(count)+tr(" drills"),color);
    }

    art.text(H::Title,29,{x,162},tr("PRACTICE"),M::cream());
    const float choice=compact?228.f:260.f;
    // Mid has no plant sites. Keep objective IDs stable when the two spike drills are hidden.
    const std::vector<std::string> groups=translated(kGroups), midfield{
        groups[0],groups[1],groups[2],groups[3],groups[5],groups[6],groups[7]};
    const bool mid=sites[size_t(location)]=="Mid";
    if(mid && (goal==4 || goal==8)) goal=0;
    int selected=mid && goal>4 ? goal-1 : goal;
    if(kit.choice("skill",{x+width-choice,161},{choice,47},selected,mid?midfield:groups))
        goal=mid && selected>=4 ? selected+1 : selected;
    const auto roleNames=std::vector<std::string>{tr("Both sides"),tr("Attack"),tr("Defense")};
    if(kit.choice("side",{x,224},{compact?182.f:206.f,45},side,roleNames))goal=0;
    if(goal>0)side=0;
    std::vector<int> matches;
    for(size_t i=0;i<all.size();++i) {
        const auto& item=all[i];
        if(location && item.plan.site!=sites[size_t(location)])continue;
        if(side && item.plan.defense!=(side==2))continue;
        if(goal && item.group+1!=goal)continue;
        matches.push_back(int(i));
    }
    const std::string tally=std::to_string(matches.size())+tr(" available");
    art.text(H::Medium,12,{x+(compact?198.f:226.f),237},tally,M::cream(.7f));
    const auto area="drills_"+std::to_string(location)+"_"+std::to_string(side)+"_"+std::to_string(goal);
    kit.beginArea(area.c_str(),{x,288},{width,664});
    int toggled=-1, start=-1;
    float dy=0;
    for(int i:matches) {
        const Practice& item=all[size_t(i)];
        const DrillPlan& p=item.plan;
        float y=kit.areaTop()+dy;
        dy+=74;
        if(!kit.shows(y,69))continue;
        auto at=std::find(queue.begin(),queue.end(),i);
        const bool mark=at!=queue.end();
        ImGui::PushID(i);
        const float play=compact?77.f:99.f;
        if(kit.zone("pick",{x,y},{width-play-17,68}))toggled=i;
        kit.tip(tr(tips[item.group]));
        float bright=kit.warm();
        art.rect({x,y},{width-11,68},mark?M::green(.15f+.09f*bright):M::cream(.074f+.09f*bright));
        art.rect({x,y},{4,68},colorOf(p.site));
        const ImVec2 edge{x+16,y+18};
        art.rect(edge,{32,32},mark?M::green():M::cream(.065f));
        kit.border(edge,{32,32},mark?M::green():M::cream(.38f));
        kit.middle(H::Medium,14,{edge.x+16,edge.y+16},mark?std::to_string(at-queue.begin()+1):"+",mark?M::dark():M::cream());
        const float labelWidth=width-play-97;
        const auto desc=p.site+"   /   "+(p.defense?tr("Defense"):tr("Attack"))+"   /   "+groups[size_t(item.group+1)]+"   /   "+detail(p);
        art.text(H::Medium,14,{x+62,y+8},kit.shortened(H::Medium,14,p.title,labelWidth),M::cream());
        art.text(H::Regular,11,{x+62,y+37},kit.shortened(H::Regular,11,desc,labelWidth),M::cream(.75f));
        if(kit.button(tr("PLAY"),{x+width-play-20,y+13},{play,42}))start=i;
        ImGui::PopID();
    }
    kit.endArea(dy);
    if(toggled>=0) {
        if(!std::erase(queue,toggled))queue.push_back(toggled);
        saveRoutine();
    }
    art.rect({rx,156},{right,796},M::dark(.57f));
    art.rect({rx,156},{right,3},M::green());
    art.text(H::Title,27,{rx+20,177},tr("MY SESSION"),M::cream());
    art.text(H::Medium,12,{rx+right-55,190},std::to_string(queue.size()),M::green());
    const float bw=(right-50)/2;
    if(kit.button(tr("MIX 6"),{rx+20,234},{bw,44},M::Look::Plain,!matches.empty())) {
        std::mt19937 rng(std::random_device{}());
        std::shuffle(matches.begin(),matches.end(),rng);
        queue.clear();
        // Balance the zones first, then vary objectives and alternate sides.
        while(queue.size()<6 && !matches.empty()) {
            const auto score=[&](int i) {
                int value=0;
                for(int q:queue) {
                    const auto &a=all[size_t(i)],&b=all[size_t(q)];
                    value+=(a.plan.site==b.plan.site?32:0)+(a.group==b.group?3:0);
                    if(q==queue.back() && a.plan.site==b.plan.site)value+=6;
                    if(q==queue.back() && a.plan.defense==b.plan.defense)++value;
                }
                return value;
            };
            const auto best=std::min_element(matches.begin(),matches.end(),[&](int a,int b){return score(a)<score(b);});
            queue.push_back(*best);
            matches.erase(best);
        }
        saveRoutine();
    }
    kit.tip(tr("Replace your session with up to six drills matching the current filters."));
    if(kit.button(tr("CLEAR"),{rx+30+bw,234},{bw,44},M::Look::Plain,!queue.empty())) {
        queue.clear();
        saveRoutine();
    }
    if(queue.empty()) {
        kit.paragraph(H::Medium,15,{rx+23,330},right-46,tr("Use + to add drills in the order you want to play them."),M::cream(.94f));
        kit.paragraph(H::Regular,13,{rx+23,455},right-46,tr("Choose Mix 6 for a mix of areas and objectives, or Play to try a single drill."),M::cream(.72f));
    } else {
        kit.beginArea("ordered session",{rx+18,301},{right-36,463});
        int remove=-1;
        float pos=0;
        for(int i:queue) {
            const auto& item=all[size_t(i)];
            float y=kit.areaTop()+pos;
            int number=int(pos/66)+1;
            pos+=66;
            if(!kit.shows(y,62))continue;
            ImGui::PushID(1000+i);
            if(kit.zone("jump",{rx+18,y},{right-92,61})) start=i;
            art.rect({rx+18,y},{right-48,62},M::cream(.055f+kit.warm()*.1f));
            kit.middle(H::Medium,14,{rx+40,y+31},std::to_string(number),M::green());
            art.text(H::Medium,12,{rx+62,y+7},kit.shortened(H::Medium,12,item.plan.title,right-151),M::cream());
            art.text(H::Regular,11,{rx+62,y+33},item.plan.site+"  /  "+groups[size_t(item.group+1)],colorOf(item.plan.site));
            if(kit.button("X",{rx+right-73,y+13},{34,36}))remove=i;
            ImGui::PopID();
        }
        kit.endArea(pos);
        if(remove>=0){std::erase(queue,remove);saveRoutine();}
    }
    if(drillNoticeShows())kit.paragraph(H::Regular,12,{rx+20,784},right-40,drillNotice,M::red());
    else kit.paragraph(H::Regular,12,{rx+20,784},right-40,tr("Repeat each drill at your own pace. Press Esc and choose Next Drill to continue."),M::cream(.78f));
    if(kit.button(tr("START SESSION"),{rx+20,869},{right-40,62},M::Look::Green,!queue.empty()) && !queue.empty())start=queue.front();
    if(start>=0)launchPractice(start);
}
