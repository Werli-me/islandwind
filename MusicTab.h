#pragma once
#include "Common.h"
#include "Graphics.h"
#include "HttpUtils.h"
#include <audiopolicy.h>

// COM-интерфейсы Windows 10 / 11 для мгновенного переключения аудиоустройств
interface DECLSPEC_UUID("f8679f50-850a-41cf-9c72-430f290290c8") IPolicyConfig;
interface DECLSPEC_UUID("ca286fc3-91fd-42c3-8e9b-caafa66242e3") IPolicyConfig10;
interface DECLSPEC_UUID("568b9108-44bf-40b4-9006-86afe5b5a620") IPolicyConfigVista;
class DECLSPEC_UUID("870af99c-171d-4f9e-af0d-e63df40c2bc9") CPolicyConfigClient;

struct IPolicyConfig : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetMixFormat(PCWSTR, void**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceFormat(PCWSTR, INT, void**) = 0;
    virtual HRESULT STDMETHODCALLTYPE ResetDeviceFormat(PCWSTR) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDeviceFormat(PCWSTR, void*, void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProcessingPeriod(PCWSTR, INT, PINT64, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetProcessingPeriod(PCWSTR, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetShareMode(PCWSTR, void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetShareMode(PCWSTR, void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(PCWSTR wszDeviceId, ERole role) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetEndpointVisibility(PCWSTR, INT) = 0;
};

static const PROPERTYKEY kPKEY_Device_FriendlyName = {
    { 0xa45c254e, 0xdf1c, 0x4efd,{ 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } }, 14
};

struct AudioOutputDevice {
    std::wstring id;
    std::wstring name;
    int kind = 0; // 0 = Колонки, 1 = Наушники, 2 = Bluetooth
    bool isDefault = false;
};

struct LyricLine {
    double timeSec = 0.0;
    std::wstring text;
};

struct MusicData {
    std::wstring title = L"Нет активного трека";
    std::wstring artist = L"Запустите музыку в браузере или плеере";
    std::wstring album = L"Не указан";
    std::wstring genre = L"Музыка";
    std::wstring sourceApp = L"Система";

    bool isPlaying = false;
    bool isSyncOpen = false;
    float volume = 0.5f;
    double positionSec = 0.0;
    ULONGLONG positionTick = 0;
    double durationSec = 0.0;
    std::vector<LyricLine> lyrics;

    int menuSubTab = 0; // 0 = О треке, 1 = Вывод звука
    bool isSwipingCover = false;
    int swipeStartX = 0;
    float swipeOffsetPx = 0.0f;
    ULONGLONG lastClickTick = 0;
    int audioDevScroll = 0;
} g_music;

struct MusicResult {
    std::wstring title;
    std::wstring artist;
    std::wstring album;
    std::wstring genre;
    std::wstring sourceApp;
    bool isPlaying = false;
    double positionSec = 0.0;
    double durationSec = 0.0;
    bool clearCover = false;
    bool hasNewCover = false;
    UINT coverW = 0;
    UINT coverH = 0;
    std::vector<uint8_t> coverPixels;
    bool hasLyrics = false;
    std::vector<LyricLine> lyrics;
};

std::atomic<bool> g_forceMusicPoll{ false };
std::atomic<bool> g_hasSeekRequest{ false };
std::atomic<double> g_seekTargetSeconds{ 0.0 };
std::atomic<int> g_pendingMediaCmd{ 0 }; // 1 = Play/Pause, 2 = Next, 3 = Prev

ID2D1Bitmap* g_pAlbumBitmap = nullptr;
IAudioEndpointVolume* g_pEndpointVolume = nullptr;
IAudioMeterInformation* g_pAudioMeter = nullptr;
IDWriteTextFormat* g_pTextFormatHeroLyric = nullptr;
IDWriteTextFormat* g_pTextFormatHeroTitle = nullptr;
int g_lastLyricIdx = -1;
inline std::vector<AudioOutputDevice> g_audioDevices;

// --- Геометрия обновлённого плеера (как на макете) ---
inline D2D1_RECT_F GetCoverRect() {
    float left = IslandLeft();
    float top = ISLAND_TOP;
    float dx = std::clamp(g_music.swipeOffsetPx, -20.0f, 20.0f);
    return D2D1::RectF(left + 16.0f + dx, top + 106.0f, left + 52.0f + dx, top + 142.0f);
}

inline D2D1_RECT_F GetMusicMoreBtnRect() {
    float right = IslandLeft() + g_state.curW;
    float top = ISLAND_TOP;
    return D2D1::RectF(right - 44.0f, top + 40.0f, right - 14.0f, top + 64.0f);
}

inline D2D1_RECT_F GetMusicSyncBtnRect() {
    float left = IslandLeft();
    float top = ISLAND_TOP;
    return D2D1::RectF(left + 14.0f, top + 40.0f, left + 46.0f, top + 64.0f);
}

inline D2D1_RECT_F GetLyricSyncStepRect(int idx) {
    float cx = IslandLeft() + g_state.curW * 0.5f;
    float top = ISLAND_TOP + 40.0f;
    const float widths[5] = { 42.0f, 42.0f, 56.0f, 42.0f, 42.0f };
    const float gap = 4.0f;
    float totalW = 42.0f * 4.0f + 56.0f + gap * 4.0f;
    float x = cx - totalW * 0.5f;
    for (int i = 0; i < idx; ++i) x += widths[i] + gap;
    return D2D1::RectF(x, top, x + widths[idx], top + 24.0f);
}

inline D2D1_RECT_F GetTimelineSliderRect() {
    float left = IslandLeft();
    float right = left + g_state.curW;
    float top = ISLAND_TOP;
    return D2D1::RectF(left + 94.0f, top + 116.0f, right - 154.0f, top + 132.0f);
}

inline D2D1_RECT_F GetPrevBtnRect() {
    float right = IslandLeft() + g_state.curW;
    float top = ISLAND_TOP;
    if (g_state.isMusicMenuOpen) {
        float left = IslandLeft();
        return D2D1::RectF(left + 16.0f, top + 184.0f, left + 50.0f, top + 212.0f);
    }
    return D2D1::RectF(right - 112.0f, top + 110.0f, right - 84.0f, top + 138.0f);
}

inline D2D1_RECT_F GetPlayBtnRect() {
    float right = IslandLeft() + g_state.curW;
    float top = ISLAND_TOP;
    if (g_state.isMusicMenuOpen) {
        float left = IslandLeft();
        return D2D1::RectF(left + 56.0f, top + 184.0f, left + 90.0f, top + 212.0f);
    }
    return D2D1::RectF(right - 80.0f, top + 107.0f, right - 46.0f, top + 141.0f);
}

inline D2D1_RECT_F GetNextBtnRect() {
    float right = IslandLeft() + g_state.curW;
    float top = ISLAND_TOP;
    if (g_state.isMusicMenuOpen) {
        float left = IslandLeft();
        return D2D1::RectF(left + 96.0f, top + 184.0f, left + 130.0f, top + 212.0f);
    }
    return D2D1::RectF(right - 42.0f, top + 110.0f, right - 14.0f, top + 138.0f);
}

inline D2D1_RECT_F GetMusicSubTabRect(int idx) {
    float left = IslandLeft() + 16.0f;
    float top = ISLAND_TOP + 40.0f;
    if (idx == 0) return D2D1::RectF(left, top, left + 92.0f, top + 24.0f);
    if (idx == 1) return D2D1::RectF(left + 98.0f, top, left + 186.0f, top + 24.0f);
    return D2D1::RectF(left + 192.0f, top, left + 306.0f, top + 24.0f);
}

inline D2D1_RECT_F GetShareCardRect() {
    float left = IslandLeft() + 16.0f;
    float right = IslandLeft() + g_state.curW - 16.0f;
    return D2D1::RectF(left, ISLAND_TOP + 70.0f, right, ISLAND_TOP + 174.0f);
}

inline D2D1_RECT_F GetCopyTrackBtnRect() {
    float right = IslandLeft() + g_state.curW;
    float top = ISLAND_TOP;
    return D2D1::RectF(right - 154.0f, top + 156.0f, right - 16.0f, top + 178.0f);
}

inline D2D1_RECT_F GetVolumeSliderRect() {
    float left = IslandLeft();
    float right = left + g_state.curW;
    float top = ISLAND_TOP;
    return D2D1::RectF(left + 146.0f, top + 184.0f, right - 50.0f, top + 212.0f);
}

inline D2D1_RECT_F GetAudioDeviceRowRect(int slot) {
    float left = IslandLeft() + 16.0f;
    float right = IslandLeft() + g_state.curW - 16.0f;
    float y = ISLAND_TOP + 70.0f + slot * 35.0f;
    return D2D1::RectF(left, y, right, y + 31.0f);
}

inline void CopyMusicTextToClipboard(HWND hwnd, const std::wstring& str) {
    if (str.empty() || !OpenClipboard(hwnd)) return;
    EmptyClipboard();
    size_t bytes = (str.size() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hMem) {
        void* p = GlobalLock(hMem);
        if (p) {
            memcpy(p, str.c_str(), bytes);
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        }
    }
    CloseClipboard();
}

inline bool CopyShareCardToClipboard(HWND hwnd) {
    if (!g_pRT || !g_memDC) return false;
    constexpr int kCardW = 440;
    constexpr int kCardH = 180;

    g_pRT->BeginDraw();
    g_pRT->Clear(D2D1::ColorF(0.07f, 0.07f, 0.09f, 1.0f));

    D2D1_RECT_F fullR = D2D1::RectF(0.0f, 0.0f, static_cast<float>(kCardW), static_cast<float>(kCardH));
    if (g_pAlbumBitmap) {
        D2D1_RECT_F bgStretch = D2D1::RectF(-20.0f, -60.0f, kCardW + 20.0f, kCardH + 60.0f);
        g_pRT->DrawBitmap(g_pAlbumBitmap, bgStretch, 0.28f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        FillRR(fullR, 0.0f, D2D1::ColorF(0.05f, 0.05f, 0.07f, 0.62f));
    }

    D2D1_RECT_F frameR = D2D1::RectF(1.0f, 1.0f, kCardW - 1.0f, kCardH - 1.0f);
    g_pRT->DrawRoundedRectangle(D2D1::RoundedRect(frameR, 16.0f, 16.0f), g_pBrushBorder, 1.2f);

    // Обложка слева
    D2D1_RECT_F coverR = D2D1::RectF(24.0f, 24.0f, 134.0f, 134.0f);
    g_pRT->FillRoundedRectangle(D2D1::RoundedRect(coverR, 14.0f, 14.0f), g_pBrushInputBg);
    if (g_pAlbumBitmap) {
        DrawRoundedBitmap(g_pAlbumBitmap, coverR, 14.0f);
    }
    else {
        g_pRT->DrawText(L"\u266B", 1, g_pTextFormatHeader, coverR, g_pBrushAccent);
    }
    g_pRT->DrawRoundedRectangle(D2D1::RoundedRect(coverR, 14.0f, 14.0f), g_pBrushBorder, 1.0f);

    // Название трека и исполнитель справа
    DrawClippedText(g_music.title, g_pTextFormatHeader,
        D2D1::RectF(152.0f, 44.0f, kCardW - 22.0f, 80.0f), g_pBrushText);
    DrawClippedText(g_music.artist, g_pTextFormatLeftTitle,
        D2D1::RectF(152.0f, 80.0f, kCardW - 22.0f, 108.0f), g_pBrushTextMuted);

    // Подпись внизу: Island · Источник
    std::wstring wm = L"Island  \u00B7  " + g_music.sourceApp;
    DrawClippedText(wm, g_pTextFormatSmallMuted,
        D2D1::RectF(24.0f, 146.0f, kCardW - 24.0f, 166.0f), g_pBrushTextMuted);

    g_pRT->EndDraw();

    // Копируем область 440x180 в формат CF_DIB (поддерживается Telegram, Discord, VK)
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = kCardW;
    bmi.bmiHeader.biHeight = kCardH;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* pBits = nullptr;
    HDC tmpDC = CreateCompatibleDC(g_memDC);
    HBITMAP hTmpBmp = CreateDIBSection(tmpDC, &bmi, DIB_RGB_COLORS, &pBits, nullptr, 0);
    bool ok = false;

    if (tmpDC && hTmpBmp && pBits) {
        HBITMAP hOld = static_cast<HBITMAP>(SelectObject(tmpDC, hTmpBmp));
        BitBlt(tmpDC, 0, 0, kCardW, kCardH, g_memDC, 0, 0, SRCCOPY);
        GdiFlush();

        size_t pixelBytes = static_cast<size_t>(kCardW) * kCardH * 4;
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, sizeof(BITMAPINFOHEADER) + pixelBytes);
        if (hMem) {
            BYTE* dst = static_cast<BYTE*>(GlobalLock(hMem));
            if (dst) {
                memcpy(dst, &bmi.bmiHeader, sizeof(BITMAPINFOHEADER));
                memcpy(dst + sizeof(BITMAPINFOHEADER), pBits, pixelBytes);
                GlobalUnlock(hMem);

                if (OpenClipboard(hwnd)) {
                    EmptyClipboard();
                    if (SetClipboardData(CF_DIB, hMem)) {
                        ok = true;
                        hMem = nullptr;
                    }
                    CloseClipboard();
                }
            }
            if (hMem) GlobalFree(hMem);
        }
        SelectObject(tmpDC, hOld);
    }
    if (hTmpBmp) DeleteObject(hTmpBmp);
    if (tmpDC) DeleteDC(tmpDC);

    RenderIsland(hwnd);
    return ok;
}

// --- Работа с аудиоустройствами вывода (Колонки / Наушники / Bluetooth) ---
inline void RefreshAudioOutputDevices() {
    g_audioDevices.clear();
    IMMDeviceEnumerator* pEnum = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
        __uuidof(IMMDeviceEnumerator), (void**)&pEnum)) || !pEnum) return;

    std::wstring defaultId;
    IMMDevice* pDef = nullptr;
    if (SUCCEEDED(pEnum->GetDefaultAudioEndpoint(eRender, eMultimedia, &pDef)) && pDef) {
        LPWSTR wstrId = nullptr;
        if (SUCCEEDED(pDef->GetId(&wstrId)) && wstrId) {
            defaultId = wstrId;
            CoTaskMemFree(wstrId);
        }
        pDef->Release();
    }

    IMMDeviceCollection* pCol = nullptr;
    if (SUCCEEDED(pEnum->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &pCol)) && pCol) {
        UINT count = 0;
        pCol->GetCount(&count);
        for (UINT i = 0; i < count; ++i) {
            IMMDevice* pDev = nullptr;
            if (SUCCEEDED(pCol->Item(i, &pDev)) && pDev) {
                AudioOutputDevice item;
                LPWSTR wstrId = nullptr;
                if (SUCCEEDED(pDev->GetId(&wstrId)) && wstrId) {
                    item.id = wstrId;
                    CoTaskMemFree(wstrId);
                }
                IPropertyStore* pProps = nullptr;
                if (SUCCEEDED(pDev->OpenPropertyStore(STGM_READ, &pProps)) && pProps) {
                    PROPVARIANT varName;
                    PropVariantInit(&varName);
                    if (SUCCEEDED(pProps->GetValue(kPKEY_Device_FriendlyName, &varName)) && varName.vt == VT_LPWSTR && varName.pwszVal) {
                        item.name = varName.pwszVal;
                    }
                    PropVariantClear(&varName);
                    pProps->Release();
                }
                if (item.name.empty()) item.name = L"Аудиоустройство " + std::to_wstring(i + 1);

                std::wstring low = item.name;
                for (auto& c : low) c = towlower(c);
                if (low.find(L"bluetooth") != std::wstring::npos || low.find(L"airpods") != std::wstring::npos ||
                    low.find(L"buds") != std::wstring::npos || low.find(L"hands-free") != std::wstring::npos ||
                    low.find(L"wireless") != std::wstring::npos || low.find(L"tws") != std::wstring::npos) {
                    item.kind = 2;
                }
                else if (low.find(L"наушник") != std::wstring::npos || low.find(L"headphone") != std::wstring::npos ||
                    low.find(L"headset") != std::wstring::npos || low.find(L"гарнитур") != std::wstring::npos) {
                    item.kind = 1;
                }
                else {
                    item.kind = 0;
                }

                item.isDefault = (!defaultId.empty() && item.id == defaultId);
                g_audioDevices.push_back(item);
                pDev->Release();
            }
        }
        pCol->Release();
    }
    pEnum->Release();
}

inline void InitAudio() {
    if (g_pAudioMeter) { g_pAudioMeter->Release(); g_pAudioMeter = nullptr; }
    if (g_pEndpointVolume) { g_pEndpointVolume->Release(); g_pEndpointVolume = nullptr; }

    IMMDeviceEnumerator* pEnumerator = nullptr;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
        __uuidof(IMMDeviceEnumerator), (void**)&pEnumerator))) {
        IMMDevice* pDevice = nullptr;
        if (SUCCEEDED(pEnumerator->GetDefaultAudioEndpoint(eRender, eConsole, &pDevice))) {
            pDevice->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_INPROC_SERVER,
                nullptr, (void**)&g_pEndpointVolume);
            pDevice->Activate(__uuidof(IAudioMeterInformation), CLSCTX_INPROC_SERVER,
                nullptr, (void**)&g_pAudioMeter);
            pDevice->Release();
        }
        pEnumerator->Release();
    }
    if (g_pEndpointVolume) {
        float vol = 0.5f;
        if (SUCCEEDED(g_pEndpointVolume->GetMasterVolumeLevelScalar(&vol))) {
            g_music.volume = vol;
        }
    }
    RefreshAudioOutputDevices();
}

