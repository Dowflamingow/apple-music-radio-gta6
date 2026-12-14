// Drives the Apple Music window through UI Automation: list the sidebar playlists, open one and
// press its Play / Shuffle button. Apple Music for Windows has no other API for this.
// Call from one thread that has COM initialised (MTA).

#define NOMINMAX // no WIN32_LEAN_AND_MEAN: UIAutomation.h needs the OLE headers
#include <windows.h>
#include <UIAutomation.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>

#include <string>
#include <utility>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace {

std::string to_utf8(const wchar_t* w)
{
    if (!w || !*w) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    return s;
}

std::wstring to_wide(const std::string& s)
{
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
    return w;
}

// The app can own several top-level windows; the main one is the largest.
HWND find_apple_window()
{
    struct Ctx { HWND hwnd = nullptr; long long area = -1; } ctx;
    EnumWindows(
        [](HWND h, LPARAM lp) -> BOOL {
            // Matched by process, not title: the title is "Apple<U+00A0>Music".
            if (!IsWindowVisible(h) && !IsIconic(h)) return TRUE;
            if (GetWindowTextLengthW(h) == 0) return TRUE;
            DWORD pid = 0;
            GetWindowThreadProcessId(h, &pid);
            if (const HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
                wchar_t path[MAX_PATH]{};
                DWORD len = MAX_PATH;
                const bool ok = QueryFullProcessImageNameW(p, 0, path, &len) && wcsstr(path, L"AppleMusic.exe");
                CloseHandle(p);
                RECT r{};
                GetWindowRect(h, &r);
                const long long area = 1LL * (r.right - r.left) * (r.bottom - r.top);
                auto* c = reinterpret_cast<Ctx*>(lp);
                if (ok && area > c->area) c->hwnd = h, c->area = area;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&ctx));
    return ctx.hwnd;
}

struct Uia {
    ComPtr<IUIAutomation> uia;
    ComPtr<IUIAutomationElement> root;

    bool open()
    {
        if (!uia && FAILED(CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER,
                                            IID_PPV_ARGS(&uia))))
            return false;
        const HWND h = find_apple_window();
        root.Reset();
        return h && SUCCEEDED(uia->ElementFromHandle(h, &root)) && root;
    }

    ComPtr<IUIAutomationElement> by_id(const wchar_t* id)
    {
        ComPtr<IUIAutomationCondition> cond;
        ComPtr<IUIAutomationElement> el;
        VARIANT v;
        v.vt = VT_BSTR;
        v.bstrVal = SysAllocString(id);
        if (SUCCEEDED(uia->CreatePropertyCondition(UIA_AutomationIdPropertyId, v, &cond)))
            root->FindFirst(TreeScope_Descendants, cond.Get(), &el);
        VariantClear(&v);
        return el;
    }
};

} // namespace

namespace {

bool is_apple_music_pid(DWORD pid)
{
    const HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) return false;
    wchar_t path[MAX_PATH]{};
    DWORD len = MAX_PATH;
    // Apple Music plays its audio from its helper AMPLibraryAgent.exe, not from AppleMusic.exe.
    const bool ok = QueryFullProcessImageNameW(p, 0, path, &len) &&
                    (wcsstr(path, L"AppleMusic.exe") || wcsstr(path, L"AMPLibraryAgent.exe"));
    CloseHandle(p);
    return ok;
}

// Apple Music's volume controls in the Windows mixer, on every active output device.
std::vector<ComPtr<ISimpleAudioVolume>> apple_volumes()
{
    std::vector<ComPtr<ISimpleAudioVolume>> out;
    ComPtr<IMMDeviceEnumerator> en;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&en)))) return out;
    ComPtr<IMMDeviceCollection> devs;
    if (FAILED(en->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &devs))) return out;
    UINT nd = 0;
    devs->GetCount(&nd);
    for (UINT d = 0; d < nd; ++d) {
        ComPtr<IMMDevice> dev;
        ComPtr<IAudioSessionManager2> mgr;
        ComPtr<IAudioSessionEnumerator> sessions;
        if (FAILED(devs->Item(d, &dev)) ||
            FAILED(dev->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, &mgr)) ||
            FAILED(mgr->GetSessionEnumerator(&sessions)))
            continue;
        int ns = 0;
        sessions->GetCount(&ns);
        for (int i = 0; i < ns; ++i) {
            ComPtr<IAudioSessionControl> ctl;
            ComPtr<IAudioSessionControl2> ctl2;
            ComPtr<ISimpleAudioVolume> vol;
            DWORD pid = 0;
            if (SUCCEEDED(sessions->GetSession(i, &ctl)) && SUCCEEDED(ctl.As(&ctl2)) &&
                SUCCEEDED(ctl2->GetProcessId(&pid)) && is_apple_music_pid(pid) && SUCCEEDED(ctl.As(&vol)))
                out.push_back(vol);
        }
    }
    return out;
}

} // namespace

