#pragma once
#include "Common.h"
#include "Graphics.h"
#include "ShelfTab.h"
#include <audiopolicy.h>
#include <uiautomation.h>
#pragma comment(lib, "oleaut32.lib")

struct DiscordState {
    bool isRunning = false;
    bool inCall = false;
    bool micMuted = false;
    bool deafened = false;
    bool micWasMutedBeforeDeafen = false;
    float discordVolume = 1.0f; // Громкость процесса Discord.exe (0.0 .. 1.0)
    float micPeak = 0.0f;       // Уровень нашего голоса в микрофоне (0.0 .. 1.0)
    float remotePeak = 0.0f;    // Уровень голоса собеседников в Discord (0.0 .. 1.0)
    bool isDraggingVol = false;

    std::wstring channelOrChat = L"";
    std::atomic<int> pendingUiaCmd{ 0 }; // 1 = Mute, 2 = Deafen, 3 = Disconnect (Leave)
} g_discord;

inline std::mutex g_discordTextMutex;
inline IAudioEndpointVolume* g_pMicVolume = nullptr;
inline IAudioMeterInformation* g_pMicMeter = nullptr;

inline void InitDiscordAudio() {
    IMMDeviceEnumerator* pEnum = nullptr;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
        __uuidof(IMMDeviceEnumerator), (void**)&pEnum))) {
        IMMDevice* pMic = nullptr;
        if (SUCCEEDED(pEnum->GetDefaultAudioEndpoint(eCapture, eConsole, &pMic))) {
            pMic->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_INPROC_SERVER, nullptr, (void**)&g_pMicVolume);
            pMic->Activate(__uuidof(IAudioMeterInformation), CLSCTX_INPROC_SERVER, nullptr, (void**)&g_pMicMeter);
            pMic->Release();
        }
        pEnum->Release();
    }
    if (g_pMicVolume) {
        BOOL muted = FALSE;
        if (SUCCEEDED(g_pMicVolume->GetMute(&muted))) {
            g_discord.micMuted = (muted != FALSE);
        }
    }
}

inline void CleanupDiscordAudio() {
    if (g_pMicMeter) { g_pMicMeter->Release(); g_pMicMeter = nullptr; }
    if (g_pMicVolume) { g_pMicVolume->Release(); g_pMicVolume = nullptr; }
}

// Резервная отправка хоткея со скан-кодами (если окно Discord полностью скрыто в трей)
inline void SendChordKey(WORD vkMain, bool ctrl = true, bool shift = true, bool alt = false) {
    auto sendKey = [](WORD vk, bool up) {
        INPUT in = {};
        in.type = INPUT_KEYBOARD;
        in.ki.wVk = vk;
        in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
        in.ki.dwFlags = (up ? KEYEVENTF_KEYUP : 0);
        SendInput(1, &in, sizeof(INPUT));
        };

    if (ctrl)  sendKey(VK_LCONTROL, false);
    if (shift) sendKey(VK_LSHIFT, false);
    if (alt)   sendKey(VK_LMENU, false);
    Sleep(12);
    sendKey(vkMain, false);
    Sleep(20);
    sendKey(vkMain, true);
    Sleep(12);
    if (alt)   sendKey(VK_LMENU, true);
    if (shift) sendKey(VK_LSHIFT, true);
    if (ctrl)  sendKey(VK_LCONTROL, true);
}

// Поиск главного окна Discord.exe и чтение названия открытого чата/сервера
struct DiscordFindCtx {
    HWND bestHwnd = nullptr;
    std::wstring bestTitle;
};

inline BOOL CALLBACK EnumDiscordWindowsProc(HWND hwnd, LPARAM lParam) {
    wchar_t cls[64] = {};
    if (!GetClassNameW(hwnd, cls, 64) || wcscmp(cls, L"Chrome_WidgetWin_1") != 0) return TRUE;

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (!pid) return TRUE;

    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hProc) return TRUE;

    wchar_t exePath[MAX_PATH] = {};
    DWORD sz = MAX_PATH;
    bool isDiscord = false;
    if (QueryFullProcessImageNameW(hProc, 0, exePath, &sz)) {
        std::wstring p(exePath);
        for (auto& c : p) c = towlower(c);
        if (p.find(L"discord") != std::wstring::npos) isDiscord = true;
    }
    CloseHandle(hProc);
    if (!isDiscord) return TRUE;

    wchar_t title[256] = {};
    GetWindowTextW(hwnd, title, 256);
    std::wstring t(title);
    if (!t.empty() && t != L"Discord Updater") {
        auto* ctx = reinterpret_cast<DiscordFindCtx*>(lParam);
        if (!ctx->bestHwnd || IsWindowVisible(hwnd)) {
            ctx->bestHwnd = hwnd;
            ctx->bestTitle = t;
        }
    }
    return TRUE;
}