inline bool SetDefaultAudioOutputDevice(const std::wstring& deviceId) {
    if (deviceId.empty()) return false;
    IPolicyConfig* pPolicyConfig = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(CPolicyConfigClient), nullptr, CLSCTX_INPROC_SERVER,
        __uuidof(IPolicyConfig), (void**)&pPolicyConfig);
    if (FAILED(hr) || !pPolicyConfig) {
        hr = CoCreateInstance(__uuidof(CPolicyConfigClient), nullptr, CLSCTX_INPROC_SERVER,
            __uuidof(IPolicyConfig10), (void**)&pPolicyConfig);
    }
    if (FAILED(hr) || !pPolicyConfig) {
        hr = CoCreateInstance(__uuidof(CPolicyConfigClient), nullptr, CLSCTX_INPROC_SERVER,
            __uuidof(IPolicyConfigVista), (void**)&pPolicyConfig);
    }
    if (SUCCEEDED(hr) && pPolicyConfig) {
        pPolicyConfig->SetDefaultEndpoint(deviceId.c_str(), eConsole);
        pPolicyConfig->SetDefaultEndpoint(deviceId.c_str(), eMultimedia);
        pPolicyConfig->SetDefaultEndpoint(deviceId.c_str(), eCommunications);
        pPolicyConfig->Release();
        InitAudio();
        TriggerMiniBadge(L"\U0001F50A Звук переключен", true, 1600);
        return true;
    }
    return false;
}

inline void CleanupMusic() {
    if (g_pTextFormatHeroLyric) { g_pTextFormatHeroLyric->Release(); g_pTextFormatHeroLyric = nullptr; }
    if (g_pTextFormatHeroTitle) { g_pTextFormatHeroTitle->Release(); g_pTextFormatHeroTitle = nullptr; }
    if (g_pAudioMeter) { g_pAudioMeter->Release(); g_pAudioMeter = nullptr; }
    if (g_pEndpointVolume) { g_pEndpointVolume->Release(); g_pEndpointVolume = nullptr; }
    if (g_pAlbumBitmap) { g_pAlbumBitmap->Release(); g_pAlbumBitmap = nullptr; }
}

inline float GetAudioPeakLevel() {
    if (!g_pAudioMeter) return 0.0f;
    float peak = 0.0f;
    if (SUCCEEDED(g_pAudioMeter->GetPeakValue(&peak))) {
        return std::clamp(peak, 0.0f, 1.0f);
    }
    return 0.0f;
}

inline float GetSystemVolume() {
    if (!g_pEndpointVolume) return g_music.volume;
    float vol = g_music.volume;
    g_pEndpointVolume->GetMasterVolumeLevelScalar(&vol);
    return vol;
}

inline void SetSystemVolume(float vol) {
    vol = std::clamp(vol, 0.0f, 1.0f);
    g_music.volume = vol;
    if (g_pEndpointVolume) {
        g_pEndpointVolume->SetMasterVolumeLevelScalar(vol, nullptr);
    }
}

inline std::atomic<ULONGLONG> g_mediaCmdGraceUntil{ 0 };

inline void SendRawMediaKey(WORD vk) {
    WORD scan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    INPUT inputs[2] = {};
    inputs[0].type = INPUT_KEYBOARD;
    inputs[0].ki.wVk = vk;
    inputs[0].ki.wScan = scan;
    inputs[0].ki.dwFlags = KEYEVENTF_EXTENDEDKEY;

    inputs[1].type = INPUT_KEYBOARD;
    inputs[1].ki.wVk = vk;
    inputs[1].ki.wScan = scan;
    inputs[1].ki.dwFlags = KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP;

    SendInput(2, inputs, sizeof(INPUT));
}

inline void SendMediaKey(WORD vk) {
    if (vk == VK_MEDIA_PLAY_PAUSE) {
        g_pendingMediaCmd.store(1);
        g_mediaCmdGraceUntil.store(GetTickCount64() + 500);
    }
    else if (vk == VK_MEDIA_NEXT_TRACK) {
        g_pendingMediaCmd.store(2);
    }
    else if (vk == VK_MEDIA_PREV_TRACK) {
        g_pendingMediaCmd.store(3);
    }
    g_forceMusicPoll = true;
}

inline void UpdateVolumeFromMouse(HWND hwnd, int mouseX) {
    D2D1_RECT_F sr = GetVolumeSliderRect();
    if (sr.right > sr.left) {
        float ratio = (mouseX - sr.left) / (sr.right - sr.left);
        SetSystemVolume(ratio);
        RenderIsland(hwnd);
    }
}

inline void UpdateTimelineFromMouse(HWND hwnd, int mouseX) {
    if (g_music.durationSec <= 0.1) return;
    D2D1_RECT_F tr = GetTimelineSliderRect();
    if (tr.right > tr.left) {
        double ratio = std::clamp(static_cast<double>(mouseX - tr.left) / (tr.right - tr.left), 0.0, 1.0);
        g_music.positionSec = ratio * g_music.durationSec;
        g_music.positionTick = GetTickCount64();
        RenderIsland(hwnd);
    }
}

