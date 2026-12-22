#include "live_session.h"
#include "common.h"
#include "config.h"
#include "jsonlite.h"
#include "license_gate.h"
#include "live_audio.h"
#include "live_llm.h"
#include "live_stt.h"
#include "live_turn_logic.h"
#include "overlay.h"
#include <algorithm>
#include <cctype>
#include <map>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace cronq {
namespace live_session {
namespace {

struct LiveConfig {
    std::string deepgramApiKey;
    std::string geminiApiKey;
    std::string groqApiKey;
    std::string liveModel = "gemini-2.5-flash-lite";
    bool liveAutoDetect = true;
};

void ScrubLegacyIniKeys(const std::wstring& configIniPath) {
    if (configIniPath.empty()) return;
    WritePrivateProfileStringW(L"Live", L"deepgram_api_key", nullptr, configIniPath.c_str());
    WritePrivateProfileStringW(L"Live", L"gemini_api_key", nullptr, configIniPath.c_str());
    WritePrivateProfileStringW(L"Live", L"groq_api_key", nullptr, configIniPath.c_str());
}

bool ReadDpapiSecrets(const std::wstring& secretsPath, LiveSecrets* out) {
    if (!out || secretsPath.empty()) return false;
    *out = LiveSecrets{};
    std::string plain;
    if (!license_gate::DpapiDecryptFromFile(secretsPath, &plain, false)) return false;
    std::map<std::string, std::string> f;
    if (!json::ParseFlat(plain, &f)) return false;
    out->deepgramApiKey = f["deepgram"];
    out->geminiApiKey = f["gemini"];
    out->groqApiKey = f["groq"];
    return true;
}

bool WriteDpapiSecrets(const std::wstring& secretsPath, const LiveSecrets& s) {
    if (secretsPath.empty()) return false;
    std::string plain = "{\"deepgram\":\"" + json::Escape(s.deepgramApiKey) +
                        "\",\"gemini\":\"" + json::Escape(s.geminiApiKey) +
                        "\",\"groq\":\"" + json::Escape(s.groqApiKey) + "\"}";
    return license_gate::DpapiEncryptToFile(secretsPath, plain, false);
}

LiveConfig LoadLiveConfig() {
    LiveConfig lc;
    const std::wstring cfgPath = config::Path();
    const std::wstring secPath = SecretsPathForConfig(cfgPath);
    LiveSecrets sec;
    LoadSecretsWithMigration(secPath, cfgPath, &sec);
    lc.deepgramApiKey = std::move(sec.deepgramApiKey);
    lc.geminiApiKey = std::move(sec.geminiApiKey);
    lc.groqApiKey = std::move(sec.groqApiKey);
    wchar_t buf[1024]{};
    if (!cfgPath.empty() && GetPrivateProfileStringW(L"Live", L"live_model", L"gemini-2.5-flash-lite", buf, 1024, cfgPath.c_str()) > 0)
        lc.liveModel = Narrow(buf);
    if (!cfgPath.empty())
        lc.liveAutoDetect = GetPrivateProfileIntW(L"Live", L"live_autodetect", 1, cfgPath.c_str()) != 0;
    return lc;
}

enum class State { Idle, Listening, Paused };
std::mutex g_mu;
State g_state = State::Idle;
uintptr_t g_generation = 0;
uint64_t g_answerId = 0;
live_logic::TurnCoordinator g_turnCoordinator(350);
live_logic::ProviderFailoverManager g_llmFailover({"gemini", "groq", "local_llama"});
std::vector<std::pair<std::string, std::string>> g_history;

void PostUiJson(const std::string& json) {
    HWND hwnd = overlay::Hwnd();
    if (!hwnd) return;
    auto* msg = new std::string(json);
    if (!PostMessageW(hwnd, WM_CRONQ_LOCALAI_DONE, 0, reinterpret_cast<LPARAM>(msg))) {
        delete msg;
    }
}

void PushState() {
    PostUiJson("{\"type\":\"live-state\",\"state\":\"" + Status() + "\"}");
}

bool LooksLikeQuestion(const std::string& s) {
    return s.size() >= 10;
}

void TriggerAnswer(const std::string& question) {
    if (question.empty()) return;
    const auto cfg = LoadLiveConfig();
    std::vector<std::pair<std::string, std::string>> histCopy;
    std::string activeProvider;
    std::string answerId;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        histCopy = g_history;
        answerId = std::to_string(++g_answerId);
        activeProvider = g_llmFailover.CurrentProvider(static_cast<int64_t>(GetTickCount64()));
        g_turnCoordinator.OnResponseStarted(g_turnCoordinator.ActiveTurnId());
    }

