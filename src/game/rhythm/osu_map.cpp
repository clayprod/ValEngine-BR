#include "game/rhythm/osu_map.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <span>
#include <sstream>

namespace {
    struct Level {
        const char* name;
        double gap, pace;  // least time between orbs (s), orbs per second
        float approach, size, perfect, late;
        double still, speed;  // the farthest jump = still + speed * time, in heights of the screen
    };
    constexpr Level kLevels[] = {
        {"easy", .45, 1.3, 1100, .1f, 90, 250, .12, .8}, {"normal", .30, 2.2, 900, .09f, 80, 220, .15, 1}, {"hard", .155, 3.4, 720, .08f, 65, 180, .18, 1.1},
        {"insane", .115, 5, 580, .07f, 55, 150, .22, 1.5}, {"extreme", .115, 7, 480, .062f, 45, 125, .28, 1.9}};
    constexpr double kLeastHold = .45, kMostHold = 2.4, kAfterHold = .22;  // s
    constexpr double kOffBeat = 14;  // ms
    constexpr double kStraight[] = {.25, .5, 1, 2, 4}, kTriplet[] = {1 / 3., 2 / 3., 1, 2, 4};  // parts of a beat

    std::string trimmed(std::string s) {
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
        size_t n = 0;
        while (n < s.size() && std::isspace(static_cast<unsigned char>(s[n]))) n++;
        return s.substr(n);
    }

    std::vector<std::string> split(const std::string& s, char by) {
        std::vector<std::string> all;
        std::istringstream in(s);
        for (std::string part; std::getline(in, part, by);) all.push_back(part);
        return all;
    }

    double number(const std::string& s) {
        const double v = std::strtod(s.c_str(), nullptr);
        return std::isfinite(v) ? v : 0;
    }

    std::string unquoted(const std::string& s) {
        std::string r;
        for (const char c : trimmed(s))
            if (c != '"') r += c;
        return r;
    }

    // Only what falls on the beat, in the finest division of it that is not faster than the gap: the pulse never fails.
    std::vector<OsuMap::Note> onBeat(const OsuMap& map, double gap, std::span<const double> family) {
        std::vector<OsuMap::Note> out;
        for (const OsuMap::Note& n : map.notes) {
            OsuMap::Beat beat = map.beats.front();
            for (const OsuMap::Beat& b : map.beats)
                if (b.from <= n.time * 1000 + 2) beat = b;
            const auto found = std::find_if(family.begin(), family.end(), [&](double p) { return p * beat.length >= gap * 1000 - 4; });
            const double step = found == family.end() ? 4 : *found, k = (n.time * 1000 - beat.from) / beat.length / step;
            if (std::fabs(k - std::round(k)) * step * beat.length > kOffBeat) continue;
            if (!out.empty() && n.time - out.back().time < gap * .96) continue;
            out.push_back(n);
        }
        return out;
    }

    double paceOf(const std::vector<OsuMap::Note>& notes) {
        return notes.empty() ? 0 : double(notes.size()) / std::max(1., notes.back().time - notes.front().time);
    }

    // A jump too long for its time gets shorter, and notes almost together make a chain.
    void place(const std::vector<OsuMap::Note>& notes, const Level& level, Beatmap& map) {
        double lastX = 0, lastY = 0, free = 0;  // free: when the one before ends
        for (size_t i = 0; i < notes.size(); i++) {
            const OsuMap::Note& n = notes[i];
            double x = .1 + n.x / 512 * .8, y = .12 + n.y / 384 * .76;
            if (i) {
                const double wait = n.time - free, dx = (x - lastX) * 16 / 9, dy = y - lastY, apart = std::hypot(dx, dy);
                double most = level.still + level.speed * wait;
                if (wait < .15) most = std::min(most, .11);
                if (apart > most) x = lastX + (x - lastX) * most / apart, y = lastY + (y - lastY) * most / apart;
            }
            lastX = x = std::clamp(x, .08, .92);
            lastY = y = std::clamp(y, .1, .9);
            double hold = std::min(n.hold, kMostHold);
            if (i + 1 < notes.size()) hold = std::min(hold, notes[i + 1].time - n.time - kAfterHold);
            if (hold < kLeastHold) hold = 0;
            free = n.time + hold;
            map.add({hold > 0 ? OrbType::Hold : OrbType::Tap, n.time, float(x), float(y), hold > 0 ? float(hold * 1000) : 1000});
        }
    }
}