inline HWND FindDiscordMainWindow(std::wstring* outCleanTitle = nullptr) {
    DiscordFindCtx ctx;
    EnumWindows(EnumDiscordWindowsProc, reinterpret_cast<LPARAM>(&ctx));
    if (outCleanTitle) {
        std::wstring t = ctx.bestTitle;
        size_t pos = t.rfind(L" - Discord");
        if (pos != std::wstring::npos) t = t.substr(0, pos);
        // Убираем счетчик непрочитанных вида "(2) " в начале заголовка
        if (!t.empty() && t[0] == L'(') {
            size_t closeP = t.find(L") ");
            if (closeP != std::wstring::npos && closeP < 8) t = t.substr(closeP + 2);
        }
        *outCleanTitle = TrimW(t);
    }
    return ctx.bestHwnd;
}

// ============================================================================
// WINDOWS UI AUTOMATION: ПРЯМОЕ НАЖАТИЕ КНОПОК DISCORD И ЧТЕНИЕ СТАТУСА ЗВОНКА
// ============================================================================

inline bool ContainsAnyWord(const std::wstring& hay, std::initializer_list<const wchar_t*> needles) {
    std::wstring low = hay;
    for (auto& c : low) c = towlower(c);
    for (const wchar_t* w : needles) {
        if (low.find(w) != std::wstring::npos) return true;
    }
    return false;
}

// Находит кнопку в панели управления голосом Discord и нажимает её через UIAutomation Invoke
inline bool ClickDiscordButtonViaUIA(IUIAutomation* pUia, HWND hDiscord, int cmdType) {
    if (!pUia || !hDiscord) return false;

    // Будим доступность Chromium, если окно еще не отдавало DOM
    SendMessageTimeoutW(hDiscord, WM_GETOBJECT, 0, OBJID_CLIENT, SMTO_ABORTIFHUNG, 80, nullptr);

    IUIAutomationElement* pRoot = nullptr;
    if (FAILED(pUia->ElementFromHandle(hDiscord, &pRoot)) || !pRoot) return false;

    VARIANT vProp;
    vProp.vt = VT_I4;
    vProp.lVal = UIA_ButtonControlTypeId;
    IUIAutomationCondition* pBtnCond = nullptr;
    pUia->CreatePropertyCondition(UIA_ControlTypePropertyId, vProp, &pBtnCond);

    bool invoked = false;
    if (pBtnCond) {
        IUIAutomationElementArray* pArr = nullptr;
        if (SUCCEEDED(pRoot->FindAll(TreeScope_Descendants, pBtnCond, &pArr)) && pArr) {
            int len = 0;
            pArr->get_Length(&len);
            // Идем с конца списка (панель микрофона/наушников/выхода в Discord находится внизу DOM)
            for (int i = len - 1; i >= 0; --i) {
                IUIAutomationElement* pEl = nullptr;
                if (SUCCEEDED(pArr->GetElement(i, &pEl)) && pEl) {
                    BSTR bName = nullptr;
                    pEl->get_CurrentName(&bName);
                    std::wstring name = bName ? bName : L"";
                    if (bName) SysFreeString(bName);

                    bool match = false;
                    if (cmdType == 1) { // Микрофон (Mute / Unmute)
                        match = ContainsAnyWord(name, { L"микрофон", L"microphone", L"mute", L"вкл. микр", L"откл. микр" }) &&
                            !ContainsAnyWord(name, { L"настройки", L"settings" });
                    }
                    else if (cmdType == 2) { // Наушники (Deafen / Undeafen)
                        match = ContainsAnyWord(name, { L"звук", L"deafen", L"наушник", L"откл. звук", L"вкл. звук" }) &&
                            !ContainsAnyWord(name, { L"настройки", L"settings", L"панель" });
                    }
                    else if (cmdType == 3) { // Ливнуть со звонка (Disconnect)
                        match = ContainsAnyWord(name, { L"отключиться", L"disconnect", L"покинуть голосовой", L"leave voice", L"завершить звонок" });
                    }

                    if (match) {
                        IUIAutomationInvokePattern* pInv = nullptr;
                        if (SUCCEEDED(pEl->GetCurrentPatternAs(UIA_InvokePatternId, __uuidof(IUIAutomationInvokePattern), (void**)&pInv)) && pInv) {
                            if (SUCCEEDED(pInv->Invoke())) invoked = true;
                            pInv->Release();
                        }
                        if (!invoked) {
                            IUIAutomationTogglePattern* pTog = nullptr;
                            if (SUCCEEDED(pEl->GetCurrentPatternAs(UIA_TogglePatternId, __uuidof(IUIAutomationTogglePattern), (void**)&pTog)) && pTog) {
                                if (SUCCEEDED(pTog->Toggle())) invoked = true;
                                pTog->Release();
                            }
                        }
                        pEl->Release();
                        if (invoked) break;
                        continue;
                    }
                    pEl->Release();
                }
            }
            pArr->Release();
        }
        pBtnCond->Release();
    }
    pRoot->Release();
    return invoked;
}

