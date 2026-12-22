// Pure helper for identifying process-viewer windows/executables where the overlay stays suppressed.
#pragma once

#include <cwchar>

namespace cronq {
namespace process_viewer {

inline const wchar_t* BaseNameW(const wchar_t* path) {
    if (!path) return L"";
    const wchar_t* slash = std::wcsrchr(path, L'\\');
    const wchar_t* fslash = std::wcsrchr(path, L'/');
    if (fslash && (!slash || fslash > slash)) slash = fslash;
    return slash ? slash + 1 : path;
}

inline bool IsViewerExeName(const wchar_t* pathOrName) {
    const wchar_t* base = BaseNameW(pathOrName);
    if (!base || !*base) return false;
    static constexpr const wchar_t* kViewers[] = {
        L"Taskmgr.exe",
        L"procexp.exe",
        L"procexp64.exe",
        L"procexp64a.exe",
        L"ProcessHacker.exe",
        L"SystemInformer.exe",
    };
    for (const wchar_t* v : kViewers) {
        if (_wcsicmp(base, v) == 0) return true;
    }
    return false;
}

inline bool IsViewerWindowClass(const wchar_t* className) {
    if (!className || !*className) return false;
    return _wcsicmp(className, L"TaskManagerWindow") == 0 ||
           _wcsicmp(className, L"ProcessHacker") == 0;
}

}  // namespace process_viewer
}  // namespace cronq