bool readOsuMap(const std::string& text, OsuMap& map) {
    map = {};
    std::map<std::string, std::string> values;
    std::vector<std::pair<double, double>> speeds;  // of the sliders, from a time on
    std::vector<std::vector<std::string>> objects;
    std::string section;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        line = trimmed(line);
        if (line.empty() || line.starts_with("//")) continue;
        if (line[0] == '[' && line.back() == ']') {
            section = line.substr(1, line.size() - 2);
            continue;
        }
        if (section == "TimingPoints") {
            const auto c = split(line, ',');
            if (c.size() < 2) continue;
            const double t = number(c[0]), b = number(c[1]);
            if (b > 0) map.beats.push_back({t, b});
            speeds.push_back({t, b < 0 ? std::clamp(-100 / b, .1, 10.) : 1});
        } else if (section == "HitObjects") objects.push_back(split(line, ','));
        else if (section == "Events") {
            const auto c = split(line, ',');
            if (c.size() > 2 && trimmed(c[0]) == "0" && map.picture.empty()) map.picture = unquoted(c[2]);
        } else if (const size_t at = line.find(':'); at != std::string::npos) values[section + "." + trimmed(line.substr(0, at))] = trimmed(line.substr(at + 1));
    }
    if (const auto mode = values.find("General.Mode"); mode != values.end() && mode->second != "0") return false;
    if (map.beats.empty()) return false;
    const auto byTime = [](const auto& a, const auto& b) { return a.first < b.first; };
    std::stable_sort(map.beats.begin(), map.beats.end(), [](const OsuMap::Beat& a, const OsuMap::Beat& b) { return a.from < b.from; });
    std::stable_sort(speeds.begin(), speeds.end(), byTime);
    map.artist = values["Metadata.Artist"];
    map.title = values["Metadata.Title"];
    map.audio = unquoted(values["General.AudioFilename"]);
    const double multiplier = values.count("Difficulty.SliderMultiplier") ? std::max(.1, number(values["Difficulty.SliderMultiplier"])) : 1.4;
    for (const auto& c : objects) {
        if (c.size() < 4) continue;
        const double x = number(c[0]), y = number(c[1]), t = number(c[2]);
        const int kind = int(number(c[3]));
        if ((kind & 8) && c.size() > 5) {
            const double lasts = number(c[5]) - t;
            map.notes.push_back({t / 1000, 256, 192, lasts >= kLeastHold * 1000 ? lasts / 1000 : 0});
            continue;
        }
        double lasts = 0;
        if ((kind & 2) && c.size() > 7) {
            double speed = speeds.front().second, beat = map.beats.front().length;
            for (const auto& s : speeds)
                if (s.first <= t + 1) speed = s.second;
            for (const OsuMap::Beat& b : map.beats)
                if (b.from <= t + 1) beat = b.length;
            lasts = number(c[7]) * number(c[6]) / (multiplier * 100 * speed) * beat;
        }
        map.notes.push_back({t / 1000, x, y, lasts >= kLeastHold * 1000 ? lasts / 1000 : 0});
        if (lasts <= 0 || lasts >= kLeastHold * 1000) continue;
        // a short slider: each of its ends is on a beat
        const auto path = split(c[5], '|');
        const auto end = path.size() > 1 ? split(path.back(), ':') : std::vector<std::string>{};
        if (end.size() < 2) continue;
        const double dx = number(end[0]) - x, dy = number(end[1]) - y, apart = std::hypot(dx, dy), part = apart > 0 ? std::min(1., number(c[7]) / apart) : 0;
        const int times = std::clamp(int(number(c[6])), 1, 64);
        for (int k = 1; k <= times; k++)
            map.notes.push_back({(t + lasts * k / times) / 1000, k % 2 ? x + dx * part : x, k % 2 ? y + dy * part : y, 0});
    }
    std::erase_if(map.notes, [](const OsuMap::Note& n) { return n.time < 0; });
    std::stable_sort(map.notes.begin(), map.notes.end(), [](const OsuMap::Note& a, const OsuMap::Note& b) { return a.time < b.time; });
    return map.notes.size() > 20;
}

// Every whole beat stays; of what falls between them, only the one of every other beat.
static std::vector<OsuMap::Note> everyOther(const OsuMap& m, const std::vector<OsuMap::Note>& notes) {
    std::vector<OsuMap::Note> r;
    for (const OsuMap::Note& n : notes) {
        OsuMap::Beat beat = m.beats.front();
        for (const OsuMap::Beat& b : m.beats)
            if (b.from <= n.time * 1000 + 2) beat = b;
        const double k = (n.time * 1000 - beat.from) / beat.length;
        if (std::fabs(k - std::round(k)) < .15 || std::fmod(std::floor(k), 2) == 0) r.push_back(n);
    }
    return r;
}

std::vector<std::pair<std::string, Beatmap>> osuLevels(const std::vector<OsuMap>& maps) {
    constexpr size_t kNormal = 1, kHard = 2, kInsane = 3;
    struct Track { const OsuMap* from = nullptr; std::vector<OsuMap::Note> notes; };
    std::array<Track, std::size(kLevels)> tracks;
    for (size_t i = 0; i < tracks.size(); i++) {
        const Level& level = kLevels[i];
        // the difficulty of osu! that, on the beat, gets closest to the pace of the level
        auto& [from, notes] = tracks[i];
        for (const OsuMap& m : maps)
            for (const std::span<const double> family : {std::span<const double>(kStraight), std::span<const double>(kTriplet)}) {
                auto found = onBeat(m, level.gap, family);
                if (from && std::fabs(paceOf(found) - level.pace) >= std::fabs(paceOf(notes) - level.pace)) continue;
                from = &m;
                notes = std::move(found);
            }
    }
    // with a fast beat, the hard level has every note of the insane one: then it leaves some out, always on the beat
    if (Track& hard = tracks[kHard]; hard.from && double(hard.notes.size()) > .9 * double(tracks[kInsane].notes.size())) {
        auto fewer = everyOther(*hard.from, hard.notes);
        if (double(fewer.size()) > 1.1 * double(tracks[kNormal].notes.size())) hard.notes = std::move(fewer);
    }
    std::vector<std::pair<std::string, Beatmap>> all;
    for (size_t i = 0; i < tracks.size(); i++) {
        const Level& level = kLevels[i];
        const auto& [from, notes] = tracks[i];
        if (!from || notes.empty()) continue;
        Beatmap b;
        b.approach = level.approach;
        b.size = level.size;
        b.perfect = level.perfect;
        b.late = level.late;
        b.bpm = float(std::clamp(60000 / from->beats.front().length, 20., 400.));
        b.firstBeat = float(std::max(0., from->beats.front().from / 1000));
        b.division = 4;
        place(notes, level, b);
        all.push_back({level.name, std::move(b)});
    }
    return all;
}