// Проверяет через UIA, есть ли кнопка «Отключиться» (значит, мы прямо сейчас в голосовом звонке)
inline void CheckDiscordCallStateViaUIA(IUIAutomation* pUia, HWND hDiscord) {
    if (!pUia || !hDiscord || IsIconic(hDiscord)) return;

    SendMessageTimeoutW(hDiscord, WM_GETOBJECT, 0, OBJID_CLIENT, SMTO_ABORTIFHUNG, 50, nullptr);

    IUIAutomationElement* pRoot = nullptr;
    if (FAILED(pUia->ElementFromHandle(hDiscord, &pRoot)) || !pRoot) return;

    VARIANT vProp;
    vProp.vt = VT_I4;
    vProp.lVal = UIA_ButtonControlTypeId;
    IUIAutomationCondition* pBtnCond = nullptr;
    pUia->CreatePropertyCondition(UIA_ControlTypePropertyId, vProp, &pBtnCond);

    if (pBtnCond) {
        IUIAutomationElementArray* pArr = nullptr;
        if (SUCCEEDED(pRoot->FindAll(TreeScope_Descendants, pBtnCond, &pArr)) && pArr) {
            int len = 0;
            pArr->get_Length(&len);
            bool foundDisconnectBtn = false;
            for (int i = len - 1; i >= std::max(0, len - 45); --i) {
                IUIAutomationElement* pEl = nullptr;
                if (SUCCEEDED(pArr->GetElement(i, &pEl)) && pEl) {
                    BSTR bName = nullptr;
                    pEl->get_CurrentName(&bName);
                    std::wstring name = bName ? bName : L"";
                    if (bName) SysFreeString(bName);

                    if (ContainsAnyWord(name, { L"отключиться", L"disconnect", L"завершить звонок" })) {
                        foundDisconnectBtn = true;
                    }
                    pEl->Release();
                    if (foundDisconnectBtn) break;
                }
            }
            g_discord.inCall = foundDisconnectBtn;
            pArr->Release();
        }
        pBtnCond->Release();
    }
    pRoot->Release();
}

// Поиск аудиосессии Discord.exe, чтение пика голоса собеседников и регулировка их громкости
inline void SyncDiscordAppVolume(bool setNewVol, float newVol = 1.0f, int muteAction = -1) {
    IMMDeviceEnumerator* pEnum = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
        __uuidof(IMMDeviceEnumerator), (void**)&pEnum))) return;

    IMMDevice* pRender = nullptr;
    if (SUCCEEDED(pEnum->GetDefaultAudioEndpoint(eRender, eMultimedia, &pRender))) {
        IAudioSessionManager2* pMgr = nullptr;
        if (SUCCEEDED(pRender->Activate(__uuidof(IAudioSessionManager2), CLSCTX_INPROC_SERVER, nullptr, (void**)&pMgr))) {
            IAudioSessionEnumerator* pSessEnum = nullptr;
            if (SUCCEEDED(pMgr->GetSessionEnumerator(&pSessEnum))) {
                int count = 0;
                pSessEnum->GetCount(&count);
                bool foundDiscord = false;
                float maxRemotePeak = 0.0f;

                for (int i = 0; i < count; ++i) {
                    IAudioSessionControl* pCtrl = nullptr;
                    if (SUCCEEDED(pSessEnum->GetSession(i, &pCtrl))) {
                        IAudioSessionControl2* pCtrl2 = nullptr;
                        if (SUCCEEDED(pCtrl->QueryInterface(__uuidof(IAudioSessionControl2), (void**)&pCtrl2))) {
                            DWORD pid = 0;
                            pCtrl2->GetProcessId(&pid);
                            if (pid != 0) {
                                HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
                                if (hProc) {
                                    wchar_t exePath[MAX_PATH] = {};
                                    DWORD sz = MAX_PATH;
                                    if (QueryFullProcessImageNameW(hProc, 0, exePath, &sz)) {
                                        std::wstring pathStr(exePath);
                                        for (auto& c : pathStr) c = towlower(c);
                                        if (pathStr.find(L"discord") != std::wstring::npos) {
                                            foundDiscord = true;

                                            // 1. Читаем пик голоса собеседников из этой сессии Discord
                                            IAudioMeterInformation* pSessMeter = nullptr;
                                            if (SUCCEEDED(pCtrl2->QueryInterface(__uuidof(IAudioMeterInformation), (void**)&pSessMeter))) {
                                                float spk = 0.0f;
                                                if (SUCCEEDED(pSessMeter->GetPeakValue(&spk)) && spk > maxRemotePeak) {
                                                    maxRemotePeak = spk;
                                                }
                                                pSessMeter->Release();
                                            }

                                            // 2. Управляем громкостью или мутом наушников для Discord.exe
                                            ISimpleAudioVolume* pVol = nullptr;
                                            if (SUCCEEDED(pCtrl2->QueryInterface(__uuidof(ISimpleAudioVolume), (void**)&pVol))) {
                                                if (setNewVol) {
                                                    float clamped = std::clamp(newVol, 0.0f, 1.0f);
                                                    pVol->SetMasterVolume(clamped, nullptr);
                                                    g_discord.discordVolume = clamped;
                                                }
                                                else if (!g_discord.isDraggingVol) {
                                                    float curV = 1.0f;
                                                    if (SUCCEEDED(pVol->GetMasterVolume(&curV))) {
                                                        g_discord.discordVolume = curV;
                                                    }
                                                }
                                                if (muteAction == 1) pVol->SetMute(TRUE, nullptr);
                                                else if (muteAction == 0) pVol->SetMute(FALSE, nullptr);
                                                pVol->Release();
                                            }
                                        }
                                    }
                                    CloseHandle(hProc);
                                }
                            }
                            pCtrl2->Release();
                        }
                        pCtrl->Release();
                    }
                }
                g_discord.remotePeak = Lerp(g_discord.remotePeak, std::clamp(maxRemotePeak * 2.0f, 0.0f, 1.0f), 0.45f);
                pSessEnum->Release();
            }
            pMgr->Release();
        }
        pRender->Release();
    }
    pEnum->Release();
}