inline std::wstring PrettifySourceAppName(const std::wstring& rawAppId) {
    if (rawAppId.empty()) return L"Системный плеер";
    std::wstring low = rawAppId;
    for (auto& c : low) c = towlower(c);

    if (low.find(L"spotify") != std::wstring::npos) return L"Spotify";
    if (low.find(L"yandex") != std::wstring::npos)  return L"Яндекс Музыка";
    if (low.find(L"chrome") != std::wstring::npos)  return L"Google Chrome";
    if (low.find(L"msedge") != std::wstring::npos)  return L"Microsoft Edge";
    if (low.find(L"firefox") != std::wstring::npos) return L"Mozilla Firefox";
    if (low.find(L"opera") != std::wstring::npos)   return L"Opera / GX";
    if (low.find(L"brave") != std::wstring::npos)   return L"Brave Browser";
    if (low.find(L"telegram") != std::wstring::npos || low.find(L"exteragram") != std::wstring::npos) return L"Telegram";
    if (low.find(L"aimp") != std::wstring::npos)    return L"AIMP";
    if (low.find(L"vlc") != std::wstring::npos)     return L"VLC Player";
    if (low.find(L"foobar") != std::wstring::npos)  return L"foobar2000";
    if (low.find(L"meridius") != std::wstring::npos) return L"Meridius";
    if (low.find(L"itunes") != std::wstring::npos || low.find(L"applemusic") != std::wstring::npos) return L"Apple Music";
    if (low.find(L"zune") != std::wstring::npos || low.find(L"mediaplayer") != std::wstring::npos) return L"Медиаплеер Windows";

    std::wstring clean = rawAppId;
    size_t slash = clean.find_last_of(L"\\/");
    if (slash != std::wstring::npos) clean = clean.substr(slash + 1);
    size_t dot = clean.rfind(L".exe");
    if (dot != std::wstring::npos) clean = clean.substr(0, dot);
    if (!clean.empty()) clean[0] = towupper(clean[0]);
    return clean;
}

// --- Резервный поиск музыки через WASAPI + заголовок окна (для Windows 10) ---
struct Win32WndTitleCtx {
    DWORD targetPid = 0;
    std::wstring bestTitle;
};

inline BOOL CALLBACK EnumMediaWindowByPidProc(HWND hwnd, LPARAM lParam) {
    auto* ctx = reinterpret_cast<Win32WndTitleCtx*>(lParam);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != ctx->targetPid) return TRUE;

    int len = GetWindowTextLengthW(hwnd);
    if (len <= 0 || len > 300) return TRUE;

    wchar_t buf[320] = {};
    GetWindowTextW(hwnd, buf, 300);
    std::wstring t(buf);
    if (t == L"Default IME" || t == L"MSCTFIME UI" || t == L"GDI+ Window") return TRUE;

    if (IsWindowVisible(hwnd) || ctx->bestTitle.empty()) {
        ctx->bestTitle = t;
        if (IsWindowVisible(hwnd)) return FALSE;
    }
    return TRUE;
}

