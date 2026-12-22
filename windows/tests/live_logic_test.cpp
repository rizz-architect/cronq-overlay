#include "live_turn_logic.h"
#include "live_session.h"
#include <windows.h>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <string>

using namespace cronq::live_logic;

static void TestTurnCoordinator() {
    TurnCoordinator tc(350);

    // Partial transcript does not commit
    assert(tc.OnTranscript("what is", false, false, 1000) == TurnAction::UpdatePartial);
    assert(tc.PartialText() == "what is");

    // Final without speechFinal waits for debounce
    assert(tc.OnTranscript("what is RAII", true, false, 1100) == TurnAction::UpdatePartial);
    assert(tc.OnTick(1300) == TurnAction::Ignore);
    assert(tc.OnTick(1460) == TurnAction::CommitTurn);
    assert(tc.ActiveTurnId() == 1);

    // Duplicate commit is ignored
    assert(tc.OnTranscript("what is RAII", true, true, 1500) == TurnAction::Ignore);

    // New turn while response in flight cancels stale
    tc.OnResponseStarted(1);
    assert(tc.OnTranscript("explain move semantics", true, true, 1600) == TurnAction::CancelStaleAndCommit);
    assert(tc.ActiveTurnId() == 2);
    tc.OnResponseFinished();
}

static void TestFailoverManager() {
    ProviderFailoverManager mgr({"gemini", "groq", "local_llama"});
    assert(mgr.CurrentProvider(1000) == "gemini");

    // Rate limit puts gemini in 30s cooldown and fails over to groq
    std::string next = mgr.ReportFailure("gemini", ProviderError::RateLimit, 1000);
    assert(next == "groq");
    assert(mgr.CurrentProvider(15000) == "groq");

    // After cooldown expires, gemini is eligible again if groq fails
    next = mgr.ReportFailure("groq", ProviderError::Timeout, 35000);
    assert(next == "local_llama" || next == "gemini");

    mgr.ResetCooldowns();
    assert(mgr.CurrentProvider(36000) == "gemini");
}

static void TestDpapiSecretsAndMigration() {
    wchar_t tmp[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmp);
    std::wstring dir = std::wstring(tmp) + L"cronq_live_sec_" + std::to_wstring(GetCurrentProcessId());
    CreateDirectoryW(dir.c_str(), nullptr);
    std::wstring iniPath = dir + L"\\config.ini";
    std::wstring secPath = cronq::live_session::SecretsPathForConfig(iniPath);
    assert(secPath == dir + L"\\secrets.dat");

    // 1. SaveSecretsToFiles writes encrypted secrets.dat and leaves zero plaintext keys in config.ini or secrets.dat.
    WritePrivateProfileStringW(L"Live", L"live_model", L"gemini-2.5-flash-lite", iniPath.c_str());
    WritePrivateProfileStringW(L"Live", L"groq_api_key", L"gsk_legacy_plain_123", iniPath.c_str());

    cronq::live_session::LiveSecrets input;
    input.deepgramApiKey = "dg_test_secret_alpha";
    input.geminiApiKey = "gm_test_secret_beta";
    assert(cronq::live_session::SaveSecretsToFiles(secPath, iniPath, input));

    auto readBytes = [](const std::wstring& p) {
        std::ifstream f(p, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    };
    const std::string cipher = readBytes(secPath);
    assert(!cipher.empty());
    assert(cipher.find("dg_test_secret_alpha") == std::string::npos);
    assert(cipher.find("gm_test_secret_beta") == std::string::npos);

    const std::string iniAfterSave = readBytes(iniPath);
    assert(iniAfterSave.find("dg_test_secret_alpha") == std::string::npos);
    assert(iniAfterSave.find("gm_test_secret_beta") == std::string::npos);
    assert(iniAfterSave.find("gsk_legacy_plain_123") == std::string::npos);
    assert(iniAfterSave.find("gemini-2.5-flash-lite") != std::string::npos);

    // 2. LoadSecretsWithMigration decrypts stored keys and migrates+scrubs any legacy INI plaintext keys.
    WritePrivateProfileStringW(L"Live", L"groq_api_key", L"gsk_migrated_gamma", iniPath.c_str());
    cronq::live_session::LiveSecrets loaded;
    assert(cronq::live_session::LoadSecretsWithMigration(secPath, iniPath, &loaded));
    assert(loaded.deepgramApiKey == "dg_test_secret_alpha");
    assert(loaded.geminiApiKey == "gm_test_secret_beta");
    assert(loaded.groqApiKey == "gsk_migrated_gamma");

    const std::string iniAfterMigrate = readBytes(iniPath);
    assert(iniAfterMigrate.find("gsk_migrated_gamma") == std::string::npos);
    assert(iniAfterMigrate.find("groq_api_key") == std::string::npos);

    cronq::live_session::LiveSecrets reloaded;
    assert(cronq::live_session::LoadSecretsWithMigration(secPath, iniPath, &reloaded));
    assert(reloaded.groqApiKey == "gsk_migrated_gamma");

    DeleteFileW(secPath.c_str());
    DeleteFileW(iniPath.c_str());
    RemoveDirectoryW(dir.c_str());
}

int main() {
    TestTurnCoordinator();
    TestFailoverManager();
    TestDpapiSecretsAndMigration();
    std::printf("live_logic_test: all assertions passed\n");
    return 0;
}
