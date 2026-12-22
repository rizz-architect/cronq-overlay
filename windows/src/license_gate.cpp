#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wincrypt.h>

#include <string>
#include <vector>

#include "license_gate.h"

#pragma comment(lib, "crypt32.lib")

namespace cronq {
namespace license_gate {

std::wstring SelfExePath() {
    std::wstring buf(32768, L'\0');
    DWORD n = GetModuleFileNameW(nullptr, &buf[0], static_cast<DWORD>(buf.size()));
    if (!n || n >= buf.size()) return L"";
    buf.resize(n);
    return buf;
}

std::wstring SelfDir() {
    std::wstring exe = SelfExePath();
    size_t pos = exe.find_last_of(L"\\/");
    return pos == std::wstring::npos ? L"" : exe.substr(0, pos);
}

bool IsPortableMode(const std::wstring& exeDirOverride) {
    std::wstring dir = exeDirOverride.empty() ? SelfDir() : exeDirOverride;
    if (dir.empty()) return false;
    DWORD attr = GetFileAttributesW((dir + L"\\portable.flag").c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring PortableDataDir(const std::wstring& exeDirOverride) {
    std::wstring dir = exeDirOverride.empty() ? SelfDir() : exeDirOverride;
    if (dir.empty()) dir = L".";
    std::wstring data = dir + L"\\data";
    CreateDirectoryW(data.c_str(), nullptr);
    return data;
}

bool DpapiEncryptToFile(const std::wstring& path, const std::string& plaintext, bool machineScope) {
    DATA_BLOB in{};
    in.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(plaintext.data()));
    in.cbData = static_cast<DWORD>(plaintext.size());
    DATA_BLOB out{};
    DWORD flags = CRYPTPROTECT_UI_FORBIDDEN | (machineScope ? CRYPTPROTECT_LOCAL_MACHINE : 0);
    if (!CryptProtectData(&in, L"CronqLocalSecret", nullptr, nullptr, nullptr, flags, &out)) return false;

    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    bool ok = false;
    if (f != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        ok = WriteFile(f, out.pbData, out.cbData, &written, nullptr) && written == out.cbData;
        FlushFileBuffers(f);
        CloseHandle(f);
    }
    LocalFree(out.pbData);
    return ok;
}

bool DpapiDecryptFromFile(const std::wstring& path, std::string* outPlaintext, bool /*machineScope*/) {
    if (!outPlaintext) return false;
    outPlaintext->clear();
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{};
    if (!GetFileSizeEx(f, &sz) || sz.QuadPart <= 0 || sz.QuadPart > (1024 * 1024)) {
        CloseHandle(f);
        return false;
    }
    std::vector<BYTE> cipher(static_cast<size_t>(sz.QuadPart));
    DWORD read = 0;
    const bool got = ReadFile(f, cipher.data(), static_cast<DWORD>(cipher.size()), &read, nullptr) && read == cipher.size();
    CloseHandle(f);
    if (!got) return false;

    DATA_BLOB in{static_cast<DWORD>(cipher.size()), cipher.data()};
    DATA_BLOB out{};
    if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return false;
    outPlaintext->assign(reinterpret_cast<const char*>(out.pbData), out.cbData);
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return true;
}

}  // namespace license_gate
}  // namespace cronq