inline bool PollFallbackWin32Media(std::wstring& outTitle, std::wstring& outArtist, std::wstring& outSource, bool& outPlaying) {
    IMMDeviceEnumerator* pEnum = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
        __uuidof(IMMDeviceEnumerator), (void**)&pEnum)) || !pEnum) return false;

    bool found = false;
    IMMDevice* pRender = nullptr;
    if (SUCCEEDED(pEnum->GetDefaultAudioEndpoint(eRender, eMultimedia, &pRender)) && pRender) {
        IAudioSessionManager2* pMgr = nullptr;
        if (SUCCEEDED(pRender->Activate(__uuidof(IAudioSessionManager2), CLSCTX_INPROC_SERVER, nullptr, (void**)&pMgr)) && pMgr) {
            IAudioSessionEnumerator* pSessEnum = nullptr;
            if (SUCCEEDED(pMgr->GetSessionEnumerator(&pSessEnum)) && pSessEnum) {
                int count = 0;
                pSessEnum->GetCount(&count);

                for (int i = 0; i < count; ++i) {
                    IAudioSessionControl* pCtrl = nullptr;
                    if (SUCCEEDED(pSessEnum->GetSession(i, &pCtrl)) && pCtrl) {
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
                                        std::wstring low(exePath);
                                        for (auto& c : low) c = towlower(c);

                                        bool isMediaApp =
                                            low.find(L"spotify") != std::wstring::npos ||
                                            low.find(L"yandexmusic") != std::wstring::npos ||
                                            low.find(L"meridius") != std::wstring::npos ||
                                            low.find(L"aimp") != std::wstring::npos ||
                                            low.find(L"vlc") != std::wstring::npos ||
                                            low.find(L"foobar") != std::wstring::npos ||
                                            low.find(L"itunes") != std::wstring::npos ||
                                            low.find(L"applemusic") != std::wstring::npos ||
                                            low.find(L"chrome") != std::wstring::npos ||
                                            low.find(L"msedge") != std::wstring::npos ||
                                            low.find(L"opera") != std::wstring::npos ||
                                            low.find(L"brave") != std::wstring::npos ||
                                            low.find(L"firefox") != std::wstring::npos;

                                        if (isMediaApp && low.find(L"discord") == std::wstring::npos) {
                                            float peak = 0.0f;
                                            IAudioMeterInformation* pMeter = nullptr;
                                            if (SUCCEEDED(pCtrl2->QueryInterface(__uuidof(IAudioMeterInformation), (void**)&pMeter)) && pMeter) {
                                                pMeter->GetPeakValue(&peak);
                                                pMeter->Release();
                                            }
                                            AudioSessionState st = AudioSessionStateInactive;
                                            pCtrl->GetState(&st);
                                            bool activeAudio = (st == AudioSessionStateActive || peak > 0.002f);

                                            Win32WndTitleCtx wctx{ pid, L"" };
                                            EnumWindows(EnumMediaWindowByPidProc, reinterpret_cast<LPARAM>(&wctx));

                                            if (!wctx.bestTitle.empty() && (activeAudio || !found)) {
                                                std::wstring rawT = wctx.bestTitle;
                                                for (const wchar_t* sfx : { L" - Google Chrome", L" - Microsoft\x200B Edge", L" - Microsoft Edge",
                                                    L" - Opera", L" - Brave", L" — Mozilla Firefox", L" - Mozilla Firefox", L" - VLC media player" }) {
                                                    size_t p = rawT.rfind(sfx);
                                                    if (p != std::wstring::npos) rawT = rawT.substr(0, p);
                                                }

                                                outSource = PrettifySourceAppName(exePath);
                                                size_t dash = rawT.find(L" - ");
                                                if (dash == std::wstring::npos) dash = rawT.find(L" \u2014 ");
                                                if (dash != std::wstring::npos) {
                                                    outArtist = rawT.substr(0, dash);
                                                    outTitle = rawT.substr(dash + 3);
                                                }
                                                else {
                                                    outTitle = rawT;
                                                    outArtist = outSource;
                                                }
                                                static ULONGLONG s_lastSoundTick = 0;
                                                ULONGLONG nowSound = GetTickCount64();
                                                if (peak > 0.0005f) s_lastSoundTick = nowSound;
                                                outPlaying = (nowSound - s_lastSoundTick < 700);
                                                found = true;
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
                    if (found && outPlaying) break;
                }
                pSessEnum->Release();
            }
            pMgr->Release();
        }
        pRender->Release();
    }
    pEnum->Release();
    return found;
}

// --- Парсинг LRC и асинхронная загрузка текста ---
inline std::vector<LyricLine> ParseLrc(const std::string& lrcString) {
    std::vector<LyricLine> result;
    std::istringstream stream(lrcString);
    std::string line;

    while (std::getline(stream, line)) {
        if (line.size() > 10 && line[0] == '[' && line[3] == ':' && line[6] == '.') {
            try {
                int mins = std::stoi(line.substr(1, 2));
                int secs = std::stoi(line.substr(4, 2));
                int millis = std::stoi(line.substr(7, 2));
                double totalSec = mins * 60.0 + secs + millis / 100.0;

                size_t bracketEnd = line.find(']');
                if (bracketEnd != std::string::npos && bracketEnd + 1 < line.size()) {
                    std::string textPart = line.substr(bracketEnd + 1);
                    while (!textPart.empty() && (textPart.front() == ' ' || textPart.front() == '\r')) textPart.erase(textPart.begin());
                    while (!textPart.empty() && (textPart.back() == ' ' || textPart.back() == '\r')) textPart.pop_back();

                    if (!textPart.empty()) {
                        result.push_back({ totalSec, Utf8ToWide(textPart) });
                    }
                }
            }
            catch (...) {}
        }
    }
    return result;
}

inline std::string ExtractSyncedLyricsFromJson(const std::string& json) {
    std::string key = "\"syncedLyrics\":\"";
    size_t pos = json.find(key);
    if (pos == std::string::npos) return "";
    pos += key.size();

    std::string lyrics;
    bool escaped = false;
    for (size_t i = pos; i < json.size(); ++i) {
        char c = json[i];
        if (escaped) {
            if (c == 'n') lyrics.push_back('\n');
            else if (c == 't') lyrics.push_back('\t');
            else if (c == 'r') {}
            else { lyrics.push_back(c); }
            escaped = false;
        }
        else if (c == '\\') {
            escaped = true;
        }
        else if (c == '"') {
            break;
        }
        else {
            lyrics.push_back(c);
        }
    }
    return lyrics;
}

inline uint64_t HashBytes(const uint8_t* data, size_t size) {
    uint64_t hash = 14695981039346656037ULL;
    for (size_t i = 0; i < size; ++i) {
        hash ^= data[i];
        hash *= 1099511628211ULL;
    }
    return hash;
}

inline double GetLivePosition();

inline void FetchLyricsAsync(HWND hwnd, std::wstring artist, std::wstring title) {
    std::thread([hwnd, artist, title]() {
        std::wstring lrcPath = L"/api/get?artist_name=" + UrlEncodeWide(artist) + L"&track_name=" + UrlEncodeWide(title);
        std::string jsonResp = HttpGet(L"lrclib.net", lrcPath);
        std::string syncedStr = ExtractSyncedLyricsFromJson(jsonResp);
        if (syncedStr.empty()) return;

        auto parsed = ParseLrc(syncedStr);
        if (parsed.empty() || !g_running) return;
        if (g_music.title != title) return;

        auto* res = new MusicResult();
        res->title = g_music.title;
        res->artist = g_music.artist;
        res->album = g_music.album;
        res->genre = g_music.genre;
        res->sourceApp = g_music.sourceApp;
        res->isPlaying = g_music.isPlaying;
        res->positionSec = GetLivePosition(); // Берем живое время, чтобы не откатывать таймлайн назад
        res->durationSec = g_music.durationSec;
        res->hasLyrics = true;
        res->lyrics = std::move(parsed);

        if (!PostMessage(hwnd, WM_MUSIC_UPDATED, 0, reinterpret_cast<LPARAM>(res))) {
            delete res;
        }
        }).detach();
}

// Проверяет через микшер Windows (WASAPI), идёт ли сейчас реальный звук от плеера
inline bool IsMediaAppPlayingAudio(const std::wstring& rawSourceId) {
    IMMDeviceEnumerator* pEnum = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
        __uuidof(IMMDeviceEnumerator), (void**)&pEnum)) || !pEnum) return false;

    std::wstring srcLow = rawSourceId;
    for (auto& c : srcLow) c = towlower(c);

    bool hasSound = false;
    IMMDevice* pRender = nullptr;
    if (SUCCEEDED(pEnum->GetDefaultAudioEndpoint(eRender, eMultimedia, &pRender)) && pRender) {
        IAudioSessionManager2* pMgr = nullptr;
        if (SUCCEEDED(pRender->Activate(__uuidof(IAudioSessionManager2), CLSCTX_INPROC_SERVER, nullptr, (void**)&pMgr)) && pMgr) {
            IAudioSessionEnumerator* pSessEnum = nullptr;
            if (SUCCEEDED(pMgr->GetSessionEnumerator(&pSessEnum)) && pSessEnum) {
                int count = 0;
                pSessEnum->GetCount(&count);
                for (int i = 0; i < count; ++i) {
                    IAudioSessionControl* pCtrl = nullptr;
                    if (SUCCEEDED(pSessEnum->GetSession(i, &pCtrl)) && pCtrl) {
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
                                        std::wstring exe(exePath);
                                        for (auto& c : exe) c = towlower(c);

                                        // Игнорируем Discord и ищем совпадение с источником SMTC или популярными плеерами
                                        if (exe.find(L"discord") == std::wstring::npos) {
                                            size_t slash = exe.find_last_of(L"\\/");
                                            std::wstring exeName = (slash != std::wstring::npos) ? exe.substr(slash + 1) : exe;
                                            size_t dot = exeName.rfind(L".exe");
                                            if (dot != std::wstring::npos) exeName = exeName.substr(0, dot);

                                            bool match = (!srcLow.empty() && !exeName.empty() && srcLow.find(exeName) != std::wstring::npos) ||
                                                exeName.find(L"chrome") != std::wstring::npos ||
                                                exeName.find(L"msedge") != std::wstring::npos ||
                                                exeName.find(L"yandex") != std::wstring::npos ||
                                                exeName.find(L"spotify") != std::wstring::npos ||
                                                exeName.find(L"meridius") != std::wstring::npos ||
                                                exeName.find(L"opera") != std::wstring::npos ||
                                                exeName.find(L"firefox") != std::wstring::npos ||
                                                exeName.find(L"brave") != std::wstring::npos ||
                                                exeName.find(L"aimp") != std::wstring::npos;

                                            if (match) {
                                                IAudioMeterInformation* pMeter = nullptr;
                                                if (SUCCEEDED(pCtrl2->QueryInterface(__uuidof(IAudioMeterInformation), (void**)&pMeter)) && pMeter) {
                                                    float peak = 0.0f;
                                                    if (SUCCEEDED(pMeter->GetPeakValue(&peak)) && peak > 0.0005f) {
                                                        hasSound = true;
                                                    }
                                                    pMeter->Release();
                                                }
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
                    if (hasSound) break;
                }
                pSessEnum->Release();
            }
            pMgr->Release();
        }
        pRender->Release();
    }
    pEnum->Release();
    return hasSound;
}

inline void StartMusicWorker(HWND hwnd) {
    std::thread([hwnd]() {
        try {
            winrt::init_apartment(winrt::apartment_type::multi_threaded);
        }
        catch (...) {
            CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        }

        IWICImagingFactory* pWicFactory = nullptr;
        CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&pWicFactory));

        std::wstring lastTitle;
        std::wstring lastArtist;
        bool lastPlaying = false;
        int lastDurInt = -1;
        uint64_t lastCoverHash = 0;
        int coverRecheckTicks = 0;

#if USE_SMTC
        winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionManager manager{ nullptr };
        ULONGLONG lastManagerRetry = 0;
        auto trackChangeTime = winrt::clock::now();
        int64_t lastValidUpdatedTicks = 0;
        int64_t prevTrackUpdatedTicks = 0;
        bool waitingNewTimeline = false;
#endif

        while (g_running) {
            bool handledBySmtc = false;

#if USE_SMTC
            try {
                using namespace winrt::Windows::Media::Control;
                using namespace winrt::Windows::Storage::Streams;

                ULONGLONG nowTick = GetTickCount64();
                if (!manager && (nowTick - lastManagerRetry > 3000)) {
                    lastManagerRetry = nowTick;
                    manager = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
                }

                GlobalSystemMediaTransportControlsSession session{ nullptr };
                if (manager) {
                    session = manager.GetCurrentSession();
                    try {
                        auto sessions = manager.GetSessions();
                        if (sessions) {
                            uint32_t cnt = sessions.Size();
                            for (uint32_t i = 0; i < cnt; ++i) {
                                auto s = sessions.GetAt(i);
                                if (!s) continue;
                                auto pInfo = s.GetPlaybackInfo();
                                if (pInfo && pInfo.PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing) {
                                    session = s;
                                    break;
                                }
                                if (!session) session = s;
                            }
                        }
                    }
                    catch (...) {}
                }

                int mediaCmd = g_pendingMediaCmd.exchange(0);
                if (mediaCmd != 0) {
                    bool smtcOk = false;
                    if (session) {
                        try {
                            if (mediaCmd == 1) smtcOk = session.TryTogglePlayPauseAsync().get();
                            else if (mediaCmd == 2) smtcOk = session.TrySkipNextAsync().get();
                            else if (mediaCmd == 3) smtcOk = session.TrySkipPreviousAsync().get();
                        }
                        catch (...) {}
                    }
                    if (!smtcOk) {
                        if (mediaCmd == 1) SendRawMediaKey(VK_MEDIA_PLAY_PAUSE);
                        else if (mediaCmd == 2) SendRawMediaKey(VK_MEDIA_NEXT_TRACK);
                        else if (mediaCmd == 3) SendRawMediaKey(VK_MEDIA_PREV_TRACK);
                    }
                    Sleep(140);
                }

                if (session) {
                    GlobalSystemMediaTransportControlsSessionMediaProperties props{ nullptr };
                    try {
                        props = session.TryGetMediaPropertiesAsync().get();
                    }
                    catch (...) {}

                    if (props) {
                        handledBySmtc = true;
                        std::wstring title = props.Title().c_str();
                        std::wstring artist = props.Artist().c_str();
                        std::wstring album = props.AlbumTitle().c_str();
                        std::wstring rawSource;
                        try { rawSource = session.SourceAppUserModelId().c_str(); }
                        catch (...) {}

                        std::wstring genreStr;
                        try {
                            auto genres = props.Genres();
                            if (genres && genres.Size() > 0) {
                                genreStr = genres.GetAt(0).c_str();
                                if (genres.Size() > 1) {
                                    genreStr += L", ";
                                    genreStr += genres.GetAt(1).c_str();
                                }
                            }
                        }
                        catch (...) {}

                        if (title.empty()) title = L"Неизвестный трек";
                        if (artist.empty()) artist = L"Активное медиа";
                        if (album.empty()) album = L"Не указан";
                        if (genreStr.empty()) genreStr = L"Музыка";
                        std::wstring sourceApp = PrettifySourceAppName(rawSource);

                        bool hadPrevTrack = !lastTitle.empty();
                        bool trackChanged = (title != lastTitle || artist != lastArtist);
                        if (trackChanged) {
                            coverRecheckTicks = 12;
                            trackChangeTime = winrt::clock::now();
                            if (hadPrevTrack) {
                                prevTrackUpdatedTicks = lastValidUpdatedTicks;
                                waitingNewTimeline = true;
                            }
                        }

                        bool isPlaying = false;
                        try {
                            auto info = session.GetPlaybackInfo();
                            if (info) {
                                isPlaying = (info.PlaybackStatus() ==
                                    GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing);
                            }
                        }
                        catch (...) {}

                        // Сверяем статус SMTC с реальным звуком плеера в микшере Windows (WASAPI)
                        static ULONGLONG s_lastMediaSoundTick = 0;
                        ULONGLONG curMs = GetTickCount64();
                        bool soundNow = IsMediaAppPlayingAudio(rawSource);
                        if (soundNow) s_lastMediaSoundTick = curMs;

                        if (curMs < g_mediaCmdGraceUntil.load()) {
                            // Пока плеер применяет наш клик (450 мс), держим выбранную иконку
                            isPlaying = g_music.isPlaying;
                        }
                        else if (g_music.volume > 0.01f) {
                            if (soundNow) {
                                isPlaying = true; // Звук реально идёт -> точно играет (даже если SMTC залип на Paused)
                            }
                            else if (curMs - s_lastMediaSoundTick > 900) {
                                isPlaying = false; // Тишина больше 0.9 сек -> точно на паузе
                            }
                        }

                        double durSec = 0.0;
                        double posSec = 0.0;
                        try {
                            auto timeline = session.GetTimelineProperties();
                            if (timeline) {
                                if (g_hasSeekRequest.exchange(false)) {
                                    double targetSec = g_seekTargetSeconds.load();
                                    int64_t startTicks = timeline.StartTime().count();
                                    int64_t targetTicks = startTicks + static_cast<int64_t>(targetSec * 10000000.0);
                                    try { session.TryChangePlaybackPositionAsync(targetTicks).get(); }
                                    catch (...) {}
                                    timeline = session.GetTimelineProperties();
                                    waitingNewTimeline = false;
                                }

                                if (timeline) {
                                    durSec = std::chrono::duration<double>(timeline.EndTime() - timeline.StartTime()).count();
                                    if (durSec < 0.0) durSec = 0.0;

                                    double rawPosSec = std::chrono::duration<double>(timeline.Position() - timeline.StartTime()).count();
                                    auto lastUpdated = timeline.LastUpdatedTime();
                                    int64_t curUpdTicks = lastUpdated.time_since_epoch().count();
                                    auto now = winrt::clock::now();

                                    // Считаем таймлайн залипшим ТОЛЬКО если трек сменился, а метка времени осталась ровно от прошлого трека
                                    if (waitingNewTimeline) {
                                        if (curUpdTicks != prevTrackUpdatedTicks || rawPosSec < 2.5) {
                                            waitingNewTimeline = false;
                                        }
                                    }

                                    if (waitingNewTimeline) {
                                        posSec = isPlaying
                                            ? std::chrono::duration<double>(now - trackChangeTime).count()
                                            : 0.0;
                                    }
                                    else {
                                        if (curUpdTicks > 0) lastValidUpdatedTicks = curUpdTicks;
                                        posSec = rawPosSec;
                                        if (isPlaying && durSec > 0.0 && curUpdTicks > 0 && now > lastUpdated) {
                                            double elapsed = std::chrono::duration<double>(now - lastUpdated).count();
                                            if (elapsed >= 0.0 && elapsed < 3600.0) {
                                                posSec += elapsed;
                                            }
                                        }
                                    }

                                    posSec = (durSec > 0.0) ? std::clamp(posSec, 0.0, durSec) : std::max(0.0, posSec);
                                }
                            }
                        }
                        catch (...) {}

                        bool stateChanged = (isPlaying != lastPlaying) || (isPlaying != g_music.isPlaying);
                        bool timeChanged = (static_cast<int>(durSec) != lastDurInt) ||
                            (std::fabs(posSec - GetLivePosition()) > 0.65) ||
                            trackChanged;
                        bool shouldCheckCover = trackChanged || (coverRecheckTicks > 0) || (lastCoverHash == 0);

                        bool coverUpdated = false;
                        bool coverCleared = false;
                        UINT decodedW = 0, decodedH = 0;
                        std::vector<uint8_t> decodedPixels;

                        if (shouldCheckCover && pWicFactory) {
                            if (coverRecheckTicks > 0) --coverRecheckTicks;
                            try {
                                auto thumbRef = props.Thumbnail();
                                if (thumbRef) {
                                    auto stream = thumbRef.OpenReadAsync().get();
                                    uint32_t size = static_cast<uint32_t>(stream.Size());
                                    if (size > 0 && size < 8 * 1024 * 1024) {
                                        DataReader reader(stream);
                                        reader.LoadAsync(size).get();
                                        std::vector<uint8_t> rawBytes(size);
                                        reader.ReadBytes(rawBytes);

                                        uint64_t newHash = HashBytes(rawBytes.data(), rawBytes.size());
                                        if (newHash != lastCoverHash) {
                                            IWICStream* pWicStream = nullptr;
                                            if (SUCCEEDED(pWicFactory->CreateStream(&pWicStream))) {
                                                if (SUCCEEDED(pWicStream->InitializeFromMemory(rawBytes.data(), (DWORD)rawBytes.size()))) {
                                                    IWICBitmapDecoder* pDecoder = nullptr;
                                                    if (SUCCEEDED(pWicFactory->CreateDecoderFromStream(pWicStream, nullptr, WICDecodeMetadataCacheOnDemand, &pDecoder))) {
                                                        IWICBitmapFrameDecode* pFrame = nullptr;
                                                        if (SUCCEEDED(pDecoder->GetFrame(0, &pFrame))) {
                                                            IWICFormatConverter* pConverter = nullptr;
                                                            if (SUCCEEDED(pWicFactory->CreateFormatConverter(&pConverter))) {
                                                                if (SUCCEEDED(pConverter->Initialize(
                                                                    pFrame,
                                                                    GUID_WICPixelFormat32bppPBGRA,
                                                                    WICBitmapDitherTypeNone,
                                                                    nullptr, 0.0f,
                                                                    WICBitmapPaletteTypeCustom))) {
                                                                    UINT w = 0, h = 0;
                                                                    pConverter->GetSize(&w, &h);
                                                                    if (w > 0 && h > 0) {
                                                                        decodedW = w;
                                                                        decodedH = h;
                                                                        decodedPixels.resize(w * h * 4);
                                                                        pConverter->CopyPixels(nullptr, w * 4, (UINT)decodedPixels.size(), decodedPixels.data());
                                                                        coverUpdated = true;
                                                                        lastCoverHash = newHash;
                                                                    }
                                                                }
                                                                pConverter->Release();
                                                            }
                                                            pFrame->Release();
                                                        }
                                                        pDecoder->Release();
                                                    }
                                                }
                                                pWicStream->Release();
                                            }
                                        }
                                    }
                                }
                                else if (lastCoverHash != 0) {
                                    lastCoverHash = 0;
                                    coverCleared = true;
                                }
                            }
                            catch (...) {}
                        }

                        if (trackChanged || stateChanged || timeChanged || coverUpdated || coverCleared) {
                            auto* res = new MusicResult();
                            res->title = title;
                            res->artist = artist;
                            res->album = album;
                            res->genre = genreStr;
                            res->sourceApp = sourceApp;
                            res->isPlaying = isPlaying;
                            res->positionSec = posSec;
                            res->durationSec = durSec;
                            res->clearCover = coverCleared;
                            res->hasNewCover = coverUpdated;
                            if (coverUpdated) {
                                res->coverW = decodedW;
                                res->coverH = decodedH;
                                res->coverPixels = std::move(decodedPixels);
                            }
                            if (trackChanged) res->hasLyrics = true;

                            lastTitle = title;
                            lastArtist = artist;
                            lastPlaying = isPlaying;
                            lastDurInt = static_cast<int>(durSec);

                            if (!PostMessage(hwnd, WM_MUSIC_UPDATED, 0, reinterpret_cast<LPARAM>(res))) {
                                delete res;
                            }
                            if (trackChanged) {
                                FetchLyricsAsync(hwnd, artist, title);
                            }
                        }
                    }
                }
            }
            catch (...) {
                manager = nullptr;
            }
#endif

            if (!handledBySmtc) {
                int mediaCmd = g_pendingMediaCmd.exchange(0);
                if (mediaCmd == 1) SendRawMediaKey(VK_MEDIA_PLAY_PAUSE);
                else if (mediaCmd == 2) SendRawMediaKey(VK_MEDIA_NEXT_TRACK);
                else if (mediaCmd == 3) SendRawMediaKey(VK_MEDIA_PREV_TRACK);

                std::wstring fbTitle, fbArtist, fbSource;
                bool fbPlaying = false;
                if (PollFallbackWin32Media(fbTitle, fbArtist, fbSource, fbPlaying)) {
                    if (GetTickCount64() < g_mediaCmdGraceUntil.load()) {
                        fbPlaying = g_music.isPlaying;
                    }
                    bool trackChanged = (fbTitle != lastTitle || fbArtist != lastArtist);
                    bool stateChanged = (fbPlaying != lastPlaying) || (fbPlaying != g_music.isPlaying);
                    if (trackChanged || stateChanged) {
                        auto* res = new MusicResult();
                        res->title = fbTitle;
                        res->artist = fbArtist;
                        res->album = L"Не указан";
                        res->genre = L"Музыка";
                        res->sourceApp = fbSource;
                        res->isPlaying = fbPlaying;
                        res->positionSec = 0.0;
                        res->durationSec = 0.0;
                        res->clearCover = (lastCoverHash != 0);
                        lastCoverHash = 0;
                        if (trackChanged) res->hasLyrics = true;

                        lastTitle = fbTitle;
                        lastArtist = fbArtist;
                        lastPlaying = fbPlaying;

                        if (!PostMessage(hwnd, WM_MUSIC_UPDATED, 0, reinterpret_cast<LPARAM>(res))) {
                            delete res;
                        }
                        if (trackChanged) {
                            FetchLyricsAsync(hwnd, fbArtist, fbTitle);
                        }
                    }
                }
                else if (!lastTitle.empty()) {
                    lastTitle.clear();
                    lastArtist.clear();
                    lastPlaying = false;
                    lastDurInt = -1;
                    lastCoverHash = 0;
                    coverRecheckTicks = 0;

                    auto* res = new MusicResult();
                    res->title = L"Нет активного трека";
                    res->artist = L"Запустите музыку в браузере или плеере";
                    res->album = L"—";
                    res->genre = L"—";
                    res->sourceApp = L"Ожидание";
                    res->isPlaying = false;
                    res->positionSec = 0.0;
                    res->durationSec = 0.0;
                    res->clearCover = true;
                    res->hasLyrics = true;
                    if (!PostMessage(hwnd, WM_MUSIC_UPDATED, 0, reinterpret_cast<LPARAM>(res))) {
                        delete res;
                    }
                }
            }

            for (int i = 0; i < 5 && g_running; ++i) {
                if (g_forceMusicPoll.exchange(false)) break;
                Sleep(50);
            }
        }

        if (pWicFactory) pWicFactory->Release();
        }).detach();
}