    PostUiJson("{\"type\":\"live-answer-start\",\"question\":\"" + json::Escape(question) +
               "\",\"provider\":\"" + json::Escape(activeProvider) + "\",\"answerId\":\"" + answerId + "\"}");

    live_llm::StreamAnswer(
        cfg.geminiApiKey, cfg.groqApiKey, cfg.liveModel, histCopy, question,
        [answerId](const std::string& delta) {
            PostUiJson("{\"type\":\"live-answer-delta\",\"answerId\":\"" + answerId +
                       "\",\"delta\":\"" + json::Escape(delta) + "\"}");
        },
        [question, activeProvider](const std::string& fullReply, const std::string& err) {
            if (!err.empty()) {
                std::string nextProvider;
                {
                    std::lock_guard<std::mutex> lk(g_mu);
                    g_turnCoordinator.OnResponseFinished();
                    nextProvider = g_llmFailover.ReportFailure(
                        activeProvider, live_logic::ProviderError::NetworkError,
                        static_cast<int64_t>(GetTickCount64()));
                }
                PostUiJson("{\"type\":\"live-error\",\"error\":\"" + json::Escape(err) +
                           "\",\"nextProvider\":\"" + json::Escape(nextProvider) + "\"}");
            } else {
                {
                    std::lock_guard<std::mutex> lk(g_mu);
                    g_turnCoordinator.OnResponseFinished();
                    g_llmFailover.ReportSuccess(activeProvider);
                    g_history.emplace_back(question, fullReply);
                    if (g_history.size() > 6) g_history.erase(g_history.begin());
                }
                PostUiJson("{\"type\":\"live-answer-done\"}");
            }
        });
}

}  // namespace

std::string Status() {
    std::lock_guard<std::mutex> lk(g_mu);
    if (g_state == State::Listening) return "listening";
    if (g_state == State::Paused) return "paused";
    return "idle";
}

void Start() {
    uintptr_t generation;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (g_state == State::Listening) return;
        g_state = State::Listening;
        generation = ++g_generation;
        g_turnCoordinator.Reset();
    }
    PushState();

    const auto cfg = LoadLiveConfig();
    bool sttOk = live_stt::Start(
        cfg.deepgramApiKey,
        [](const std::string& text, bool isFinal, bool speechFinal) {
            PostUiJson("{\"type\":\"live-transcript\",\"text\":\"" + json::Escape(text) +
                       "\",\"final\":" + (isFinal ? "true" : "false") + "}");
            if (isFinal) {
                std::string completed;
                bool cancelStale = false;
                {
                    std::lock_guard<std::mutex> lk(g_mu);
                    auto action = g_turnCoordinator.OnTranscript(
                        text, isFinal, speechFinal, static_cast<int64_t>(GetTickCount64()));
                    if ((action == live_logic::TurnAction::CommitTurn ||
                         action == live_logic::TurnAction::CancelStaleAndCommit) &&
                        LoadLiveConfig().liveAutoDetect && LooksLikeQuestion(text)) {
                        completed = text;
                        cancelStale = (action == live_logic::TurnAction::CancelStaleAndCommit);
                    }
                }
                if (cancelStale) live_llm::Cancel();
                if (!completed.empty()) {
                    TriggerAnswer(completed);
                }
            }
        },
        [generation](const std::string& err) {
            PostUiJson("{\"type\":\"live-error\",\"error\":\"" + json::Escape(err) + "\"}");
            if (const HWND hwnd = overlay::Hwnd())
                PostMessageW(hwnd, WM_CRONQ_LIVE_STT_FAILED, generation, 0);
        });

    if (!sttOk) {
        Stop();
        return;
    }

    if (!live_audio::Start([](const int16_t* pcm16, size_t samples) {
            live_stt::SendAudio(pcm16, samples);
        })) {
        PostUiJson("{\"type\":\"live-error\",\"error\":\"Could not start the audio capture session.\"}");
        Stop();
        return;
    }
    Log("LIVE", "CRONQ Live session started.");
}