// Фоновый поток для чтения заголовка окна и работы с UI Automation без фризов интерфейса
inline bool IsDiscordProcessRunning() {
    DWORD pids[1024] = {}, cbNeeded = 0;
    if (!EnumProcesses(pids, sizeof(pids), &cbNeeded)) return false;
    DWORD count = cbNeeded / sizeof(DWORD);
    for (DWORD i = 0; i < count; ++i) {
        if (pids[i] == 0) continue;
        HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pids[i]);
        if (hProc) {
            wchar_t exePath[MAX_PATH] = {};
            DWORD sz = MAX_PATH;
            bool match = false;
            if (QueryFullProcessImageNameW(hProc, 0, exePath, &sz)) {
                std::wstring p(exePath);
                for (auto& c : p) c = towlower(c);
                size_t slash = p.find_last_of(L"\\/");
                std::wstring name = (slash != std::wstring::npos) ? p.substr(slash + 1) : p;
                if (name == L"discord.exe" || name == L"discordptb.exe" || name == L"discordcanary.exe") {
                    match = true;
                }
            }
            CloseHandle(hProc);
            if (match) return true;
        }
    }
    return false;
}

// Проверяет через WASAPI, использует ли Discord микрофон прямо сейчас (работает даже в трее)
inline bool IsDiscordInVoiceCallWASAPI() {
    IMMDeviceEnumerator* pEnum = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
        __uuidof(IMMDeviceEnumerator), (void**)&pEnum)) || !pEnum) return false;

    bool inVoice = false;
    IMMDeviceCollection* pCol = nullptr;
    if (SUCCEEDED(pEnum->EnumAudioEndpoints(eCapture, DEVICE_STATE_ACTIVE, &pCol)) && pCol) {
        UINT devCount = 0;
        pCol->GetCount(&devCount);
        for (UINT d = 0; d < devCount && !inVoice; ++d) {
            IMMDevice* pDev = nullptr;
            if (SUCCEEDED(pCol->Item(d, &pDev)) && pDev) {
                IAudioSessionManager2* pMgr = nullptr;
                if (SUCCEEDED(pDev->Activate(__uuidof(IAudioSessionManager2), CLSCTX_INPROC_SERVER, nullptr, (void**)&pMgr)) && pMgr) {
                    IAudioSessionEnumerator* pSessEnum = nullptr;
                    if (SUCCEEDED(pMgr->GetSessionEnumerator(&pSessEnum)) && pSessEnum) {
                        int count = 0;
                        pSessEnum->GetCount(&count);
                        for (int i = 0; i < count && !inVoice; ++i) {
                            IAudioSessionControl* pCtrl = nullptr;
                            if (SUCCEEDED(pSessEnum->GetSession(i, &pCtrl)) && pCtrl) {
                                AudioSessionState st = AudioSessionStateInactive;
                                if (SUCCEEDED(pCtrl->GetState(&st)) && st == AudioSessionStateActive) {
                                    IAudioSessionControl2* pCtrl2 = nullptr;
                                    if (SUCCEEDED(pCtrl->QueryInterface(__uuidof(IAudioSessionControl2), (void**)&pCtrl2)) && pCtrl2) {
                                        DWORD pid = 0;
                                        pCtrl2->GetProcessId(&pid);
                                        if (pid != 0) {
                                            HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
                                            if (hProc) {
                                                wchar_t exePath[MAX_PATH] = {};
                                                DWORD sz = MAX_PATH;
                                                if (QueryFullProcessImageNameW(hProc, 0, exePath, &sz)) {
                                                    std::wstring p(exePath);
                                                    for (auto& c : p) c = towlower(c);
                                                    if (p.find(L"discord") != std::wstring::npos) {
                                                        inVoice = true;
                                                    }
                                                }
                                                CloseHandle(hProc);
                                            }
                                        }
                                        pCtrl2->Release();
                                    }
                                }
                                pCtrl->Release();
                            }
                        }
                        pSessEnum->Release();
                    }
                    pMgr->Release();
                }
                pDev->Release();
            }
        }
        pCol->Release();
    }
    pEnum->Release();
    return inVoice;
}