// --- Живая интерполяция таймлайна и караоке ---
inline double GetLivePosition() {
    double pos = g_music.positionSec;
    if (g_music.isPlaying && !g_state.isDraggingTimeline && g_music.positionTick != 0) {
        pos += static_cast<double>(GetTickCount64() - g_music.positionTick) / 1000.0;
    }
    if (g_music.durationSec > 0.0) pos = std::clamp(pos, 0.0, g_music.durationSec);
    return pos < 0.0 ? 0.0 : pos;
}

inline int GetLyricIndex(double lyricPos) {
    int idx = -1;
    for (size_t i = 0; i < g_music.lyrics.size(); ++i) {
        if (lyricPos >= g_music.lyrics[i].timeSec) idx = static_cast<int>(i);
        else break;
    }
    return idx;
}

struct LyricView {
    bool valid = false;
    int index = -1;
    std::wstring text;
    double elapsed = 0.0;
    double duration = 0.0;
};

inline LyricView GetCurrentLyric(double livePos) {
    LyricView v;
    const double lyricPos = livePos + LYRIC_LOOKAHEAD_SEC + (g_cfg.lyricOffsetMs / 1000.0);
    v.index = GetLyricIndex(lyricPos);
    if (v.index < 0) return v;

    const size_t i = static_cast<size_t>(v.index);
    const double start = g_music.lyrics[i].timeSec;
    double end;
    if (i + 1 < g_music.lyrics.size()) end = g_music.lyrics[i + 1].timeSec;
    else if (g_music.durationSec > start) end = g_music.durationSec;
    else end = start + 5.0;

    v.valid = true;
    v.text = g_music.lyrics[i].text;
    v.elapsed = std::max(0.0, lyricPos - start);
    v.duration = std::max(0.3, end - start);
    return v;
}

struct LyricWordSpan {
    UINT32 start = 0;
    UINT32 length = 0;
    double weight = 1.0;
};

inline void EnsureHeroTextFormats() {
    if (!g_pTextFormatHeroLyric && g_pDWriteFactory) {
        g_pDWriteFactory->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_BOLD,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 17.5f, L"ru-ru", &g_pTextFormatHeroLyric);
        if (g_pTextFormatHeroLyric) {
            g_pTextFormatHeroLyric->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            g_pTextFormatHeroLyric->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            g_pTextFormatHeroLyric->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }
    }
    if (!g_pTextFormatHeroTitle && g_pDWriteFactory) {
        g_pDWriteFactory->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_BOLD,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 18.0f, L"ru-ru", &g_pTextFormatHeroTitle);
        if (g_pTextFormatHeroTitle) {
            g_pTextFormatHeroTitle->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            g_pTextFormatHeroTitle->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            g_pTextFormatHeroTitle->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }
    }
}

