#include <windows.h>
#include <winhttp.h>
#include <thread>
#include <memory>
#pragma comment(lib, "winhttp.lib")
#include "ui_bridge.h"
#include "live_session.h"

#include <deque>
#include <locale>
#include <sstream>
#include <utility>

#include "browser.h"
#include "app.h"
#include "ghost.h"
#include "input.h"
#include "jsonlite.h"
#include "overlay.h"
#include "snap.h"
#include "theme.h"
namespace cronq {
namespace ui {
namespace {
bool g_ready = false;
std::deque<std::string> g_queue;
bool Number(const std::map<std::string, std::string>& m, const char* key, int* value) {
    auto it = m.find(key);
    return it != m.end() && json::ParseInt(it->second, 0, 100000, value);
}
}  // namespace
bool IsReady() { return g_ready; }
void Reset() {
    g_ready = false;
    g_queue.clear();
}
void PostToUi(const std::string& msg) {
    if (!browser::IsAvailable()) return;
    if (g_ready)
        browser::PostUiMessage(msg);
    else {
        // DECISION: bounded pre-ready queue; state itself is recomputed on ready.
        if (g_queue.size() == 32) g_queue.pop_front();
        g_queue.push_back(msg);
    }
}
void PushState() {
    if (!browser::IsAvailable()) return;
    int x, y, w, h;
    overlay::GetGeometry(&x, &y, &w, &h);
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s << "{\"type\":\"state\",\"mode\":\""
      << (input::GetKeyMode() == KeyMode::Exclusive ? "exclusive" : "mirror")
      << "\",\"ghost\":" << (input::GetGhostMode() == input::GhostMode::On ? "true" : "false")
      << ",\"grab\":\""
      << (input::GetGrabStatus() == input::GrabStatus::Failed   ? "failed"
          : input::GetGrabStatus() == input::GrabStatus::Active ? "active"
                                                                : "none")
      << "\",\"app\":\"" << json::Escape(overlay::CurrentApp()) << "\",\"opacity\":" << overlay::GetOpacity()
      << ",\"width\":" << w << ",\"height\":" << h
      << ",\"appearance\":" << theme::Mode() << ",\"palette\":" << theme::PaletteJson()
      << ",\"canBack\":" << (browser::CanGoBack() ? "true" : "false")
      << ",\"loading\":" << (browser::IsLoading() ? "true" : "false")
      << ",\"progress\":" << browser::Progress() << ",\"url\":\"" << json::Escape(browser::CurrentUri())
      << "\",\"popup\":" << (browser::HasPopup() ? "true" : "false") << ",\"scale\":" << overlay::Scale()
      << "}";
    const auto state = s.str();
    if (!g_ready) return;
    PostToUi(state);
}
void OnMessage(const std::string& text) {
    std::map<std::string, std::string> m;
    if (!json::ParseFlat(text, &m)) {
        LogErr("UI", "Rejected malformed message");
        return;
    }
    const auto& type = m["type"];
    if (type == "ready") {
        g_ready = true;
        auto queued = std::move(g_queue);
        g_queue.clear();
        for (const auto& msg : queued) PostToUi(msg);
        PushState();
        const auto timing = ghost::GetTiming();
        PostToUi("{\"type\":\"ghost-settings\",\"engine\":" + std::to_string(static_cast<int>(timing.engine)) + ",\"human\":" + std::string(timing.human ? "true" : "false") +
                 ",\"safe\":" + (timing.safe ? "true" : "false") +
                 ",\"speed\":" + std::to_string(timing.speed) + "}");
        app::SetTestEntryText(app::TestEntryText(), true);
        return;
    }
    if (!g_ready) return;
    if (type == "appearance") {
        int mode;
        if (Number(m,"mode",&mode) && mode <= 3) {
            if (!theme::SetMode(mode)) overlay::ShowToast("Could not save appearance");
            PushState();
        }
    } else if (type == "slot") {
        // Ignore a late rectangle from the page that was just switched away from.
        if (m["app"] != overlay::CurrentApp() || (m["popup"] == "true") != browser::HasPopup()) return;
        int x, y, w, h;
        if (!Number(m, "x", &x) || !Number(m, "y", &y) || !Number(m, "w", &w) || !Number(m, "h", &h)) return;
        RECT r = {x, y, x + w, y + h};
        browser::ResizeContent(r);
    } else if (type == "localai-query") {
        const auto prompt = m["prompt"];
        if (prompt.empty()) return;
        const HWND target = overlay::Hwnd();
        std::thread([prompt, target]() {
            using HttpHandle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;
            const auto send = [target](const std::string& json) {
                auto message = std::make_unique<std::string>(json);
                if (target && PostMessageW(target, WM_CRONQ_LOCALAI_DONE, 0,
                                          reinterpret_cast<LPARAM>(message.get())))
                    message.release();
            };
            const auto fail = [&send](const std::string& error) {
                send("{\"type\":\"localai-reply\",\"error\":\"" + json::Escape(error) + "\"}");
            };
            HttpHandle session(WinHttpOpen(L"CronqLocalAI/1.0", WINHTTP_ACCESS_TYPE_NO_PROXY,
                                          WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0), WinHttpCloseHandle);
            if (!session) return fail("Could not initialize the Local AI request.");
            WinHttpSetTimeouts(session.get(), 4000, 4000, 5000, 30000);
            HttpHandle connection(WinHttpConnect(session.get(), L"127.0.0.1", 9931, 0), WinHttpCloseHandle);
            if (!connection) return fail("Could not connect to Local AI on port 9931.");
            HttpHandle request(WinHttpOpenRequest(connection.get(), L"POST", L"/v1/chat/completions",
                                                 nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0),
                               WinHttpCloseHandle);
            if (!request) return fail("Could not open the Local AI request.");
            std::string body = "{\"messages\":[{\"role\":\"system\",\"content\":"
                               "\"Give concise, direct answers.\"},{\"role\":\"user\",\"content\":\"" +
                               json::Escape(prompt) + "\"}],\"max_tokens\":256,\"temperature\":0.6,\"stream\":false}";
            const DWORD length = static_cast<DWORD>(body.size());
            if (!WinHttpSendRequest(request.get(), L"Content-Type: application/json\r\n", -1L,
                                    body.data(), length, length, 0) || !WinHttpReceiveResponse(request.get(), nullptr))
                return fail("Local AI on port 9931 did not respond (Windows error " +
                            std::to_string(GetLastError()) + ").");

            DWORD status = 0, statusSize = sizeof(status);
            if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                     nullptr, &status, &statusSize, nullptr))
                return fail("Could not read the Local AI response status.");
            if (status != 200) return fail("Local AI returned HTTP " + std::to_string(status) + ".");
            std::string response;
            for (;;) {
                char chunk[8192];
                DWORD received = 0;
                if (!WinHttpReadData(request.get(), chunk, sizeof(chunk), &received))
                    return fail("The Local AI response was interrupted.");
                if (!received) break;
                if (response.size() + received > 1024 * 1024) return fail("The Local AI response was too large.");
                response.append(chunk, received);
            }
            send("{\"type\":\"localai-reply\",\"response\":\"" + json::Escape(response) + "\"}");
        }).detach();
    } else if (type == "nav") {
        const auto& app = m["app"];
        if (app == "home" || app == "browser" || app == "chatgpt" || app == "claude" || app == "gemini" || app == "localai" || app == "live" || app == "ghost") overlay::SwitchApp(app);
    } else if (type == "back")
        overlay::Back();
    else if (type == "live-start")
        live_session::Start();
    else if (type == "live-pause")
        live_session::Pause();
    else if (type == "live-stop")
        live_session::Stop();
    else if (type == "live-clear")
        live_session::ClearHistory();
    else if (type == "live-ask")
        live_session::AskManual(m["text"]);
    else if (type == "live-save-keys")
        live_session::SaveKeys(m["deepgram"], m["gemini"]);
    else if (type == "launch-cicada" || type == "launch-cicadalive") {
        const bool live = type == "launch-cicadalive";
        const wchar_t* folder = live ? L"\\cicadalive" : L"\\cicada";
        const wchar_t* app = live ? L"\\CicadaLive.exe" : L"\\Cicada.exe";
        wchar_t path[32768]{};
        const DWORD length = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
        if (!length || length >= ARRAYSIZE(path)) {
            overlay::ShowToast("Could not locate the Cronq installation.");
            return;
        }
        const std::wstring exe(path, length);
        const std::wstring dir = exe.substr(0, exe.find_last_of(L"\\/")) + folder;
        const auto result = reinterpret_cast<INT_PTR>(
            ShellExecuteW(nullptr, L"open", (dir + app).c_str(), nullptr, dir.c_str(), SW_SHOWNORMAL));
        if (result <= 32) {
            LogErr("UI", "Companion %s launch failed (%lld).", live ? "CicadaLive" : "Cicada", static_cast<long long>(result));
            overlay::ShowToast(result == SE_ERR_FNF || result == SE_ERR_PNF
                ? "This Cronq package does not contain the companion app."
                : "Could not open the companion app. See cronq.log.");
        }
    }
    else if (type == "reset")
        overlay::UniversalReset();
    else if (type == "snap")
        snap::Run();
    else if (type == "ghost-start")
        ghost::OnGhostStartRequested();
    else if (type == "ghost-text") {
        auto it = m.find("value");
        if (it != m.end()) {
            ghost::OnGhostText(it->second);
        }
    } else if (type == "ghost-settings") {
        bool human = (m.find("human") != m.end() && m.at("human") == "true");
        int speed = 0;
        Number(m, "speed", &speed);
        bool safe = (m.find("safe") != m.end() && m.at("safe") == "true");
        int engine = 0;
        Number(m, "engine", &engine);
        ghost::OnGhostSettings(human, speed, safe, engine);
    } else if (type == "focus") {
        auto it = m.find("where");
        browser::SetUrlInputFocused(it != m.end() && it->second == "url");
    } else if (type == "reload")
        browser::Reload();
    else if (type == "stop")
        browser::Stop();
    else if (type == "url") {
        overlay::SwitchApp("browser");
        browser::LoadInBrowser(m["value"]);
    } else if (type == "search-home")
        overlay::SwitchApp("browser");
    else if (type == "window") {
        if (m["action"] == "hide")
            overlay::Hide();
        else if (m["action"] == "fullscreen")
            overlay::SetFullscreen();
    } else if (type == "pill") {
        if (m["which"] == "mode")
            input::CycleKeyMode();
        else if (m["which"] == "ghost")
            input::ToggleGhostMode();
    } else if (type == "drag") {
        int edges = 0;
        if (m["kind"] == "move")
            overlay::BeginExternalDrag(true, 0);
        else if (m["kind"] == "resize" && Number(m, "edges", &edges) && edges > 0 && edges <= 15)
            overlay::BeginExternalDrag(false, edges);
    } else if (type == "dblclick-handle")
        overlay::ToggleHeight();
    else if (type == "popup-close")
        browser::ClosePopup();
    else
        Log("UI", "Unknown message type '%s'", type.c_str());
}
}  // namespace ui
}  // namespace cronq
