#include "app/rhythm/osu_import.h"
#include "game/rhythm/osu_map.h"
#include <windows.h>
#include <algorithm>
#include <fstream>
#include <iterator>
#include <vector>

namespace fs = std::filesystem;

namespace {
    // tar.exe comes with Windows, opens .zip and refuses entries that go out of the folder. It only receives a plain name.
    bool unpack(const fs::path& folder, const wchar_t* name) {
        wchar_t system[MAX_PATH];
        if (!GetSystemDirectoryW(system, MAX_PATH)) return false;
        const fs::path tar = fs::path(system) / L"tar.exe";
        std::wstring command = L"\"" + tar.wstring() + L"\" -xf " + name;
        STARTUPINFOW si{};
        si.cb = sizeof si;
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(tar.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, folder.c_str(), &si, &pi)) return false;
        CloseHandle(pi.hThread);
        if (WaitForSingleObject(pi.hProcess, 60 * 1000) != WAIT_OBJECT_0) TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hProcess);
        return true;  // one entry with a strange name does not spoil the others: what matters is what came out
    }

    // A name for the folder, without what Windows does not accept.
    std::wstring plain(const std::string& title) {
        std::wstring name;
        for (const wchar_t c : pathOf(title).wstring())
            if (c >= 32 && !wcschr(L"<>:\"/\\|?*", c)) name += c;
        name = name.substr(0, 80);
        while (!name.empty() && (name.back() == L' ' || name.back() == L'.')) name.pop_back();
        while (!name.empty() && name.front() == L' ') name.erase(0, 1);
        return name.empty() ? L"song" : name;
    }

    OsuImport convert(const fs::path& from, const fs::path& beatmaps) {
        OsuImport r;
        std::vector<OsuMap> maps;
        std::error_code e;
        std::vector<fs::path> files;
        for (fs::directory_iterator f(from, e), end; !e && f != end; f.increment(e))
            if (_wcsicmp(f->path().extension().c_str(), L".osu") == 0) files.push_back(f->path());
        std::sort(files.begin(), files.end());
        for (const fs::path& f : files) {
            std::ifstream in(f, std::ios::binary);
            OsuMap m;
            if (readOsuMap({std::istreambuf_iterator<char>(in), {}}, m)) maps.push_back(std::move(m));
        }
        if (maps.empty()) return r.error = "it has no beatmap of the osu! mode", r;
        // only what is inside the package
        const fs::path sound = from / pathOf(maps[0].audio).relative_path().lexically_normal();
        if (maps[0].audio.empty() || maps[0].audio.find("..") != std::string::npos || !fs::is_regular_file(sound, e)) return r.error = "its sound was not found", r;
        r.title = maps[0].artist.empty() ? maps[0].title : maps[0].artist + " - " + maps[0].title;
        const std::wstring name = plain(r.title);
        const fs::path home = r.folder = beatmaps / name;
        fs::path to = home / name;
        to += sound.extension();
        fs::create_directories(home, e);
        fs::copy_file(sound, to, fs::copy_options::overwrite_existing, e);
        if (e) return r.error = "its sound could not be saved", r;
        for (auto& [level, map] : osuLevels(maps)) {
            map.title = r.title + " (" + level + ")";
            map.video = to;
            if (saveBeatmap(home / (name + L" (" + pathOf(level).wstring() + L").beatmap"), map)) r.levels++;
        }
        if (!r.levels) r.error = "the beatmaps could not be saved";
        return r;
    }
}

OsuImport importOsz(const fs::path& file, const fs::path& beatmaps) {
    std::error_code e;
    const fs::path temp = fs::temp_directory_path(e) / (L"ValEngine-osu-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    fs::create_directories(temp, e);
    fs::copy_file(file, temp / L"package.zip", e);
    OsuImport r;
    if (e || !unpack(temp, L"package.zip")) r.error = "it could not be opened";
    else r = convert(temp, beatmaps);
    fs::remove_all(temp, e);
    return r;
}