inline void StartDiscordWorker() {
    std::thread([]() {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        IUIAutomation* pUia = nullptr;
        CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER, __uuidof(IUIAutomation), (void**)&pUia);

        ULONGLONG lastUiaPoll = 0;
        ULONGLONG lastVoicePoll = 0;
        bool wasapiInCall = false;
        bool uiaInCall = false;

        while (g_running) {
            ULONGLONG now = GetTickCount64();
            std::wstring chatTitle;
            HWND hDiscord = FindDiscordMainWindow(&chatTitle);

            if (hDiscord) {
                g_discord.isRunning = true;
                std::lock_guard<std::mutex> lock(g_discordTextMutex);
                g_discord.channelOrChat = chatTitle;
            }
            else {
                std::lock_guard<std::mutex> lock(g_discordTextMutex);
                g_discord.channelOrChat.clear();
                uiaInCall = false;
            }

            int cmd = g_discord.pendingUiaCmd.exchange(0);
            if (cmd != 0) {
                bool ok = false;
                if (hDiscord && pUia) {
                    ok = ClickDiscordButtonViaUIA(pUia, hDiscord, cmd);
                }
                if (!ok) {
                    if (cmd == 1) SendChordKey('M', true, true, false);
                    else if (cmd == 2) SendChordKey('D', true, true, false);
                    else if (cmd == 3) SendChordKey('H', true, true, false);
                }
                if (cmd == 3) {
                    wasapiInCall = false;
                    uiaInCall = false;
                    g_discord.inCall = false;
                    g_discordActive.store(false);
                }
            }

            // Проверяем активный звонок через микрофон (раз в 400 мс)
            if (now - lastVoicePoll > 400) {
                lastVoicePoll = now;
                wasapiInCall = IsDiscordInVoiceCallWASAPI();
            }

            // Страхуем через UIA, если окно Discord открыто (на случай если в системе нет микрофона)
            if (hDiscord && pUia && !IsIconic(hDiscord) && (now - lastUiaPoll > 1800)) {
                lastUiaPoll = now;
                CheckDiscordCallStateViaUIA(pUia, hDiscord);
                uiaInCall = g_discord.inCall;
            }
            else if (!hDiscord || IsIconic(hDiscord)) {
                uiaInCall = false;
            }

            bool inCallNow = wasapiInCall || uiaInCall;
            g_discord.inCall = inCallNow;
            g_discordActive.store(inCallNow);

            Sleep(80);
        }

        if (pUia) pUia->Release();
        CoUninitialize();
        }).detach();
}

// Быстрый опрос микрофона и голоса собеседников из основного таймера
inline void PollDiscordMicLevel() {
    if (g_pMicVolume) {
        BOOL muted = FALSE;
        if (SUCCEEDED(g_pMicVolume->GetMute(&muted))) {
            g_discord.micMuted = (muted != FALSE);
        }
    }
    if (g_pMicMeter && !g_discord.micMuted) {
        float pk = 0.0f;
        if (SUCCEEDED(g_pMicMeter->GetPeakValue(&pk))) {
            g_discord.micPeak = Lerp(g_discord.micPeak, std::clamp(pk * 2.2f, 0.0f, 1.0f), 0.4f);
        }
    }
    else {
        g_discord.micPeak = 0.0f;
    }

    static ULONGLONG s_lastAudioSync = 0;
    ULONGLONG now = GetTickCount64();
    if (now - s_lastAudioSync > 120) {
        s_lastAudioSync = now;
        SyncDiscordAppVolume(false);
    }
}

