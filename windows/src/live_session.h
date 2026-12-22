#pragma once
#include <string>
#include <cstdint>

namespace cronq {
namespace live_session {

struct LiveSecrets {
    std::string deepgramApiKey;
    std::string geminiApiKey;
    std::string groqApiKey;
};

void Start();
void Pause();
void Stop();
void OnSpeechFailure(uintptr_t generation);
void AskManual(const std::string& question);
void ClearHistory();
void SaveKeys(const std::string& deepgramKey, const std::string& geminiKey);
std::string Status();  // "idle", "listening", "paused"

// DPAPI-backed secrets helpers (CurrentUser scope) and one-time INI migration; exposed for tests.
std::wstring SecretsPathForConfig(const std::wstring& configIniPath);
bool SaveSecretsToFiles(const std::wstring& secretsPath,
                        const std::wstring& configIniPath,
                        const LiveSecrets& keys);
bool LoadSecretsWithMigration(const std::wstring& secretsPath,
                              const std::wstring& configIniPath,
                              LiveSecrets* outSecrets);

}  // namespace live_session
}  // namespace cronq