void Pause() {
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (g_state != State::Listening) return;
        g_state = State::Paused;
    }
    live_audio::Stop();
    live_stt::Stop();
    PushState();
    Log("LIVE", "CRONQ Live session paused.");
}

void Stop() {
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_state = State::Idle;
        g_turnCoordinator.Reset();
    }
    live_audio::Stop();
    live_stt::Stop();
    live_llm::Cancel();
    PushState();
    Log("LIVE", "CRONQ Live session stopped.");
}

void OnSpeechFailure(uintptr_t generation) {
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (generation != g_generation || g_state != State::Listening) return;
    }
    Stop();
}

void AskManual(const std::string& question) {
    TriggerAnswer(question);
}

std::wstring SecretsPathForConfig(const std::wstring& configIniPath) {
    if (!configIniPath.empty()) {
        size_t slash = configIniPath.find_last_of(L"\\/");
        if (slash != std::wstring::npos) return configIniPath.substr(0, slash + 1) + L"secrets.dat";
        return L"secrets.dat";
    }
    if (license_gate::IsPortableMode()) return license_gate::PortableDataDir() + L"\\secrets.dat";
    wchar_t appData[MAX_PATH]{};
    DWORD n = GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH);
    if (n > 0 && n < MAX_PATH) return std::wstring(appData, n) + L"\\cronq\\secrets.dat";
    return L"secrets.dat";
}

bool SaveSecretsToFiles(const std::wstring& secretsPath,
                        const std::wstring& configIniPath,
                        const LiveSecrets& keys) {
    LiveSecrets merged;
    ReadDpapiSecrets(secretsPath, &merged);
    if (!keys.deepgramApiKey.empty()) merged.deepgramApiKey = keys.deepgramApiKey;
    if (!keys.geminiApiKey.empty()) merged.geminiApiKey = keys.geminiApiKey;
    if (!keys.groqApiKey.empty()) merged.groqApiKey = keys.groqApiKey;
    if (!WriteDpapiSecrets(secretsPath, merged)) return false;
    ScrubLegacyIniKeys(configIniPath);
    return true;
}

bool LoadSecretsWithMigration(const std::wstring& secretsPath,
                              const std::wstring& configIniPath,
                              LiveSecrets* outSecrets) {
    if (!outSecrets) return false;
    *outSecrets = LiveSecrets{};
    bool hadDpapi = ReadDpapiSecrets(secretsPath, outSecrets);
    bool foundLegacy = false;
    if (!configIniPath.empty()) {
        wchar_t buf[1024]{};
        if (GetPrivateProfileStringW(L"Live", L"deepgram_api_key", L"", buf, 1024, configIniPath.c_str()) > 0 && buf[0]) {
            if (outSecrets->deepgramApiKey.empty()) outSecrets->deepgramApiKey = Narrow(buf);
            foundLegacy = true;
        }
        if (GetPrivateProfileStringW(L"Live", L"gemini_api_key", L"", buf, 1024, configIniPath.c_str()) > 0 && buf[0]) {
            if (outSecrets->geminiApiKey.empty()) outSecrets->geminiApiKey = Narrow(buf);
            foundLegacy = true;
        }
        if (GetPrivateProfileStringW(L"Live", L"groq_api_key", L"", buf, 1024, configIniPath.c_str()) > 0 && buf[0]) {
            if (outSecrets->groqApiKey.empty()) outSecrets->groqApiKey = Narrow(buf);
            foundLegacy = true;
        }
    }
    if (foundLegacy) {
        if (WriteDpapiSecrets(secretsPath, *outSecrets)) {
            ScrubLegacyIniKeys(configIniPath);
        }
    }
    return hadDpapi || foundLegacy;
}

void SaveKeys(const std::string& deepgramKey, const std::string& geminiKey) {
    const std::wstring cfgPath = config::Path();
    const std::wstring secPath = SecretsPathForConfig(cfgPath);
    LiveSecrets next;
    next.deepgramApiKey = deepgramKey;
    next.geminiApiKey = geminiKey;
    if (SaveSecretsToFiles(secPath, cfgPath, next)) {
        Log("LIVE", "Saved Live API keys to DPAPI secrets storage.");
    } else {
        Log("LIVE", "ERROR: Could not write DPAPI secrets storage.");
    }
}

void ClearHistory() {
    std::lock_guard<std::mutex> lk(g_mu);
    g_history.clear();
    g_turnCoordinator.Reset();
}

}  // namespace live_session
}  // namespace cronq