inline void DrawHighlightedLyric(int slot, const LyricView& lyric, IDWriteTextFormat* textFormat,
    const D2D1_RECT_F& rect, bool centerWhenFits = false) {
    if (!lyric.valid || lyric.text.empty() || !textFormat) return;

    const float boxWidth = rect.right - rect.left;
    const float boxHeight = rect.bottom - rect.top;
    if (boxWidth <= 2.0f || boxHeight <= 2.0f) return;

    std::vector<LyricWordSpan> words;
    UINT32 n = static_cast<UINT32>(lyric.text.size());
    UINT32 i = 0;
    while (i < n) {
        while (i < n && iswspace(lyric.text[i])) ++i;
        if (i >= n) break;
        UINT32 start = i;
        while (i < n && !iswspace(lyric.text[i])) ++i;
        UINT32 len = i - start;
        words.push_back({ start, len, static_cast<double>(len) + 1.8 });
    }

    if (words.empty()) {
        DrawScrollingText(slot, lyric.text, textFormat, rect, g_pBrushAccent);
        return;
    }

    double totalWeight = 0.0;
    for (const auto& w : words) totalWeight += w.weight;

    double vocalSpan = std::clamp(lyric.duration * 0.85, 0.35, std::max(1.2, words.size() * 0.62));
    double progress = std::clamp(lyric.elapsed / vocalSpan, 0.0, 0.9999);
    double targetWeight = progress * totalWeight;

    size_t activeIdx = words.size() - 1;
    double accum = 0.0;
    for (size_t k = 0; k < words.size(); ++k) {
        if (targetWeight <= accum + words[k].weight) {
            activeIdx = k;
            break;
        }
        accum += words[k].weight;
    }

    IDWriteTextLayout* pLayout = nullptr;
    if (FAILED(g_pDWriteFactory->CreateTextLayout(
        lyric.text.c_str(), n, textFormat, 10000.0f, boxHeight, &pLayout))) {
        return;
    }
    pLayout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);

    const LyricWordSpan& activeWord = words[activeIdx];
    DWRITE_TEXT_RANGE activeRange = { activeWord.start, activeWord.length };

    if (activeWord.start > 0) {
        DWRITE_TEXT_RANGE passedRange = { 0, activeWord.start };
        pLayout->SetDrawingEffect(g_pBrushText, passedRange);
    }
    pLayout->SetFontWeight(DWRITE_FONT_WEIGHT_BOLD, activeRange);
    pLayout->SetDrawingEffect(g_pBrushAccent, activeRange);

    DWRITE_TEXT_METRICS metrics = {};
    pLayout->GetMetrics(&metrics);
    const float textWidth = metrics.width;

    static int s_lastLineIdx[2] = { -1, -1 };
    static float s_curScroll[2] = { 0.0f, 0.0f };
    int slotIdx = (slot == SLOT_COMPACT) ? 0 : 1;

    float targetScroll = 0.0f;
    float centerOffset = 0.0f;
    if (textWidth > boxWidth) {
        float approxWordPos = textWidth * static_cast<float>(activeIdx + 0.5) / static_cast<float>(words.size());
        float anchor = boxWidth * 0.5f;
        targetScroll = std::clamp(approxWordPos - anchor, 0.0f, textWidth - boxWidth);
    }
    else if (centerWhenFits) {
        centerOffset = (boxWidth - textWidth) * 0.5f;
    }

    if (s_lastLineIdx[slotIdx] != lyric.index) {
        s_lastLineIdx[slotIdx] = lyric.index;
        s_curScroll[slotIdx] = targetScroll;
    }
    else {
        s_curScroll[slotIdx] = Lerp(s_curScroll[slotIdx], targetScroll, 0.20f);
    }

    if (g_music.isPlaying) {
        g_hasScrolling = true;
    }

    float drawX = rect.left + centerOffset - s_curScroll[slotIdx];
    pLayout->SetMaxWidth(textWidth + 16.0f);
    pLayout->SetMaxHeight(boxHeight);

    g_pRT->PushAxisAlignedClip(rect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    IDWriteTextLayout* pGlowLayout = nullptr;
    if (SUCCEEDED(g_pDWriteFactory->CreateTextLayout(
        lyric.text.c_str(), n, textFormat, 10000.0f, boxHeight, &pGlowLayout))) {

        pGlowLayout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        pGlowLayout->SetFontWeight(DWRITE_FONT_WEIGHT_BOLD, activeRange);

        ID2D1SolidColorBrush* pGlowBrush = nullptr;
        g_pRT->CreateSolidColorBrush(ColorFromRef(GetActiveAccentRef(), 0.28f), &pGlowBrush);
        if (pGlowBrush) {
            pGlowLayout->SetDrawingEffect(pGlowBrush, activeRange);
            g_pRT->DrawTextLayout(D2D1::Point2F(drawX - 1.2f, rect.top), pGlowLayout, pGlowBrush);
            g_pRT->DrawTextLayout(D2D1::Point2F(drawX + 1.2f, rect.top), pGlowLayout, pGlowBrush);
            g_pRT->DrawTextLayout(D2D1::Point2F(drawX, rect.top - 1.2f), pGlowLayout, pGlowBrush);
            g_pRT->DrawTextLayout(D2D1::Point2F(drawX, rect.top + 1.2f), pGlowLayout, pGlowBrush);
            pGlowBrush->Release();
        }
        pGlowLayout->Release();
    }

    g_pRT->DrawTextLayout(D2D1::Point2F(drawX, rect.top), pLayout, centerWhenFits ? g_pBrushTextMuted : g_pBrushText);

    g_pRT->PopAxisAlignedClip();
    pLayout->Release();
}

// --- Векторные кнопки плеера (белая круглая Play/Pause как на макете) ---
inline void DrawRoundedTriangle(D2D1_POINT_2F p1, D2D1_POINT_2F p2, D2D1_POINT_2F p3, ID2D1Brush* brush) {
    ID2D1PathGeometry* pGeo = nullptr;
    if (SUCCEEDED(g_pD2DFactory->CreatePathGeometry(&pGeo))) {
        ID2D1GeometrySink* pSink = nullptr;
        if (SUCCEEDED(pGeo->Open(&pSink))) {
            pSink->BeginFigure(p1, D2D1_FIGURE_BEGIN_FILLED);
            pSink->AddLine(p2);
            pSink->AddLine(p3);
            pSink->EndFigure(D2D1_FIGURE_END_CLOSED);
            pSink->Close();
            pSink->Release();
            g_pRT->FillGeometry(pGeo, brush);
            if (g_pRoundStrokeStyle) {
                g_pRT->DrawGeometry(pGeo, brush, 1.4f, g_pRoundStrokeStyle);
            }
        }
        pGeo->Release();
    }
}

inline void DrawMediaTransportButtons(const D2D1_RECT_F& prevRect, const D2D1_RECT_F& playRect,
    const D2D1_RECT_F& nextRect, const POINT& mp) {
    // 1. Prev (|<)
        {
            bool hot = PtInRectF(prevRect, mp.x, mp.y);
            if (hot) FillRR(prevRect, 8.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.12f));
            float cx = (prevRect.left + prevRect.right) * 0.5f;
            float cy = (prevRect.top + prevRect.bottom) * 0.5f;
            ID2D1Brush* fg = hot ? g_pBrushAccent : g_pBrushText;

            D2D1_RECT_F bar = D2D1::RectF(cx - 5.2f, cy - 4.8f, cx - 3.6f, cy + 4.8f);
            g_pRT->FillRoundedRectangle(D2D1::RoundedRect(bar, 0.8f, 0.8f), fg);
            DrawRoundedTriangle(
                D2D1::Point2F(cx + 4.4f, cy - 4.2f),
                D2D1::Point2F(cx - 1.8f, cy),
                D2D1::Point2F(cx + 4.4f, cy + 4.2f),
                fg
            );
        }

        // 2. Play / Pause — белый круг с тёмной иконкой
        {
            bool hot = PtInRectF(playRect, mp.x, mp.y);
            float cx = (playRect.left + playRect.right) * 0.5f;
            float cy = (playRect.top + playRect.bottom) * 0.5f;
            float rad = std::min(playRect.right - playRect.left, playRect.bottom - playRect.top) * 0.5f;

            g_pBrushIcon->SetColor(hot ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f) : D2D1::ColorF(0.94f, 0.95f, 0.98f, 0.96f));
            g_pRT->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad, rad), g_pBrushIcon);

            g_pBrushIcon->SetColor(D2D1::ColorF(0.08f, 0.08f, 0.10f, 1.0f));
            if (g_music.isPlaying) {
                D2D1_RECT_F bar1 = D2D1::RectF(cx - 4.2f, cy - 5.2f, cx - 1.4f, cy + 5.2f);
                D2D1_RECT_F bar2 = D2D1::RectF(cx + 1.4f, cy - 5.2f, cx + 4.2f, cy + 5.2f);
                g_pRT->FillRoundedRectangle(D2D1::RoundedRect(bar1, 1.2f, 1.2f), g_pBrushIcon);
                g_pRT->FillRoundedRectangle(D2D1::RoundedRect(bar2, 1.2f, 1.2f), g_pBrushIcon);
            }
            else {
                DrawRoundedTriangle(
                    D2D1::Point2F(cx - 3.0f, cy - 5.0f),
                    D2D1::Point2F(cx + 5.2f, cy),
                    D2D1::Point2F(cx - 3.0f, cy + 5.0f),
                    g_pBrushIcon
                );
            }
        }

        // 3. Next (>|)
        {
            bool hot = PtInRectF(nextRect, mp.x, mp.y);
            if (hot) FillRR(nextRect, 8.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.12f));
            float cx = (nextRect.left + nextRect.right) * 0.5f;
            float cy = (nextRect.top + nextRect.bottom) * 0.5f;
            ID2D1Brush* fg = hot ? g_pBrushAccent : g_pBrushText;

            DrawRoundedTriangle(
                D2D1::Point2F(cx - 4.4f, cy - 4.2f),
                D2D1::Point2F(cx + 1.8f, cy),
                D2D1::Point2F(cx - 4.4f, cy + 4.2f),
                fg
            );
            D2D1_RECT_F bar = D2D1::RectF(cx + 3.6f, cy - 4.8f, cx + 5.2f, cy + 4.8f);
            g_pRT->FillRoundedRectangle(D2D1::RoundedRect(bar, 0.8f, 0.8f), fg);
        }
}

