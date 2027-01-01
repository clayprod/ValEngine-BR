// The Windows dialog that chooses a video, or the packages of osu!. It runs on its own thread, so the application keeps drawing behind it.
#pragma once
#include <windows.h>
#include <filesystem>
#include <future>

class FilePicker {
public:
    void open(HWND owner, bool osu = false);
    std::filesystem::path poll();  // the chosen file, once; empty while there is none
private:
    std::future<std::filesystem::path> choice_;
};
