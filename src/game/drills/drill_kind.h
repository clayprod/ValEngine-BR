// What a drill trains, and how it is called in the menu: both come from its title, so a drill made or shared by anyone finds its place.
#pragma once
#include <string>

enum class DrillGoal { PreAim, Hold, Retake, Aim, Own };
inline constexpr int kDrillGoals = 5;

struct DrillKind {
    // In the order of the menu. Name: see groupName
    enum Group { Route, MostUsed, FullClear, OffAngles, RareCorners, OneArea, Entry, Clearing, MostHeld, Holding, Crossfires, Waves,
        Retakes, PostPlant, Community, AimWork, Duels, Yours };
    DrillGoal goal = DrillGoal::Own;
    Group group = Yours;
    std::string label;  // what the group does not say already, in the language of the interface: "From A Main"
};

DrillKind kindOf(const std::string& title, bool defense);  // of one in a file, in English or in the Portuguese of the older packs
DrillKind kindOfPractice(int group, const std::string& title);  // as in Practice
const char* groupName(DrillKind::Group group);  // in English
const char* goalName(DrillGoal goal);
