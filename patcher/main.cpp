#include "patcher.h"
#include <shobjidl.h>
#include <shellapi.h>
#include <commdlg.h>
#include <wrl/client.h>
#include <fstream>
#include <iostream>
using namespace std;
using Microsoft::WRL::ComPtr;

static Paths defaults() {
    wchar_t file[32768]{};
    GetModuleFileNameW(nullptr,file,32768);
    Paths paths;
    auto dir = fs::path(file).parent_path();
    for (int i=2;i<4;++i) {
        auto zip = dir/(i==2 ? "block_wave.zip" : "block_wave_arcade.zip");
        error_code ec;
        if (fs::is_regular_file(zip,ec)) paths[i]=zip;
    }
    return paths;
}

static fs::path field(HWND h,int id) {
    wchar_t text[4096]{};
    GetDlgItemTextW(h,id,text,4096);
    wstring value(text);
    if (value.size()>=2 && value.front()=='"' && value.back()=='"')
        value = value.substr(1,value.size()-2);
    return value;
}

static void browse(HWND h,int id) {
    ComPtr<IFileOpenDialog> dialog;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog)))) return;
    DWORD opts = FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR;
    if (id<=OUTPUT) opts |= FOS_PICKFOLDERS;
    else {
        COMDLG_FILTERSPEC zip{L"Sound pack",L"*.zip"};
        dialog->SetFileTypes(1,&zip);
        opts |= FOS_FILEMUSTEXIST;
    }
    dialog->SetOptions(opts);
    ComPtr<IShellItem> item;
    if (SUCCEEDED(dialog->Show(h)) && SUCCEEDED(dialog->GetResult(&item))) {
        PWSTR path = nullptr;
        if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&path))) {
            SetDlgItemTextW(h,id,path);
            CoTaskMemFree(path);
        }
    }
}

static void setIcons(HWND h) {
    for (int size : {ICON_SMALL, ICON_BIG}) {
        int px = GetSystemMetrics(size == ICON_SMALL ? SM_CXSMICON : SM_CXICON);
        auto icon = LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(PATCH_ICON),
                               IMAGE_ICON, px, px, LR_SHARED);
        SendMessageW(h, WM_SETICON, size, reinterpret_cast<LPARAM>(icon));
    }
}

static INT_PTR CALLBACK notices(HWND h,UINT msg,WPARAM wp,LPARAM) {
    if (msg==WM_INITDIALOG) {
        setIcons(h);
        SetDlgItemTextW(h,TEXTBOX,licenses().c_str());
        return TRUE;
    }
    if (msg==WM_COMMAND && (LOWORD(wp)==IDOK || LOWORD(wp)==IDCANCEL)) {
        EndDialog(h,0);
        return TRUE;
    }
    return FALSE;
}

static INT_PTR CALLBACK gui(HWND h,UINT msg,WPARAM wp,LPARAM) {
    static fs::path suggested;
    static array<fs::path,2> autoSound;
    try {
        if (msg==WM_INITDIALOG) {
            setIcons(h);
            DragAcceptFiles(h,TRUE);
            EnableWindow(GetDlgItem(h,IDOK),FALSE);
            auto paths = defaults();
            for(int i=2;i<4;++i) SetDlgItemTextW(h,GAME+i,paths[i].c_str());
            return TRUE;
        }
        if (msg==WM_DROPFILES) {
            auto drop = reinterpret_cast<HDROP>(wp);
            wchar_t file[32768]{};
            DragQueryFileW(drop,0,file,32768);
            DragFinish(drop);
            fs::path path(file);
            if (!_wcsicmp(path.extension().c_str(),L".exe")) path=path.parent_path();
            SetDlgItemTextW(h,GAME,path.c_str());
            return TRUE;
        }
        if (msg!=WM_COMMAND) return FALSE;
        int id=LOWORD(wp);
        if (HIWORD(wp)==EN_CHANGE && (id==GAME || id==OUTPUT)) {
            auto folder=field(h,GAME);
            bool valid=supported(folder);
            if (valid && id==GAME && (field(h,OUTPUT).empty() || field(h,OUTPUT)==suggested)) {
                suggested=fs::canonical(folder);
                suggested+=L"-remaster";
                SetDlgItemTextW(h,OUTPUT,suggested.c_str());
            }
            if (valid && id==GAME) {
                auto wave=folder/"wave";
                bool arcade=arcadeFolder(wave);
                for (int i=0;i<2;++i) {
                    auto current=field(h,ORIGINAL+i);
                    if (!current.empty() && current!=autoSound[i]) continue;
                    auto sub=wave/(i?"arcade":"original");
                    if (!fs::is_directory(sub))
                        sub=(arcade==bool(i) && fs::is_regular_file(wave/"ball.wav")) ? wave : fs::path{};
                    autoSound[i]=sub;
                    SetDlgItemTextW(h,ORIGINAL+i,sub.c_str());
                }
            }
            SetDlgItemTextW(h,STATUS,valid ? L"BLOCK 1.30 verified." : L"Choose a folder containing the original BLOCK 1.30 executable.");
            EnableWindow(GetDlgItem(h,IDOK),valid && !field(h,OUTPUT).empty());
            return TRUE;
        }
        if (id>=BROWSE && id<BROWSE+4) browse(h,GAME+id-BROWSE);
        else if (id==LEGAL) DialogBoxW(nullptr,MAKEINTRESOURCEW(NOTICES),h,notices);
        else if (id==IDCANCEL) EndDialog(h,0);
        else if (id==IDOK) {
            Paths paths;
            for(int i=0;i<4;++i) paths[i]=field(h,GAME+i);
            if (fs::exists(paths[1]) && !fs::is_empty(paths[1]) &&
                MessageBoxW(h,L"Update program files, ddraw.ini and selected sounds in this folder?",
                    paths[1].c_str(),MB_OKCANCEL|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDOK) return TRUE;
            SetDlgItemTextW(h,STATUS,install(paths).c_str());
        } else return FALSE;
    } catch(const exception& e) {
        MessageBoxA(h,e.what(),"Patch failed",MB_ICONERROR);
    }
    return TRUE;
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int) {
    int count=0;
    auto argv=CommandLineToArgvW(GetCommandLineW(),&count);
    if (!argv) return 1;
    if (count==1) {
        LocalFree(argv);
        CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        SetProcessDPIAware();
        auto code=DialogBoxW(instance,MAKEINTRESOURCEW(APP),nullptr,gui);
        CoUninitialize();
        return int(code);
    }
    int code=0;
    try {
        Paths paths=defaults();
        for(int i=1;i<count;i+=2) {
            wstring key=argv[i];
            int index=key==L"--source"?0:key==L"--output"?1:key==L"--original"?2:key==L"--arcade"?3:-1;
            if (index<0 || i+1>=count)
                throw runtime_error("Usage: --source FOLDER --output FOLDER [--original ZIP|DIR] [--arcade ZIP|DIR]");
            paths[index]=argv[i+1];
        }
        auto result=install(paths);
        wcout << result << endl;
    } catch(const exception& e) {
        cerr << e.what() << endl;
        code=1;
    }
    LocalFree(argv);
    return code;
}
