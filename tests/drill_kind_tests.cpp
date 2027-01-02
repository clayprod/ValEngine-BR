// Where each drill goes in the menu. With folders, also says what is in them: drill_kind_tests <folder>...
#include "game/drills/drill_plan.h"
#include "game/drills/practice.h"
#include <cstdio>
#include <map>
static int failures = 0;

static void goes(const char* title, bool defense, DrillGoal goal, DrillKind::Group group, const char* label) {
    const DrillKind k = kindOf(title, defense);
    const bool ok = k.goal == goal && k.group == group && k.label == label;
    std::printf("%s %s -> %s / %s / %s\n", ok ? "ok   " : "FAIL", title, goalName(k.goal), groupName(k.group), k.label.c_str());
    failures += !ok;
}

int main(int argc, char** argv) {
    using G = DrillGoal;
    using K = DrillKind;
    goes("Route from A Lobby to A Site", false, G::PreAim, K::Route, "From A Lobby to A Site");
    goes("Common places from A Main", false, G::PreAim, K::MostUsed, "From A Main");
    goes("COMUNS pelo A Main", false, G::PreAim, K::MostUsed, "From A Main");
    goes("Pre-aim from B Boat House", false, G::PreAim, K::FullClear, "From B Boat House");
    goes("COMPLETO pre-aim pelo Mid Top", false, G::PreAim, K::FullClear, "From Mid Top");
    goes("OFF ANGLES pelo C Lobby", false, G::PreAim, K::OffAngles, "From C Lobby");
    goes("Rare corners from A Main", false, G::PreAim, K::RareCorners, "From A Main");
    goes("Region - A Main", false, G::PreAim, K::OneArea, "A Main");
    goes("REGIAO Mid Top", false, G::PreAim, K::OneArea, "Mid Top");
    goes("Retake 1v3 from B Site", true, G::Retake, K::Retakes, "1v3 from B Site");
    goes("RETAKE 1v4 pelo A Link", true, G::Retake, K::Retakes, "1v4 from A Link");
    goes("Aim - microflicks, one at a time", true, G::Aim, K::AimWork, "Microflicks, one at a time");
    goes("MIRA troca de alvos, 3 de uma vez", false, G::Aim, K::AimWork, "Switching between 3 targets");
    goes("OA A Long attack, pre-aim", false, G::PreAim, K::Community, "A Long attack");
    goes("OA Hold site B (segurar)", true, G::Hold, K::Community, "Hold site B");
    goes("OA B retake from CT, pre-aim", false, G::Retake, K::Community, "B retake from CT, pre-aim");
    goes("My corner", false, G::Own, K::Yours, "My corner");
    goes("New drill", true, G::Own, K::Yours, "New drill");
    for (const auto* book : {&practices(), &holds()})
        for (const Practice& p : *book) {
            const SavedDrill d = p.summary();
            if (d.kind.goal == G::Own || d.kind.label != p.plan.title) failures++, std::printf("FAIL %s\n", p.plan.title.c_str());
        }
    for (int i = 1; i < argc; i++) {
        std::map<std::string, int> many;
        for (const auto& f : std::filesystem::directory_iterator(argv[i])) {
            DrillPlan p;
            if (f.path().extension() != L".drill" || !loadPlan(p, f.path())) continue;
            const DrillKind k = kindOf(p.title, p.defense);
            many[std::string(goalName(k.goal)) + " / " + groupName(k.group)]++;
            if (k.goal == G::Own) std::printf("yours: %s\n", p.title.c_str());
        }
        for (const auto& [name, n] : many) std::printf("%4d %s\n", n, name.c_str());
    }
    std::printf("%s\n", failures ? "FAILED" : "all good");
    return failures != 0;
}