// --- Отрисовка обновлённого Плеера и меню «⋯» ---
inline void DrawMusicTab(float left, float top, float right, double livePos, const LyricView& curLyric, const POINT& mp) {
    EnsureHeroTextFormats();

    if (!g_music.isSwipingCover && std::fabs(g_music.swipeOffsetPx) > 0.2f) {
        g_music.swipeOffsetPx = Lerp(g_music.swipeOffsetPx, 0.0f, 0.28f);
        g_hasScrolling = true;
    }

    // Атмосферный фон из обложки трека
    if (g_cfg.fxVinylBackdrop && g_pAlbumBitmap) {
        D2D1_RECT_F bgRect = D2D1::RectF(left + 4.0f, top + 36.0f, right - 4.0f, top + g_state.curH - 4.0f);
        g_pRT->PushAxisAlignedClip(bgRect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        D2D1_RECT_F stretchR = D2D1::RectF(left - 20.0f, top - 40.0f, right + 20.0f, top + g_state.curH + 40.0f);
        g_pRT->DrawBitmap(g_pAlbumBitmap, stretchR, 0.16f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        FillRR(bgRect, 14.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.36f));
        g_pRT->PopAxisAlignedClip();
    }

    // Кнопка меню «⋯» (или «×» когда меню открыто)
    D2D1_RECT_F moreBtn = GetMusicMoreBtnRect();
    bool hotMore = PtInRectF(moreBtn, mp.x, mp.y);
    if (hotMore || g_state.isMusicMenuOpen) {
        FillRR(moreBtn, 8.0f, g_state.isMusicMenuOpen
            ? ColorFromRef(GetActiveAccentRef(), 0.26f)
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.12f));
    }
    const wchar_t* moreLbl = g_state.isMusicMenuOpen ? L"\u2715" : L"\u22EF";
    g_pRT->DrawText(moreLbl, (UINT32)wcslen(moreLbl), g_pTextFormatTitle, moreBtn,
        (g_state.isMusicMenuOpen || hotMore) ? g_pBrushAccent : g_pBrushTextMuted);

    // ==================== РЕЖИМ МЕНЮ «⋯» ====================
    if (g_state.isMusicMenuOpen) {
        const wchar_t* subNames[3] = { L"\u24D8 О треке", L"\U0001F3A7 Звук", L"\U0001F4E4 Поделиться" };
        for (int i = 0; i < 3; ++i) {
            D2D1_RECT_F sr = GetMusicSubTabRect(i);
            bool act = (g_music.menuSubTab == i);
            bool hot = PtInRectF(sr, mp.x, mp.y);
            FillRR(sr, 8.0f, act ? ColorFromRef(GetActiveAccentRef(), 0.24f) : D2D1::ColorF(1, 1, 1, hot ? 0.12f : 0.06f));
            if (act) g_pRT->DrawRoundedRectangle(D2D1::RoundedRect(sr, 8.0f, 8.0f), g_pBrushAccent, 1.0f);
            g_pRT->DrawText(subNames[i], (UINT32)wcslen(subNames[i]), g_pTextFormatTime, sr, act ? g_pBrushAccent : g_pBrushText);
        }

        if (g_music.menuSubTab == 0) {
            // Вкладка «О треке»
            D2D1_RECT_F infoCard = D2D1::RectF(left + 16.0f, top + 70.0f, right - 16.0f, top + 150.0f);
            FillRR(infoCard, 12.0f, D2D1::ColorF(0.08f, 0.08f, 0.10f, 0.90f));
            g_pRT->DrawRoundedRectangle(D2D1::RoundedRect(infoCard, 12.0f, 12.0f), g_pBrushBorder, 1.0f);

            struct RowInfo { const wchar_t* k; std::wstring v; } rows[4] = {
                { L"Длительность", FormatTime(livePos) + L" / " + FormatTime(g_music.durationSec) },
                { L"Жанр / Тип",   g_music.genre },
                { L"Источник",     g_music.sourceApp },
                { L"Альбом",       g_music.album }
            };
            for (int r = 0; r < 4; ++r) {
                float ry = infoCard.top + 6.0f + r * 17.5f;
                g_pRT->DrawText(rows[r].k, (UINT32)wcslen(rows[r].k), g_pTextFormatSmallMuted,
                    D2D1::RectF(infoCard.left + 12.0f, ry, infoCard.left + 112.0f, ry + 16.0f), g_pBrushTextMuted);
                DrawClippedText(rows[r].v, g_pTextFormatLeftSub,
                    D2D1::RectF(infoCard.left + 116.0f, ry, infoCard.right - 12.0f, ry + 16.0f), g_pBrushText);
            }

            DrawClippedText(g_music.artist + L" — " + g_music.title, g_pTextFormatSmallMuted,
                D2D1::RectF(left + 18.0f, top + 156.0f, right - 162.0f, top + 178.0f), g_pBrushTextMuted);

            D2D1_RECT_F copyBtn = GetCopyTrackBtnRect();
            bool hotCopy = PtInRectF(copyBtn, mp.x, mp.y);
            FillRR(copyBtn, 7.0f, D2D1::ColorF(1, 1, 1, hotCopy ? 0.16f : 0.08f));
            g_pRT->DrawText(L"Копировать название", 19, g_pTextFormatTime, copyBtn, hotCopy ? g_pBrushAccent : g_pBrushText);
        }
        else if (g_music.menuSubTab == 1) {
            // Вкладка «Звук» (выбор устройства вывода)
            int maxSc = std::max(0, static_cast<int>(g_audioDevices.size()) - 3);
            g_music.audioDevScroll = std::clamp(g_music.audioDevScroll, 0, maxSc);

            for (int s = 0; s < 3; ++s) {
                int idx = g_music.audioDevScroll + s;
                if (idx >= static_cast<int>(g_audioDevices.size())) break;
                const auto& dev = g_audioDevices[idx];

                D2D1_RECT_F rowR = GetAudioDeviceRowRect(s);
                bool hot = PtInRectF(rowR, mp.x, mp.y);
                FillRR(rowR, 9.0f, dev.isDefault
                    ? ColorFromRef(GetActiveAccentRef(), 0.22f)
                    : D2D1::ColorF(0.09f, 0.09f, 0.10f, hot ? 0.98f : 0.85f));
                g_pRT->DrawRoundedRectangle(D2D1::RoundedRect(rowR, 9.0f, 9.0f),
                    dev.isDefault ? g_pBrushAccent : g_pBrushBorder, 1.0f);

                const wchar_t* devIcon = (dev.kind == 2) ? L"\U0001F4F6" : (dev.kind == 1 ? L"\U0001F3A7" : L"\U0001F50A");
                const wchar_t* kindTag = (dev.kind == 2) ? L"Bluetooth" : (dev.kind == 1 ? L"Наушники" : L"Колонки");

                g_pRT->DrawText(devIcon, (UINT32)wcslen(devIcon), g_pTextFormatSub,
                    D2D1::RectF(rowR.left + 6.0f, rowR.top, rowR.left + 30.0f, rowR.bottom),
                    dev.isDefault ? g_pBrushAccent : g_pBrushText);

                DrawClippedText(dev.name, g_pTextFormatLeftSub,
                    D2D1::RectF(rowR.left + 32.0f, rowR.top, rowR.right - 92.0f, rowR.bottom),
                    dev.isDefault ? g_pBrushText : g_pBrushTextMuted);

                std::wstring rightBadge = dev.isDefault ? (std::wstring(kindTag) + L" \u2713") : kindTag;
                g_pRT->DrawText(rightBadge.c_str(), (UINT32)rightBadge.size(), g_pTextFormatRightSub,
                    D2D1::RectF(rowR.right - 90.0f, rowR.top, rowR.right - 10.0f, rowR.bottom),
                    dev.isDefault ? g_pBrushAccent : g_pBrushTextMuted);
            }
        }
        else {
            // Вкладка «Поделиться»: предпросмотр карточки с обложкой и названием
            D2D1_RECT_F card = GetShareCardRect();
            bool hotCard = PtInRectF(card, mp.x, mp.y);

            g_pRT->PushAxisAlignedClip(card, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            FillRR(card, 12.0f, D2D1::ColorF(0.08f, 0.08f, 0.10f, 0.94f));
            if (g_pAlbumBitmap) {
                D2D1_RECT_F bgR = D2D1::RectF(card.left - 12.0f, card.top - 40.0f, card.right + 12.0f, card.bottom + 40.0f);
                g_pRT->DrawBitmap(g_pAlbumBitmap, bgR, 0.22f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                FillRR(card, 12.0f, D2D1::ColorF(0.04f, 0.04f, 0.06f, 0.55f));
            }
            g_pRT->PopAxisAlignedClip();

            g_pRT->DrawRoundedRectangle(D2D1::RoundedRect(card, 12.0f, 12.0f),
                hotCard ? g_pBrushAccent : g_pBrushBorder, hotCard ? 1.3f : 1.0f);

            D2D1_RECT_F cCover = D2D1::RectF(card.left + 14.0f, card.top + 14.0f, card.left + 80.0f, card.top + 80.0f);
            g_pRT->FillRoundedRectangle(D2D1::RoundedRect(cCover, 10.0f, 10.0f), g_pBrushInputBg);
            if (g_pAlbumBitmap) {
                DrawRoundedBitmap(g_pAlbumBitmap, cCover, 10.0f);
            }
            else {
                g_pRT->DrawText(L"\u266B", 1, g_pTextFormatTitle, cCover, g_pBrushAccent);
            }

            DrawClippedText(g_music.title, g_pTextFormatLeftTitle,
                D2D1::RectF(card.left + 92.0f, card.top + 22.0f, card.right - 14.0f, card.top + 44.0f), g_pBrushText);
            DrawClippedText(g_music.artist, g_pTextFormatLeftSub,
                D2D1::RectF(card.left + 92.0f, card.top + 44.0f, card.right - 14.0f, card.top + 64.0f), g_pBrushTextMuted);

            std::wstring wm = L"Island \u00B7 " + g_music.sourceApp;
            DrawClippedText(wm, g_pTextFormatSmallMuted,
                D2D1::RectF(card.left + 14.0f, card.bottom - 20.0f, card.right - 150.0f, card.bottom - 4.0f), g_pBrushTextMuted);

            D2D1_RECT_F hintPill = D2D1::RectF(card.right - 144.0f, card.bottom - 26.0f, card.right - 10.0f, card.bottom - 6.0f);
            FillRR(hintPill, 7.0f, hotCard ? ColorFromRef(GetActiveAccentRef(), 0.32f) : D2D1::ColorF(1, 1, 1, 0.10f));
            g_pRT->DrawText(L"Копировать карточку", 19, g_pTextFormatTime, hintPill, hotCard ? g_pBrushAccent : g_pBrushText);
        }

        // Нижняя панель внутри меню «⋯»: кнопки + громкость
        DrawMediaTransportButtons(GetPrevBtnRect(), GetPlayBtnRect(), GetNextBtnRect(), mp);

        D2D1_RECT_F sliderHit = GetVolumeSliderRect();
        float trackY = (sliderHit.top + sliderHit.bottom) * 0.5f;
        D2D1_RECT_F trackBg = D2D1::RectF(sliderHit.left, trackY - 3.0f, sliderHit.right, trackY + 3.0f);
        g_pRT->FillRoundedRectangle(D2D1::RoundedRect(trackBg, 3.0f, 3.0f), g_pBrushInputBg);
        g_pRT->DrawRoundedRectangle(D2D1::RoundedRect(trackBg, 3.0f, 3.0f), g_pBrushBorder, 1.0f);

        float fillRight = sliderHit.left + (sliderHit.right - sliderHit.left) * g_music.volume;
        if (fillRight > sliderHit.left + 2.0f) {
            D2D1_RECT_F trackFill = D2D1::RectF(sliderHit.left, trackY - 3.0f, fillRight, trackY + 3.0f);
            g_pRT->FillRoundedRectangle(D2D1::RoundedRect(trackFill, 3.0f, 3.0f), g_pBrushAccent);
        }
        g_pRT->FillEllipse(D2D1::Ellipse(D2D1::Point2F(fillRight, trackY), 6.0f, 6.0f), g_pBrushText);

        int volPct = static_cast<int>(std::round(g_music.volume * 100.0f));
        std::wstring volStr = std::to_wstring(volPct) + L"%";
        g_pRT->DrawText(volStr.c_str(), (UINT32)volStr.size(), g_pTextFormatTime,
            D2D1::RectF(sliderHit.right + 4.0f, sliderHit.top, right - 12.0f, sliderHit.bottom), g_pBrushTextMuted);
        return;
    }

    // ==================== ГЛАВНЫЙ ЭКРАН ПЛЕЕРА ====================
    // 1. Верхняя мелкая строка по центру + мини-эквалайзер рядом
    // Кнопка «±» слева — быстрая подстройка задержки строк
    {
        D2D1_RECT_F syncBtn = GetMusicSyncBtnRect();
        bool hotSync = PtInRectF(syncBtn, mp.x, mp.y);
        bool hasOffset = (g_cfg.lyricOffsetMs != 0);
        if (hotSync || g_music.isSyncOpen || hasOffset) {
            FillRR(syncBtn, 8.0f, g_music.isSyncOpen
                ? ColorFromRef(GetActiveAccentRef(), 0.26f)
                : D2D1::ColorF(1.0f, 1.0f, 1.0f, hotSync ? 0.14f : 0.06f));
        }
        g_pRT->DrawText(L"\u00B1", 1, g_pTextFormatTitle, syncBtn,
            (g_music.isSyncOpen || hasOffset || hotSync) ? g_pBrushAccent : g_pBrushTextMuted);
}

    // 1. Либо панель подстройки задержки строк, либо название/исполнитель + эквалайзер
    if (g_music.isSyncOpen) {
        std::wstring curOffStr = FormatLyricOffset(g_cfg.lyricOffsetMs);
        const wchar_t* stepLbls[5] = { L"\u22120.5", L"\u22120.1", curOffStr.c_str(), L"+0.1", L"+0.5" };
        for (int i = 0; i < 5; ++i) {
            D2D1_RECT_F sr = GetLyricSyncStepRect(i);
            bool hot = PtInRectF(sr, mp.x, mp.y);
            bool isCenter = (i == 2);
            FillRR(sr, 7.0f, isCenter
                ? ColorFromRef(GetActiveAccentRef(), hot ? 0.34f : 0.20f)
                : D2D1::ColorF(1.0f, 1.0f, 1.0f, hot ? 0.18f : 0.08f));
            if (isCenter || hot) {
                g_pRT->DrawRoundedRectangle(D2D1::RoundedRect(sr, 7.0f, 7.0f), g_pBrushAccent, 1.0f);
            }
            g_pRT->DrawText(stepLbls[i], (UINT32)wcslen(stepLbls[i]), g_pTextFormatTime, sr,
                (isCenter || hot) ? g_pBrushAccent : g_pBrushText);
        }
    }
    else {
        std::wstring topSmallText = curLyric.valid
            ? (g_music.title + L"  \u00B7  " + g_music.artist)
            : g_music.artist;

        float headerLeft = left + 48.0f;
        float headerRight = right - 48.0f;
        float headerMaxW = std::max(40.0f, headerRight - headerLeft - 24.0f);
        float measuredHeaderW = 0.0f;

        IDWriteTextLayout* pHdrLayout = nullptr;
        if (SUCCEEDED(g_pDWriteFactory->CreateTextLayout(
            topSmallText.c_str(), (UINT32)topSmallText.size(), g_pTextFormatSub, 1000.0f, 20.0f, &pHdrLayout))) {
            DWRITE_TEXT_METRICS m = {};
            pHdrLayout->GetMetrics(&m);
            measuredHeaderW = std::min(m.width, headerMaxW);
            pHdrLayout->Release();
        }

        float eqW = (g_cfg.showEqualizer && g_music.isPlaying) ? 20.0f : 0.0f;
        float groupLeft = (headerLeft + headerRight - (measuredHeaderW + eqW)) * 0.5f;
        D2D1_RECT_F topSubRect = D2D1::RectF(groupLeft, top + 43.0f, groupLeft + measuredHeaderW + 4.0f, top + 62.0f);
        DrawClippedText(topSmallText, g_pTextFormatLeftSub, topSubRect, g_pBrushTextMuted);

        if (eqW > 0.0f) {
            DrawMiniEqualizer(groupLeft + measuredHeaderW + 24.0f, top + 52.5f, true);
        }
    }

    // 2. Главная крупная строка по центру на всю ширину
    D2D1_RECT_F heroRect = D2D1::RectF(left + 18.0f, top + 64.0f, right - 18.0f, top + 100.0f);
    if (curLyric.valid) {
        DrawHighlightedLyric(SLOT_LYRICS, curLyric,
            g_pTextFormatHeroLyric ? g_pTextFormatHeroLyric : g_pTextFormatLyrics,
            heroRect, true);
    }
    else {
        DrawScrollingText(SLOT_TITLE, g_music.title,
            g_pTextFormatHeroTitle ? g_pTextFormatHeroTitle : g_pTextFormatTitle,
            heroRect, g_pBrushText);
    }

    // 3. Нижний ряд: круглая обложка слева | 0:36 --- -1:33 | кнопки |< (||) >| справа
    D2D1_RECT_F coverRect = GetCoverRect();
    float coverRad = (coverRect.right - coverRect.left) * 0.5f;
    D2D1_ROUNDED_RECT coverRound = D2D1::RoundedRect(coverRect, coverRad, coverRad);
    g_pRT->FillRoundedRectangle(coverRound, g_pBrushInputBg);

    if (g_pAlbumBitmap) {
        DrawRoundedBitmap(g_pAlbumBitmap, coverRect, coverRad);
    }
    else {
        g_pRT->DrawText(L"\u266B", 1, g_pTextFormatTitle, coverRect, g_pBrushAccent);
    }

    bool hotCover = PtInRectF(coverRect, mp.x, mp.y);
    if (hotCover || g_music.isSwipingCover) {
        FillRR(coverRect, coverRad, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.45f));
        const wchar_t* badgeTxt = g_music.isSwipingCover
            ? ((g_music.swipeOffsetPx < -10.0f) ? L"\u23ED" : (g_music.swipeOffsetPx > 10.0f ? L"\u23EE" : L"\u2194"))
            : (g_music.isPlaying ? L"\u23F8" : L"\u25B6");
        g_pRT->DrawText(badgeTxt, (UINT32)wcslen(badgeTxt), g_pTextFormatTime, coverRect, g_pBrushText);
    }
    g_pRT->DrawRoundedRectangle(coverRound, hotCover ? g_pBrushAccent : g_pBrushBorder, 1.0f);

    // Таймлайн + прошедшее и оставшееся время (-1:33)
    D2D1_RECT_F tlRect = GetTimelineSliderRect();
    float tlY = (tlRect.top + tlRect.bottom) * 0.5f;

    std::wstring curTimeStr = FormatTime(livePos);
    double remSec = std::max(0.0, g_music.durationSec - livePos);
    std::wstring remTimeStr = (g_music.durationSec > 0.1) ? (L"-" + FormatTime(remSec)) : L"0:00";

    g_pRT->DrawText(curTimeStr.c_str(), (UINT32)curTimeStr.size(), g_pTextFormatTime,
        D2D1::RectF(left + 56.0f, tlRect.top, tlRect.left - 3.0f, tlRect.bottom), g_pBrushTextMuted);
    g_pRT->DrawText(remTimeStr.c_str(), (UINT32)remTimeStr.size(), g_pTextFormatTime,
        D2D1::RectF(tlRect.right + 3.0f, tlRect.top, right - 114.0f, tlRect.bottom), g_pBrushTextMuted);

    D2D1_RECT_F tlTrackBg = D2D1::RectF(tlRect.left, tlY - 2.2f, tlRect.right, tlY + 2.2f);
    g_pRT->FillRoundedRectangle(D2D1::RoundedRect(tlTrackBg, 2.2f, 2.2f), g_pBrushInputBg);

    float progress = (g_music.durationSec > 0.1)
        ? static_cast<float>(std::clamp(livePos / g_music.durationSec, 0.0, 1.0))
        : 0.0f;
    float tlFillRight = tlRect.left + (tlRect.right - tlRect.left) * progress;

    if (tlFillRight > tlRect.left + 1.5f) {
        D2D1_RECT_F tlTrackFill = D2D1::RectF(tlRect.left, tlY - 2.2f, tlFillRight, tlY + 2.2f);
        g_pRT->FillRoundedRectangle(D2D1::RoundedRect(tlTrackFill, 2.2f, 2.2f), g_pBrushAccent);
    }

    if (g_state.isDraggingTimeline || PtInRectF(tlRect, mp.x, mp.y)) {
        g_pRT->FillEllipse(D2D1::Ellipse(D2D1::Point2F(tlFillRight, tlY), 4.8f, 4.8f), g_pBrushText);
    }

    // Кнопки управления справа
    DrawMediaTransportButtons(GetPrevBtnRect(), GetPlayBtnRect(), GetNextBtnRect(), mp);
}

// --- Обработчик всех кликов во вкладке Плеера ---
inline bool HandleMusicTabMouseDown(HWND hwnd, int mouseX, int mouseY) {
    // 1. Кнопка «⋯» (открыть / закрыть меню)
    if (PtInRectF(GetMusicMoreBtnRect(), mouseX, mouseY)) {
        g_state.isMusicMenuOpen = !g_state.isMusicMenuOpen;
        if (g_state.isMusicMenuOpen) {
            g_music.isSyncOpen = false;
            RefreshAudioOutputDevices();
        }
        UpdateTargets();
        RenderIsland(hwnd);
        return true;
    }

    // 2. Кнопки Prev / Play / Next работают и на главном экране, и внутри меню «⋯»
    if (PtInRectF(GetPrevBtnRect(), mouseX, mouseY)) {
        SendMediaKey(VK_MEDIA_PREV_TRACK);
        return true;
    }
    if (PtInRectF(GetPlayBtnRect(), mouseX, mouseY)) {
        SendMediaKey(VK_MEDIA_PLAY_PAUSE);
        g_music.positionSec = GetLivePosition();
        g_music.positionTick = GetTickCount64();
        g_music.isPlaying = !g_music.isPlaying;
        RenderIsland(hwnd);
        return true;
    }
    if (PtInRectF(GetNextBtnRect(), mouseX, mouseY)) {
        SendMediaKey(VK_MEDIA_NEXT_TRACK);
        return true;
    }

    // 3. Обработка кликов внутри меню «⋯» (0 = О треке, 1 = Звук, 2 = Поделиться)
    if (g_state.isMusicMenuOpen) {
        for (int i = 0; i < 3; ++i) {
            if (PtInRectF(GetMusicSubTabRect(i), mouseX, mouseY)) {
                g_music.menuSubTab = i;
                if (i == 1) RefreshAudioOutputDevices();
                RenderIsland(hwnd);
                return true;
            }
        }

        if (g_music.menuSubTab == 0) {
            if (PtInRectF(GetCopyTrackBtnRect(), mouseX, mouseY)) {
                CopyMusicTextToClipboard(hwnd, g_music.artist + L" — " + g_music.title);
                TriggerMiniBadge(L"Скопировано", true, 1400);
                RenderIsland(hwnd);
                return true;
            }
        }
        else if (g_music.menuSubTab == 1) {
            for (int s = 0; s < 3; ++s) {
                int idx = g_music.audioDevScroll + s;
                if (idx >= static_cast<int>(g_audioDevices.size())) break;
                if (PtInRectF(GetAudioDeviceRowRect(s), mouseX, mouseY)) {
                    SetDefaultAudioOutputDevice(g_audioDevices[idx].id);
                    RenderIsland(hwnd);
                    return true;
                }
            }
        }
        else if (g_music.menuSubTab == 2) {
            if (PtInRectF(GetShareCardRect(), mouseX, mouseY)) {
                if (CopyShareCardToClipboard(hwnd)) {
                    TriggerMiniBadge(L"\U0001F4CB Карточка скопирована", true, 1600);
                }
                RenderIsland(hwnd);
                return true;
            }
        }

        if (PtInRectF(GetVolumeSliderRect(), mouseX, mouseY)) {
            g_state.isDraggingVolume = true;
            SetCapture(hwnd);
            UpdateVolumeFromMouse(hwnd, mouseX);
            return true;
        }
        return false;
    }

    // 3.5. Кнопка «±» и панель задержки строк (клик по центру = сброс в 0)
    if (PtInRectF(GetMusicSyncBtnRect(), mouseX, mouseY)) {
        g_music.isSyncOpen = !g_music.isSyncOpen;
        RenderIsland(hwnd);
        return true;
    }
    if (g_music.isSyncOpen) {
        const int deltas[5] = { -500, -100, 0, 100, 500 };
        for (int i = 0; i < 5; ++i) {
            if (PtInRectF(GetLyricSyncStepRect(i), mouseX, mouseY)) {
                if (i == 2) g_cfg.lyricOffsetMs = 0;
                else g_cfg.lyricOffsetMs = std::clamp(g_cfg.lyricOffsetMs + deltas[i], -3000, 3000);
                SaveConfig();
                if (g_hSettingsWnd) InvalidateRect(g_hSettingsWnd, nullptr, FALSE);
                RenderIsland(hwnd);
                return true;
            }
        }
    }

    // 4. Главный экран: перемотка по таймлайну
    if (PtInRectF(GetTimelineSliderRect(), mouseX, mouseY) && g_music.durationSec > 0.1) {
        g_state.isDraggingTimeline = true;
        SetCapture(hwnd);
        UpdateTimelineFromMouse(hwnd, mouseX);
        return true;
    }

    // 5. Обложка: двойной клик = пауза, свайп влево/вправо = переключение трека
    if (PtInRectF(GetCoverRect(), mouseX, mouseY)) {
        ULONGLONG now = GetTickCount64();
        bool isDoubleClick = (now - g_music.lastClickTick <= 330);
        g_music.lastClickTick = now;

        if (isDoubleClick) {
            g_music.isSwipingCover = false;
            g_music.swipeOffsetPx = 0.0f;
            SendMediaKey(VK_MEDIA_PLAY_PAUSE);
            g_music.positionSec = GetLivePosition();
            g_music.positionTick = now;
            g_music.isPlaying = !g_music.isPlaying;
            TriggerMiniBadge(g_music.isPlaying ? L"\u25B6 PLAY" : L"\u23F8 PAUSE", g_music.isPlaying, 1200);
            RenderIsland(hwnd);
            return true;
        }

        g_music.isSwipingCover = true;
        g_music.swipeStartX = mouseX;
        g_music.swipeOffsetPx = 0.0f;
        SetCapture(hwnd);
        RenderIsland(hwnd);
        return true;
    }

    return false;
}