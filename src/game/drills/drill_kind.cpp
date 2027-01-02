#include "game/drills/drill_kind.h"
#include "game/ui/language.h"
#include <algorithm>
#include <cctype>
#include <string_view>

namespace {
    std::string lower(std::string s) {
        for (char& c : s)
            if (c >= 'A' && c <= 'Z') c = char(c + 32);  // the other letters of UTF-8 stay as they are
        return s;
    }

    // Takes a word out of the title, wherever it is.
    bool drop(std::string& title, std::string_view word) {
        const size_t at = lower(title).find(word);
        if (at == std::string::npos) return false;
        title.erase(at, word.size());
        return true;
    }

    void trim(std::string& s) {
        while (!s.empty() && (s.back() == ' ' || s.back() == ',' || s.back() == '-')) s.pop_back();
        while (!s.empty() && (s.front() == ' ' || s.front() == ',' || s.front() == '-')) s.erase(s.begin());
        if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = char(s[0] - 32);
    }

    struct Start {
        std::string_view words;
        DrillGoal goal;
        DrillKind::Group group;
    };
    constexpr Start kStarts[]{
        {"route ", DrillGoal::PreAim, DrillKind::Route},
        {"common places", DrillGoal::PreAim, DrillKind::MostUsed}, {"comuns ", DrillGoal::PreAim, DrillKind::MostUsed},
        {"completo pre-aim", DrillGoal::PreAim, DrillKind::FullClear}, {"pre-aim from", DrillGoal::PreAim, DrillKind::FullClear},
        {"off angles", DrillGoal::PreAim, DrillKind::OffAngles},
        {"rare corners", DrillGoal::PreAim, DrillKind::RareCorners}, {"cantos raros", DrillGoal::PreAim, DrillKind::RareCorners},
        {"region ", DrillGoal::PreAim, DrillKind::OneArea}, {"regiao ", DrillGoal::PreAim, DrillKind::OneArea},
        {"retake ", DrillGoal::Retake, DrillKind::Retakes},
        {"aim - ", DrillGoal::Aim, DrillKind::AimWork}, {"mira ", DrillGoal::Aim, DrillKind::AimWork},
        {"oa ", DrillGoal::PreAim, DrillKind::Community}};

    std::string aimName(const std::string& title) {
        const std::string t = lower(title);
        const auto has = [&](std::string_view a, std::string_view b) { return t.find(a) != std::string::npos || t.find(b) != std::string::npos; };
        if (has("crossing", "cruzando")) return tr("Target crossing from side to side");
        if (has("microflick", "microflick")) return tr("Microflicks, one at a time");
        if (has("sidestep", "parar e atirar")) return tr("Sidestep, stop and shoot");
        if (has("switching", "troca de alvos")) return tr("Switching between 3 targets");
        return title;
    }

    // "1v3 from B Site", "pelo A Main"
    std::string placed(const std::string& text) {
        const std::string t = lower(text);
        for (const std::string_view word : {"from ", "pelo "}) {
            const size_t at = t.find(word);
            if (at == std::string::npos) continue;
            const std::string place = text.substr(at + word.size());
            if (at == 0) return tr("From ") + place;
            return text.substr(0, at - 1) + tr(" from ") + place;
        }
        return text;
    }
}

DrillKind kindOf(const std::string& title, bool defense) {
    const std::string t = lower(title);
    for (const Start& s : kStarts) {
        if (!t.starts_with(s.words)) continue;
        DrillKind k{s.goal, s.group, title.substr(s.words.ends_with("from") ? s.words.size() - 4 : s.words.size())};
        trim(k.label);
        if (s.group == DrillKind::AimWork) k.label = aimName(k.label);
        else if (s.group == DrillKind::Community) {
            const bool holds = drop(k.label, "(segurar)") || drop(k.label, "(hold)") || defense || t.find("hold") != std::string::npos;
            if (t.find("retake") != std::string::npos) k.goal = DrillGoal::Retake;
            else if (holds) k.goal = DrillGoal::Hold;
            else if (drop(k.label, "pre-aim") || drop(k.label, "pre aim")) {}
            trim(k.label);
        } else k.label = placed(k.label);
        // a title that is only the name of the group stays whole
        if (k.label.empty()) k.label = title;
        else if (k.label[0] >= 'a' && k.label[0] <= 'z') k.label[0] = char(k.label[0] - 32);
        return k;
    }
    return {DrillGoal::Own, DrillKind::Yours, title};
}

DrillKind kindOfPractice(int group, const std::string& title) {
    if (group == -2) return {DrillGoal::Hold, DrillKind::Waves, title};
    static constexpr std::pair<DrillGoal, DrillKind::Group> kinds[]{{DrillGoal::Aim, DrillKind::Duels}, {DrillGoal::PreAim, DrillKind::Entry},
        {DrillGoal::PreAim, DrillKind::Clearing}, {DrillGoal::Retake, DrillKind::PostPlant}, {DrillGoal::Hold, DrillKind::Holding},
        {DrillGoal::Hold, DrillKind::Crossfires}, {DrillGoal::Hold, DrillKind::Waves}, {DrillGoal::Retake, DrillKind::Retakes}};
    if (group < 0 || group >= int(std::size(kinds))) return {DrillGoal::Hold, DrillKind::MostHeld, title};
    return {kinds[group].first, kinds[group].second, title};
}

const char* groupName(DrillKind::Group group) {
    static constexpr const char* names[]{trLater("WHOLE ROUTE"), trLater("MOST USED SPOTS"), trLater("FULL CLEAR"), trLater("OFF ANGLES"), trLater("RARE CORNERS"),
        trLater("ONE AREA"), trLater("ENTRY"), trLater("CLEARING"), trLater("MOST HELD ANGLES"), trLater("HOLDING"),
        trLater("CROSSFIRES"), trLater("WAVES"), trLater("RETAKE"), trLater("POST-PLANT"), trLater("OTHER DRILLS"), trLater("AIM WORK"), trLater("1V1 DUELS"), trLater("YOUR DRILLS")};
    return names[group];
}

const char* goalName(DrillGoal goal) {
    static constexpr const char* names[]{trLater("PRE-AIM"), trLater("HOLD ANGLES"), trLater("RETAKE"), trLater("AIM"), trLater("YOURS")};
    return names[int(goal)];
}
