// Open-source portable path & local DPAPI secret storage helpers (no license gating or remote checks).
#pragma once

#include <string>

namespace cronq {
namespace license_gate {

std::wstring SelfExePath();
std::wstring SelfDir();
bool IsPortableMode(const std::wstring& exeDirOverride = L"");
std::wstring PortableDataDir(const std::wstring& exeDirOverride = L"");

bool DpapiEncryptToFile(const std::wstring& path, const std::string& plaintext, bool machineScope = false);
bool DpapiDecryptFromFile(const std::wstring& path, std::string* outPlaintext, bool machineScope = false);

}  // namespace license_gate
}  // namespace cronq