inline void ToggleDiscordMic() {
    if (g_discord.deafened) {
        g_discord.deafened = false;
        g_discord.micMuted = false;
        SyncDiscordAppVolume(false, 1.0f, 0);
    }
    else {
        g_discord.micMuted = !g_discord.micMuted;
    }

    if (g_pMicVolume) {
        g_pMicVolume->SetMute(g_discord.micMuted ? TRUE : FALSE, nullptr);
    }
    g_discord.pendingUiaCmd.store(1); // Нажимаем кнопку в Discord через UIA (или хоткей)
    TriggerMiniBadge(g_discord.micMuted ? L"\U0001F399 MIC OFF" : L"\U0001F399 MIC ON", !g_discord.micMuted, 1800);
}

inline void ToggleDiscordDeafen() {
    g_discord.deafened = !g_discord.deafened;

    if (g_discord.deafened) {
        g_discord.micWasMutedBeforeDeafen = g_discord.micMuted;
        g_discord.micMuted = true;
        if (g_pMicVolume) g_pMicVolume->SetMute(TRUE, nullptr);
        SyncDiscordAppVolume(false, 1.0f, 1); // Глушим звук Discord.exe в микшере
    }
    else {
        g_discord.micMuted = g_discord.micWasMutedBeforeDeafen;
        if (g_pMicVolume) g_pMicVolume->SetMute(g_discord.micMuted ? TRUE : FALSE, nullptr);
        SyncDiscordAppVolume(false, 1.0f, 0); // Возвращаем звук Discord.exe
    }

    g_discord.pendingUiaCmd.store(2); // Нажимаем кнопку наушников в Discord через UIA
    TriggerMiniBadge(g_discord.deafened ? L"\U0001F507 ЗВУК ВЫКЛ" : L"\U0001F50A ЗВУК ВКЛ", !g_discord.deafened, 1800);
}

inline void LeaveDiscordCall() {
    g_discord.pendingUiaCmd.store(3); // Нажимаем кнопку «Отключиться» напрямую через UIA!
    TriggerMiniBadge(L"\U0001F4DE ОТКЛЮЧЕНО", false, 1800);
}

inline D2D1_RECT_F GetDiscordBtnRect(int idx) {
    float left = IslandLeft() + 14.0f;
    float right = IslandLeft() + g_state.curW - 14.0f;
    float gap = 10.0f;
    float w = (right - left - 2.0f * gap) / 3.0f;
    float x = left + idx * (w + gap);
    return D2D1::RectF(x, ISLAND_TOP + 92.0f, x + w, ISLAND_TOP + 162.0f);
}

inline D2D1_RECT_F GetDiscordVolSliderRect() {
    float left = IslandLeft();
    float right = left + g_state.curW;
    return D2D1::RectF(left + 142.0f, ISLAND_TOP + 184.0f, right - 54.0f, ISLAND_TOP + 214.0f);
}

inline void UpdateDiscordVolFromMouse(HWND hwnd, int mouseX) {
    D2D1_RECT_F r = GetDiscordVolSliderRect();
    float t = std::clamp((mouseX - r.left) / (r.right - r.left), 0.0f, 1.0f);
    SyncDiscordAppVolume(true, t);
    RenderIsland(hwnd);
}