// Apple Music's mixer volume in percent, or -1 when it has no audio session yet.
int music_get_volume()
{
    for (const auto& v : apple_volumes()) {
        float f = 0;
        if (SUCCEEDED(v->GetMasterVolume(&f))) return static_cast<int>(f * 100.0f + 0.5f);
    }
    return -1;
}

// Sets Apple Music's mixer volume (0..100). Returns the new value, or -1 when there is no session.
int music_set_volume(int pct)
{
    pct = pct < 0 ? 0 : pct > 100 ? 100 : pct;
    bool any = false;
    for (const auto& v : apple_volumes()) any |= SUCCEEDED(v->SetMasterVolume(pct / 100.0f, nullptr));
    return any ? pct : -1;
}

// Keeps the game in front while we drive Apple Music's window: other apps may not take the
// foreground meanwhile, and afterwards the game gets it back and Apple Music goes back to how it was.
struct KeepFocus {
    HWND game = GetForegroundWindow();
    HWND apple = find_apple_window();
    bool apple_min = apple && IsIconic(apple);
    bool locked = LockSetForegroundWindow(LSFW_LOCK) != FALSE; // allowed: the game is the foreground process

    ~KeepFocus()
    {
        if (locked) LockSetForegroundWindow(LSFW_UNLOCK);
        if (apple && apple_min && !IsIconic(apple)) ShowWindow(apple, SW_SHOWMINNOACTIVE);
        const HWND now = GetForegroundWindow();
        if (!game || now == game || !IsWindow(game)) return;
        // Taking the foreground back needs our input attached to the window that now has it.
        const DWORD mine = GetCurrentThreadId(), theirs = GetWindowThreadProcessId(now, nullptr);
        const bool attached = theirs && theirs != mine && AttachThreadInput(mine, theirs, TRUE);
        SetForegroundWindow(game);
        if (attached) AttachThreadInput(mine, theirs, FALSE);
    }
};

// (name, automation id) of each playlist in the sidebar, in sidebar order.
std::vector<std::pair<std::string, std::string>> music_list_playlists()
{
    std::vector<std::pair<std::string, std::string>> out;
    KeepFocus keep;
    Uia u;
    if (!u.open()) return out;
    ComPtr<IUIAutomationCondition> cond;
    VARIANT v;
    v.vt = VT_I4;
    v.lVal = UIA_ListItemControlTypeId;
    if (FAILED(u.uia->CreatePropertyCondition(UIA_ControlTypePropertyId, v, &cond))) return out;
    ComPtr<IUIAutomationElementArray> items;
    if (FAILED(u.root->FindAll(TreeScope_Descendants, cond.Get(), &items)) || !items) return out;
    int n = 0;
    items->get_Length(&n);
    for (int i = 0; i < n; ++i) {
        ComPtr<IUIAutomationElement> el;
        if (FAILED(items->GetElement(i, &el))) continue;
        BSTR id = nullptr, name = nullptr;
        el->get_CurrentAutomationId(&id);
        el->get_CurrentName(&name);
        if (id && wcsstr(id, L"IKIND:ePlaylist") && name && *name) out.emplace_back(to_utf8(name), to_utf8(id));
        SysFreeString(id);
        SysFreeString(name);
    }
    return out;
}

// Opens the playlist page and presses Play (or Shuffle). True once the button was pressed.
bool music_play_playlist(const std::string& automation_id, bool shuffle)
{
    KeepFocus keep;
    Uia u;
    if (!u.open()) return false;
    const auto item = u.by_id(to_wide(automation_id).c_str());
    if (!item) return false;
    ComPtr<IUIAutomationSelectionItemPattern> sel;
    if (FAILED(item->GetCurrentPatternAs(UIA_SelectionItemPatternId, IID_PPV_ARGS(&sel))) || !sel) return false;

    const wchar_t* button = shuffle ? L"ShuffleButtonElement" : L"PlayButtonElement";
    const auto old = u.by_id(button); // the previous page's button, if one is shown
    sel->Select();
    bool done = false;
    for (int tries = 0; tries < 40 && !done; ++tries) { // up to ~4 s
        Sleep(100);
        const auto btn = u.by_id(button);
        if (!btn) continue;
        BOOL same = FALSE;
        if (old && SUCCEEDED(u.uia->CompareElements(old.Get(), btn.Get(), &same)) && same) continue;
        ComPtr<IUIAutomationInvokePattern> inv;
        if (SUCCEEDED(btn->GetCurrentPatternAs(UIA_InvokePatternId, IID_PPV_ARGS(&inv))) && inv)
            done = SUCCEEDED(inv->Invoke());
    }
    return done;
}
