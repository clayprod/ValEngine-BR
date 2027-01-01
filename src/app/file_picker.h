// Windows file dialogs run on their own thread so the application keeps drawing behind them.
#pragma once
#include <windows.h>
#include <filesystem>
#include <future>

class FilePicker {
public:
    enum class Kind { Video, Image, Osu };
    void open(HWND owner, Kind kind = Kind::Video);
    std::filesystem::path poll();  // the chosen file, once; empty while there is none
private:
    std::future<std::filesystem::path> choice_;
};