inline void DrawDiscordTab(float left, float top, float right, const POINT& mp) {
    D2D1_RECT_F hdrCard = D2D1::RectF(left + 14.0f, top + 42.0f, right - 14.0f, top + 82.0f);
    g_pRT->FillRoundedRectangle(D2D1::RoundedRect(hdrCard, 12.0f, 12.0f), g_pBrushInputBg);
    g_pRT->DrawRoundedRectangle(D2D1::RoundedRect(hdrCard, 12.0f, 12.0f), g_pBrushBorder, 1.0f);

    float avatarCx = hdrCard.left + 24.0f;
    float avatarCy = (hdrCard.top + hdrCard.bottom) * 0.5f;
    bool meSpeaking = (!g_discord.micMuted && g_discord.micPeak > 0.04f);
    bool friendSpeaking = (!g_discord.deafened && g_discord.remotePeak > 0.03f);

    // 1. Голубое кольцо, когда в звонке говорят собеседники
    if (friendSpeaking) {
        float ringR = 14.5f + g_discord.remotePeak * 5.0f;
        g_pBrushIcon->SetColor(D2D1::ColorF(0.38f, 0.72f, 1.0f, 0.85f));
        g_pRT->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(avatarCx, avatarCy), ringR, ringR), g_pBrushIcon, 2.2f);
        g_hasScrolling = true;
    }
    // 2. Зеленое кольцо, когда говорим мы сами
    if (meSpeaking) {
        float ringR = 13.5f + g_discord.micPeak * 4.5f;
        g_pBrushIcon->SetColor(D2D1::ColorF(0.26f, 0.92f, 0.48f, 0.90f));
        g_pRT->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(avatarCx, avatarCy), ringR, ringR), g_pBrushIcon, 2.2f);
        g_hasScrolling = true;
    }

    g_pBrushIcon->SetColor(g_discord.micMuted
        ? D2D1::ColorF(0.92f, 0.28f, 0.30f, 0.85f)
        : D2D1::ColorF(0.35f, 0.40f, 0.95f, 0.90f));
    g_pRT->FillEllipse(D2D1::Ellipse(D2D1::Point2F(avatarCx, avatarCy), 12.0f, 12.0f), g_pBrushIcon);
    g_pRT->DrawText(g_discord.micMuted ? L"\U0001F507" : L"\U0001F399", 2, g_pTextFormatTime,
        D2D1::RectF(avatarCx - 12.0f, avatarCy - 12.0f, avatarCx + 12.0f, avatarCy + 12.0f), g_pBrushText);

    std::wstring chatName;
    {
        std::lock_guard<std::mutex> lock(g_discordTextMutex);
        chatName = g_discord.channelOrChat;
    }

    std::wstring statusTitle = !chatName.empty()
        ? (g_discord.inCall ? (L"\U0001F50A В звонке: " + chatName) : (L"Discord · " + chatName))
        : (g_discord.isRunning ? L"Discord активен · Голосовой пульт" : L"Управление микрофоном и связью");

    std::wstring statusSub;
    if (g_discord.deafened) statusSub = L"Звук собеседников и микрофон заглушены (Deafen)";
    else if (meSpeaking && friendSpeaking) statusSub = L"Активный диалог (говорите вы и собеседник)";
    else if (friendSpeaking) statusSub = L"\U0001F50A Сейчас говорит собеседник...";
    else if (meSpeaking) statusSub = L"\U0001F399 Вы сейчас говорите...";
    else if (g_discord.micMuted) statusSub = L"Микрофон выключен (Mute)";
    else statusSub = L"Микрофон включен · Ожидание голоса";

    DrawClippedText(statusTitle, g_pTextFormatLeftTitle,
        D2D1::RectF(hdrCard.left + 46.0f, hdrCard.top + 4.0f, hdrCard.right - 12.0f, hdrCard.top + 24.0f), g_pBrushText);
    DrawClippedText(statusSub, g_pTextFormatSmallMuted,
        D2D1::RectF(hdrCard.left + 46.0f, hdrCard.top + 22.0f, hdrCard.right - 12.0f, hdrCard.bottom - 4.0f),
        (friendSpeaking || meSpeaking || g_discord.micMuted) ? g_pBrushAccent : g_pBrushTextMuted);

    struct BtnMeta {
        const wchar_t* icon;
        const wchar_t* title;
        const wchar_t* sub;
        bool activeRed;
    } btns[3] = {
        { g_discord.micMuted ? L"\U0001F507" : L"\U0001F399", g_discord.micMuted ? L"Размутиться" : L"Микрофон", L"Авто / WASAPI", g_discord.micMuted },
        { g_discord.deafened ? L"\U0001F507" : L"\U0001F3A7", g_discord.deafened ? L"Вкл. звук" : L"Наушники", L"Авто / Микшер", g_discord.deafened },
        { L"\U0001F4DE", L"Ливнуть", L"Авто-клик в ДС", true }
    };

    for (int i = 0; i < 3; ++i) {
        D2D1_RECT_F br = GetDiscordBtnRect(i);
        bool hot = PtInRectF(br, mp.x, mp.y);

        D2D1_COLOR_F bgCol = (i == 2)
            ? D2D1::ColorF(0.92f, 0.25f, 0.28f, hot ? 0.38f : 0.22f)
            : (btns[i].activeRed
                ? D2D1::ColorF(0.95f, 0.30f, 0.32f, hot ? 0.35f : 0.22f)
                : D2D1::ColorF(1.0f, 1.0f, 1.0f, hot ? 0.14f : 0.07f));

        FillRR(br, 12.0f, bgCol);
        g_pRT->DrawRoundedRectangle(D2D1::RoundedRect(br, 12.0f, 12.0f),
            btns[i].activeRed ? g_pBrushAccent : g_pBrushBorder, 1.0f);

        g_pRT->DrawText(btns[i].icon, (UINT32)wcslen(btns[i].icon), g_pTextFormatTitle,
            D2D1::RectF(br.left, br.top + 6.0f, br.right, br.top + 28.0f), g_pBrushText);
        g_pRT->DrawText(btns[i].title, (UINT32)wcslen(btns[i].title), g_pTextFormatTitle,
            D2D1::RectF(br.left, br.top + 28.0f, br.right, br.top + 48.0f), g_pBrushText);
        g_pRT->DrawText(btns[i].sub, (UINT32)wcslen(btns[i].sub), g_pTextFormatBadge,
            D2D1::RectF(br.left, br.top + 48.0f, br.right, br.bottom - 4.0f), g_pBrushTextMuted);
    }

    D2D1_RECT_F volCard = D2D1::RectF(left + 14.0f, top + 172.0f, right - 14.0f, top + 224.0f);
    g_pRT->FillRoundedRectangle(D2D1::RoundedRect(volCard, 12.0f, 12.0f), g_pBrushInputBg);
    g_pRT->DrawRoundedRectangle(D2D1::RoundedRect(volCard, 12.0f, 12.0f), g_pBrushBorder, 1.0f);

    g_pRT->DrawText(L"Звук собеседников:", 18, g_pTextFormatLeftSub,
        D2D1::RectF(volCard.left + 12.0f, volCard.top, volCard.left + 130.0f, volCard.bottom), g_pBrushText);

    D2D1_RECT_F sr = GetDiscordVolSliderRect();
    float cy = (volCard.top + volCard.bottom) * 0.5f;
    D2D1_RECT_F track = D2D1::RectF(sr.left, cy - 3.0f, sr.right, cy + 3.0f);
    FillRR(track, 3.0f, D2D1::ColorF(1, 1, 1, 0.12f));

    float fillX = track.left + (track.right - track.left) * std::clamp(g_discord.discordVolume, 0.0f, 1.0f);
    if (fillX > track.left + 2.0f) {
        FillRR(D2D1::RectF(track.left, cy - 3.0f, fillX, cy + 3.0f), 3.0f, ColorFromRef(GetActiveAccentRef()));
    }
    g_pRT->FillEllipse(D2D1::Ellipse(D2D1::Point2F(fillX, cy), 6.5f, 6.5f), g_pBrushText);

    int pct = static_cast<int>(std::round(g_discord.discordVolume * 100.0f));
    std::wstring pctStr = std::to_wstring(pct) + L"%";
    g_pRT->DrawText(pctStr.c_str(), (UINT32)pctStr.size(), g_pTextFormatRightSub,
        D2D1::RectF(sr.right + 4.0f, volCard.top, volCard.right - 10.0f, volCard.bottom), g_pBrushAccent);
}

