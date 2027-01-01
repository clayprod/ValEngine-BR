#include "app/file_picker.h"
#include "app/window.h"
#include <chrono>
#include <shobjidl.h>
#include <wrl/client.h>

static std::filesystem::path askFile(HWND owner, bool osu) {
    std::filesystem::path chosen;
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return chosen;
    {
        Microsoft::WRL::ComPtr<IFileOpenDialog> dialog;
        Microsoft::WRL::ComPtr<IShellItem> item;
        const COMDLG_FILTERSPEC types[] = {{L"Videos", L"*.mp4;*.m4v;*.mov;*.mkv;*.webm;*.avi;*.wmv"}, {L"All files", L"*.*"}};
        const COMDLG_FILTERSPEC packages[] = {{L"osu! beatmaps", L"*.osz"}};
        PWSTR name = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))
            && SUCCEEDED((osu ? dialog->SetFileTypes(1, packages) : dialog->SetFileTypes(2, types))) && SUCCEEDED(dialog->SetTitle(osu ? L"Choose the song downloaded from osu!" : L"Choose the video of the song"))
            && SUCCEEDED(dialog->Show(owner)) && SUCCEEDED(dialog->GetResult(&item))
            && SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &name))) {
            chosen = name;
            CoTaskMemFree(name);
        }
    }
    CoUninitialize();
    return chosen;
}

void FilePicker::open(HWND owner, bool osu) {
    if (!ui.unattended && !choice_.valid()) choice_ = std::async(std::launch::async, askFile, owner, osu);
}

std::filesystem::path FilePicker::poll() {
    if (!choice_.valid() || choice_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return {};
    return choice_.get();
}