inline D2D1_RECT_F GetDiscordDetachedDotRect() {
    float right = IslandLeft() + g_state.curW;
    float top = ISLAND_TOP;
    float compactH = g_cfg.compactH;
    float cy = top + compactH * 0.5f;
    float r = 12.0f; // диаметр круглой капсулы 24px
    float cx = right + 8.0f + r;
    return D2D1::RectF(cx - r, cy - r, cx + r, cy + r);
}

inline void DrawDiscordDetachedDot(const POINT& mp) {
    if (!g_discordActive.load() || !g_cfg.tabEnabled[static_cast<int>(Tab::Discord)]) return;

    D2D1_RECT_F r = GetDiscordDetachedDotRect();
    if (r.right > CANVAS_W - 2.0f) return; // защита от выхода за края холста

    float cx = (r.left + r.right) * 0.5f;
    float cy = (r.top + r.bottom) * 0.5f;
    float rad = (r.right - r.left) * 0.5f;
    bool hot = PtInRectF(r, mp.x, mp.y);

    // Фон отдельной круглой капсулы в стиле острова
    g_pRT->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad, rad), g_pBrushBg);
    if (g_cfg.showBorder || hot) {
        g_pRT->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad, rad),
            hot ? g_pBrushAccent : g_pBrushBorder, hot ? 1.3f : 1.0f);
    }

    bool speaking = (!g_discord.micMuted && g_discord.micPeak > 0.04f) ||
        (!g_discord.deafened && g_discord.remotePeak > 0.03f);

    // Цвет самой точки внутри
    D2D1_COLOR_F dotCol = D2D1::ColorF(0.35f, 0.40f, 0.95f, 1.0f); // Discord Blurple
    if (g_discord.micMuted || g_discord.deafened) {
        dotCol = D2D1::ColorF(0.95f, 0.28f, 0.30f, 1.0f); // Красная — микрофон/звук выкл
    }
    else if (g_discord.inCall || speaking) {
        dotCol = D2D1::ColorF(0.26f, 0.92f, 0.48f, 1.0f); // Зелёная — активный звонок
    }

    // Мягкий пульсирующий ореол, если в звонке кто-то говорит
    if (speaking) {
        float pulseR = 6.0f + std::max(g_discord.micPeak, g_discord.remotePeak) * 3.5f;
        g_pBrushIcon->SetColor(D2D1::ColorF(dotCol.r, dotCol.g, dotCol.b, 0.32f));
        g_pRT->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), pulseR, pulseR), g_pBrushIcon);
        g_hasScrolling = true;
    }

    g_pBrushIcon->SetColor(dotCol);
    g_pRT->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), hot ? 5.2f : 4.4f, hot ? 5.2f : 4.4f), g_pBrushIcon);
}