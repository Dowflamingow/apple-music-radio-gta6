// apple-radio: Apple Music as a station on the GTA VI radio wheel (VISE C++ plugin).
//
// - Adds an "APPLE MUSIC" station to the wheel through VISE's game UI bridge (it replaces a
//   stock slot and stays silent in game).
// - While the player sits in a vehicle tuned to that station, Apple Music plays; leaving the
//   car, picking another station or quitting the game pauses it.
// - Shows the current track in a small card, and Numpad 4/5/6/8 = previous/play-pause/next/info.
// Apple Music is driven through Windows' media controls (GSMTC), never through its window.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <objbase.h>
#include <Xinput.h>

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Storage.Streams.h>

#include <vise.hpp>
#include <vise_game.hpp>
#include <vise/game_ui.hpp>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <condition_variable>
#include <deque>

using namespace winrt::Windows::Media::Control;

// music_ui.cpp
std::vector<std::pair<std::string, std::string>> music_list_playlists();
bool music_play_playlist(const std::string& automation_id, bool shuffle);
int music_get_volume();
int music_set_volume(int pct);

namespace {

constexpr const wchar_t* kAppleAumid = L"AppleInc.AppleMusicWin_nzyj5cx40ttqa!App";
constexpr const char* kStationLabel = "APPLE MUSIC";
constexpr int32_t kStationSlot = 20; // VISE replaces index 20 (WKTT) first
constexpr uint64_t kCardMs = 7000;

constexpr uint32_t kVkPrev = 0x64, kVkToggle = 0x65, kVkNext = 0x66, kVkInfo = 0x68; // numpad 4 5 6 8
constexpr uint32_t kVkCardMode = 0x67; // numpad 7: game card <-> overlay card

constexpr uint32_t kCoverPx = 48; // cover is drawn as kCoverPxÂ² rects (the overlay has no image call)

struct Track {
    std::string title, artist, album;
    bool playing = false;
    bool session = false;
    std::vector<uint32_t> cover; // kCoverPxÂ² BGRA pixels, empty = no artwork
    std::string cover_file;      // full-size artwork, path relative to scripts/ ("" = none)
};

struct State {
    vise::Host host{nullptr};
    vise_handle_t script{}, hud{}, key{};

    std::atomic<bool> stop{false};
    std::atomic<bool> active{false};       // fiber -> media thread: Apple Music should play
    std::atomic<int> cmd{0};               // 1 prev, 2 toggle, 3 next
    std::atomic<uint64_t> card_until{0};   // tick until which the card is drawn
    std::atomic<bool> card_request{false}; // show the game's own notification card
    std::atomic<bool> native_card{true};   // false: draw our overlay card instead (numpad 7 toggles)
    std::wstring scripts_dir;              // ...\vodka\scripts

    std::mutex mu;
    Track track;
    std::thread media, pad, ui;

    // Phone app (scripts/apple_music_phone.luau) <-> us, over VISE events.
    vise_handle_t ev{};
    std::mutex q_mu;
    std::condition_variable q_cv;
    std::deque<std::string> queue;              // "list", "play:<id>", "shuffle:<id>", "prev", "next", "toggle"
    std::atomic<uint64_t> pause_after_pick{0}; // picked outside the car: pause once it starts, until this tick
    std::atomic<bool> french{false};           // Vodka launcher language; English otherwise
    std::atomic<bool> lang_request{true};      // (re)send "apple_music:lang" to the phone script
    std::atomic<int> volume_notice{0};         // new volume + 1, to show in a game toast; 0 = none
    std::atomic<uint64_t> app_open_until{0};   // phone app heartbeat ("ui:1"); lapses if the script dies
} g;

uint64_t now_ms() { return GetTickCount64(); }

void log(const char* fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    g.host.log(VISE_LOG_INFO, std::string("apple-radio: ") + buf);
}

std::string utf8(const winrt::hstring& s) { return winrt::to_string(s); }

std::string json_str(const std::string& s)
{
    std::string o = "\"";
    for (const char c : s) {
        if (c == '"' || c == '\\') o += '\\', o += c;
        else if (static_cast<unsigned char>(c) < 0x20) o += ' ';
        else o += c;
    }
    return o + '"';
}

void emit(const char* name, const std::string& json)
{
    (void)g.host.emit_event(name, json, VISE_EVENT_EMIT_DEFERRED);
}

// ---------------------------------------------------------------- media thread (WinRT, MTA)

GlobalSystemMediaTransportControlsSession find_apple(const GlobalSystemMediaTransportControlsSessionManager& mgr)
{
    for (const auto& s : mgr.GetSessions())
        if (std::wstring_view(s.SourceAppUserModelId()).find(L"AppleMusic") != std::wstring_view::npos)
            return s;
    return nullptr;
}

std::vector<uint32_t> decode_cover(const winrt::Windows::Storage::Streams::IRandomAccessStreamReference& ref)
{
    using namespace winrt::Windows::Graphics::Imaging;
    if (!ref) return {};
    try {
        const auto stream = ref.OpenReadAsync().get();
        const auto dec = BitmapDecoder::CreateAsync(stream).get();
        BitmapTransform tf;
        tf.ScaledWidth(kCoverPx);
        tf.ScaledHeight(kCoverPx);
        tf.InterpolationMode(BitmapInterpolationMode::Fant);
        const auto px = dec.GetPixelDataAsync(BitmapPixelFormat::Bgra8, BitmapAlphaMode::Ignore, tf,
                                              ExifOrientationMode::RespectExifOrientation,
                                              ColorManagementMode::DoNotColorManage)
                            .get()
                            .DetachPixelData();
        if (px.size() != kCoverPx * kCoverPx * 4) return {};
        std::vector<uint32_t> out(kCoverPx * kCoverPx);
        std::memcpy(out.data(), px.data(), px.size());
        return out;
    } catch (...) {
        return {};
    }
}

// Writes the full-size artwork next to our scripts so the game can load it as a texture.
std::string save_cover(const winrt::Windows::Storage::Streams::IRandomAccessStreamReference& ref, uint32_t seq)
{
    using namespace winrt::Windows::Storage::Streams;
    if (!ref || g.scripts_dir.empty()) return {};
    try {
        const auto stream = ref.OpenReadAsync().get();
        const auto size = static_cast<uint32_t>(stream.Size());
        if (size < 16 || size > 8u << 20) return {};
        DataReader rd(stream);
        rd.LoadAsync(size).get();
        std::vector<uint8_t> bytes(size);
        rd.ReadBytes(bytes);
        const char* ext = bytes[0] == 0xFF && bytes[1] == 0xD8 ? "jpg" : bytes[0] == 0x89 && bytes[1] == 'P' ? "png" : nullptr;
        if (!ext) return {};

        const std::wstring dir = g.scripts_dir + L"\\apple-radio\\covers";
        CreateDirectoryW((g.scripts_dir + L"\\apple-radio").c_str(), nullptr);
        CreateDirectoryW(dir.c_str(), nullptr);
        for (const wchar_t* e : {L"jpg", L"png"}) // keep the last two covers only
            DeleteFileW((dir + L"\\cover_" + std::to_wstring(seq - 2) + L"." + e).c_str());

        const std::string rel = "apple-radio/covers/cover_" + std::to_string(seq) + "." + ext;
        const std::wstring path = dir + L"\\cover_" + std::to_wstring(seq) + L"." + winrt::to_hstring(ext).c_str();
        const HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        if (f == INVALID_HANDLE_VALUE) return {};
        DWORD written = 0;
        const bool ok = WriteFile(f, bytes.data(), size, &written, nullptr) && written == size;
        CloseHandle(f);
        return ok ? rel : std::string{};
    } catch (...) {
        return {};
    }
}

void media_main()
{
    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        const auto mgr = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();

        bool was_active = false;
        bool play_pending = false; // activated before a session existed
        std::string last_key;
        int cover_retries = 0;
        uint32_t cover_seq = 0;
        std::string last_now;
        uint64_t next_props = 0;

        while (!g.stop.load()) {
            const auto s = find_apple(mgr);
            const bool active = g.active.load();
            bool playing = false;
            if (s) {
                const auto info = s.GetPlaybackInfo();
                playing = info.PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
            }

            if (active != was_active) {
                was_active = active;
                if (active) {
                    play_pending = !s;
                    if (s && !playing) s.TryPlayAsync().get();
                    g.card_until = now_ms() + kCardMs;
                    g.card_request = true;
                } else if (s && playing) {
                    s.TryPauseAsync().get();
                }
            } else if (active && play_pending && s) {
                play_pending = false;
                if (!playing) s.TryPlayAsync().get();
            } else if (!active && s && playing && now_ms() < g.pause_after_pick.load()) {
                g.pause_after_pick = 0; // the pick is queued; the car starts it
                s.TryPauseAsync().get();
                playing = false;
            }

            // Play/pause only in the car; skipping also works from the phone outside.
            if (const int c = g.cmd.exchange(0); c && s && (active || c != 2)) {
                if (c == 1) s.TrySkipPreviousAsync().get();
                else if (c == 2) s.TryTogglePlayPauseAsync().get();
                else s.TrySkipNextAsync().get();
                next_props = 0;
            }

            if (now_ms() >= next_props) {
                next_props = now_ms() + 1000;
                Track t;
                t.session = static_cast<bool>(s);
                t.playing = playing;
                GlobalSystemMediaTransportControlsSessionMediaProperties p{nullptr};
                if (s) {
                    try {
                        p = s.TryGetMediaPropertiesAsync().get();
                        t.title = utf8(p.Title());
                        t.artist = utf8(p.Artist());
                        t.album = utf8(p.AlbumTitle());
                    } catch (...) {
                    }
                }
                const std::string key = t.title + '\x1f' + t.artist;
                const bool changed = !t.title.empty() && key != last_key;
                bool late_cover = false;
                if (changed) {
                    last_key = key;
                    cover_retries = 0;
                    if (p) {
                        t.cover = decode_cover(p.Thumbnail());
                        t.cover_file = save_cover(p.Thumbnail(), ++cover_seq);
                    }
                } else {
                    {
                        std::lock_guard lk(g.mu);
                        t.cover = g.track.cover; // fetched once per track
                        t.cover_file = g.track.cover_file;
                    }
                    // Apple Music can publish the artwork a moment after the title.
                    if (t.cover_file.empty() && p && cover_retries < 5) {
                        ++cover_retries;
                        t.cover = decode_cover(p.Thumbnail());
                        t.cover_file = save_cover(p.Thumbnail(), ++cover_seq);
                        late_cover = !t.cover_file.empty();
                    }
                }
                const std::string now_json = "{\"title\":" + json_str(t.title) + ",\"artist\":" + json_str(t.artist) +
                                             ",\"playing\":" + (t.playing ? "true" : "false") + "}";
                if (now_json != last_now) emit("apple_music:now", last_now = now_json);
                {
                    std::lock_guard lk(g.mu);
                    g.track = std::move(t);
                }
                if ((changed || late_cover) && active) {
                    g.card_until = now_ms() + kCardMs;
                    g.card_request = true;
                }
            }
            Sleep(250);
        }

        // Game closing: don't leave the music running if we started it.
        if (was_active)
            if (const auto s = find_apple(mgr)) s.TryPauseAsync().get();
    } catch (...) {
    }
    winrt::uninit_apartment();
}

void push_cmd(std::string s)
{
    {
        std::lock_guard lk(g.q_mu);
        if (g.queue.size() < 16) g.queue.push_back(std::move(s));
    }
    g.q_cv.notify_one();
}

// Phone app commands. UI Automation is slow and blocking, so it gets its own thread.
void ui_main()
{
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    while (true) {
        std::string cmd;
        {
            std::unique_lock lk(g.q_mu);
            g.q_cv.wait(lk, [] { return g.stop.load() || !g.queue.empty(); });
            if (g.stop.load()) break;
            cmd = std::move(g.queue.front());
            g.queue.pop_front();
        }
        if (cmd == "list") {
            std::string json = "[";
            for (const auto& [name, id] : music_list_playlists())
                json += (json.size() > 1 ? "," : "") + std::string("{\"name\":") + json_str(name) + ",\"id\":" +
                        json_str(id) + "}";
            emit("apple_music:playlists", json + "]");
        } else if (cmd.starts_with("play:") || cmd.starts_with("shuffle:")) {
            const bool shuffle = cmd[0] == 's';
            const bool ok = music_play_playlist(cmd.substr(cmd.find(':') + 1), shuffle);
            if (ok && !g.active.load()) g.pause_after_pick = now_ms() + 6000; // plays once you're in the car
            log("playlist %s (%s)", ok ? "started" : "not found", shuffle ? "shuffle" : "in order");
            emit("apple_music:picked", ok ? "true" : "false");
        } else if (cmd.starts_with("vol")) { // "vol" (read), "vol:+", "vol:-", "vol:<0..100>"
            int v = music_get_volume();
            if (cmd.size() > 4 && v >= 0) {
                const std::string arg = cmd.substr(4);
                v = music_set_volume(arg == "+" ? v + 10 : arg == "-" ? v - 10 : std::atoi(arg.c_str()));
                if (v >= 0) g.volume_notice = v + 1; // shown by the fiber (game thread)
            }
            emit("apple_music:volume", std::to_string(v));
        } else if (cmd == "prev") g.cmd = 1;
        else if (cmd == "toggle") g.cmd = 2;
        else if (cmd == "next") g.cmd = 3;
    }
    CoUninitialize();
}

// Event from the phone app: payload is a JSON string such as "play:<id>".
void VISE_CALL on_phone_cmd(void*, vise_str_view_t, vise_str_view_t payload)
{
    std::string s(vise::view(payload));
    if (s.size() < 2 || s.front() != '"' || s.back() != '"') return;
    s = s.substr(1, s.size() - 2); // ids and verbs carry no escapes
    if (s == "lang") g.lang_request = true;
    else if (s == "ui:1") g.app_open_until = now_ms() + 1500; // heartbeat: instant, no queue
    else if (s == "ui:0") g.app_open_until = 0;
    else push_cmd(std::move(s));
}

// The Vodka launcher's language ("language" in %APPDATA%\app.skuza.vodka\launcher-config.json).
// Read once at start, so it costs the game nothing; anything but French means English.
bool vodka_is_french()
{
    wchar_t* appdata = nullptr;
    size_t n = 0;
    if (_wdupenv_s(&appdata, &n, L"APPDATA") || !appdata) return false;
    const std::wstring path = std::wstring(appdata) + L"\\app.skuza.vodka\\launcher-config.json";
    free(appdata);
    FILE* fp = nullptr;
    if (_wfopen_s(&fp, path.c_str(), L"rb") || !fp) return false;
    std::string json(64 * 1024, '\0');
    json.resize(fread(json.data(), 1, json.size(), fp));
    fclose(fp);
    // Plain scan: "language" : "fr..."  (a JSON parser for one field would be overkill)
    size_t at = json.find("\"language\"");
    if (at == std::string::npos) return false;
    at = json.find('"', json.find(':', at));
    return at != std::string::npos && json.compare(at + 1, 2, "fr") == 0;
}

void launch_apple_music_if_closed()
{
    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        const auto mgr = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
        const bool running = static_cast<bool>(find_apple(mgr));
        winrt::uninit_apartment();
        if (running) return;
    } catch (...) {
    }
    // Started while the game loads, so the window does not steal focus mid-game.
    std::wstring target = std::wstring(L"shell:AppsFolder\\") + kAppleAumid;
    ShellExecuteW(nullptr, L"open", target.c_str(), nullptr, nullptr, SW_SHOWMINNOACTIVE);
}

// ---------------------------------------------------------------- game side (script fiber)

bool get_gameui(vise_gameui_api_v1& ui)
{
    using get_fn = int(VISE_CALL*)(void*, uint32_t);
    const HMODULE core = GetModuleHandleW(L"vise_core.dll");
    const auto get = core ? reinterpret_cast<get_fn>(GetProcAddress(core, "vise_core_get_gameui_api")) : nullptr;
    ui = {};
    return get && get(&ui, sizeof ui) && ui.available;
}

template <class F>
bool has(const vise_gameui_api_v1& ui, F vise_gameui_api_v1::*field)
{
    const auto off = reinterpret_cast<size_t>(&(static_cast<vise_gameui_api_v1*>(nullptr)->*field));
    return ui.size >= off + sizeof(F) && ui.*field != nullptr;
}

// Game UI text: UTF-8, no control characters, at most 255 bytes (cut on a character boundary).
std::string ui_text(std::string s)
{
    for (auto& c : s)
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) c = ' ';
    if (s.size() > 250) {
        size_t cut = 250;
        while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80) --cut;
        s.resize(cut);
    }
    return s;
}

struct CardState {
    std::string loaded_file; // cover currently in the game's texture store
    uint64_t key = 0;
    uint32_t notice = 0;
};

// Game thread only.
void show_native_card(vise_gameui_api_v1& ui, CardState& c)
{
    if (!ui.size && !get_gameui(ui)) return;
    if (!has(ui, &vise_gameui_api_v1::notice_show)) {
        g.native_card = false;
        return;
    }
    Track t;
    {
        std::lock_guard lk(g.mu);
        t = g.track;
    }
    if (t.title.empty()) return;

    if (t.cover_file != c.loaded_file && has(ui, &vise_gameui_api_v1::picture_load)) {
        uint64_t key = 0;
        const std::string name = "apple_radio_" + t.cover_file.substr(t.cover_file.rfind('/') + 1);
        const auto st = t.cover_file.empty() ? VISE_ERR_NOT_FOUND
                                             : ui.picture_load(ui.ctx, t.cover_file.c_str(), name.c_str(), &key);
        if (st != VISE_OK && !t.cover_file.empty()) log("cover refused by the game (status %d)", static_cast<int>(st));
        if (c.key && has(ui, &vise_gameui_api_v1::picture_release)) (void)ui.picture_release(ui.ctx, c.key);
        c.key = st == VISE_OK ? key : 0;
        c.loaded_file = t.cover_file;
    }

    if (c.notice && has(ui, &vise_gameui_api_v1::notice_cancel)) (void)ui.notice_cancel(ui.ctx, c.notice);
    std::string body = t.artist;
    if (!t.album.empty()) body += (body.empty() ? "" : " - ") + t.album;
    const auto st = ui.notice_show(ui.ctx, VISE_GAMEUI_NOTICE_CARD, ui_text(t.title).c_str(), ui_text(body).c_str(),
                                   c.key, 7.0f, nullptr, 0, &c.notice);
    if (st != VISE_OK) {
        g.native_card = false; // fall back to our overlay card for the rest of the session
        log("game notification card unavailable (status %d), using the overlay card", static_cast<int>(st));
    }
}

void VISE_CALL fiber(void*)
{
    log("started");
    vise_gameui_api_v1 ui{};
    bool station_ok = false;
    int add_tries = 0;
    uint64_t next_add = 0;
    uint32_t hash_before = 0, hash_after = 0, last_hash = 0;
    bool last_in_veh = false;
    CardState card;

    while (!g.stop.load()) {
        const vise::game::NativeInvoker inv(g.host);
        if (inv.ready()) {
            const vise::game::Audio audio(inv);

            // 1. Put our station on the wheel (retry while the UI bridge comes up).
            if (!station_ok && add_tries < 15 && now_ms() >= next_add) {
                next_add = now_ms() + 2000;
                ++add_tries;
                if (get_gameui(ui) && has(ui, &vise_gameui_api_v1::radio_station_add)) {
                    uint64_t pic = 0;
                    if (has(ui, &vise_gameui_api_v1::picture_load))
                        (void)ui.picture_load(ui.ctx, "apple-radio/tile.png", "apple_radio_tile", &pic);
                    hash_before = audio.get_radio_station_hash(kStationSlot);
                    uint32_t id = 0;
                    const auto st = ui.radio_station_add(ui.ctx, kStationLabel, pic, &id);
                    if (st == VISE_OK) {
                        station_ok = true;
                        hash_after = audio.get_radio_station_hash(kStationSlot);
                        log("station added (id %u, slot hash %08X -> %08X, tile %s)", id, hash_before,
                            hash_after, pic ? "yes" : "no");
                    } else {
                        log("station refused (status %d, try %d)", static_cast<int>(st), add_tries);
                    }
                }
                if (!station_ok && add_tries >= 15)
                    log("no wheel station: Apple Music will play when the car radio is OFF");
            }

            // 2. Is the player listening to "our" station?
            const auto veh = vise::game::Player::local(inv).current_vehicle();
            const bool in_veh = veh.valid();
            const uint32_t cur = in_veh ? audio.get_player_radio_station_hash() : 0;
            if (in_veh && (cur != last_hash || !last_in_veh))
                log("radio station hash %08X", cur);
            last_hash = cur;
            last_in_veh = in_veh;

            bool active = false;
            if (in_veh) {
                if (station_ok)
                    active = cur != 0 && (cur == hash_after || cur == hash_before);
                else
                    active = cur == vise::game::Audio::kRadioOff;
            }

            g.active = active;

            // 3. The game's own notification card with the album cover as a real texture.
            if (g.card_request.exchange(false) && active && g.native_card.load())
                show_native_card(ui, card);

            // Language comes from the Vodka launcher (read once at start); the phone script asks for it.
            if (g.lang_request.exchange(false)) emit("apple_music:lang", g.french.load() ? "\"fr\"" : "\"en\"");

            // 4. Volume feedback as a short game toast (replacing the previous one).
            if (const int v = g.volume_notice.exchange(0); v > 0 && (ui.size || get_gameui(ui)) &&
                                                         has(ui, &vise_gameui_api_v1::notice_show)) {
                static uint32_t vol_notice = 0;
                if (vol_notice && has(ui, &vise_gameui_api_v1::notice_cancel)) (void)ui.notice_cancel(ui.ctx, vol_notice);
                const std::string body = "Volume " + std::to_string(v - 1) + " %";
                (void)ui.notice_show(ui.ctx, VISE_GAMEUI_NOTICE_TOAST, "Apple Music", body.c_str(), 0, 2.0f, nullptr,
                                     0, &vol_notice);
            }
        } else {
            g.active = false;
        }

        if (g.host.script_wait(200.0) != VISE_OK)
            break;
    }
    g.active = false;
}

void VISE_CALL on_key(void*, uint32_t vk, int32_t down, uint32_t mods)
{
    if (!down || (mods & VISE_KEY_MOD_REPEAT))
        return;
    if (!g.active.load())
        return;
    if (vk == kVkPrev) g.cmd = 1;
    else if (vk == kVkToggle) g.cmd = 2;
    else if (vk == kVkNext) g.cmd = 3;
    else if (vk == kVkInfo) g.card_request = true;
    else if (vk == kVkCardMode) g.native_card = !g.native_card.load(), g.card_request = true;
    else if (vk == VK_ADD || vk == VK_SUBTRACT) return push_cmd(vk == VK_ADD ? "vol:+" : "vol:-");
    else return;
    g.card_until = now_ms() + kCardMs;
}

// Xbox pad, holding L3:  D-pad <- prev, -> next, ^ volume +, v volume -;  R3 play/pause.
// While the phone app is open the whole pad is hidden from the game (VISE's xinput proxy mask)
// and its D-pad / A / B drive the app instead, so the phone's home screen stays still.
void pad_main()
{
    using GetStateFn = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
    using SetMaskFn = void(WINAPI*)(uint16_t);
    const HMODULE proxy = GetModuleHandleW(L"xinput1_4.dll"); // VISE's proxy, loaded by the game
    const auto raw_state = proxy ? reinterpret_cast<GetStateFn>(GetProcAddress(proxy, "vise_xinput_get_raw_state")) : nullptr;
    const auto set_mask = proxy ? reinterpret_cast<SetMaskFn>(GetProcAddress(proxy, "vise_xinput_set_suppress_mask")) : nullptr;
    const bool can_capture = raw_state && set_mask; // without the raw reader a mask would blind us too
    if (!can_capture) log("pad capture unavailable: the phone app shares the pad with the game");

    WORD prev = 0;
    bool masked = false;
    uint64_t repeat_at = 0;
    uint8_t connected = 0x0F; // XInput slots to read; an empty slot is slow to poll, so they are rechecked every 2 s
    uint64_t next_probe = 0;
    while (!g.stop.load()) {
        // Nothing to do outside the station and the phone app: don't touch the pad at all.
        if (!masked && !g.active.load() && !(can_capture && now_ms() < g.app_open_until.load())) {
            prev = 0xFFFF; // no "just pressed" edges when we wake up
            Sleep(100);
            continue;
        }
        const bool probe = now_ms() >= next_probe;
        if (probe) next_probe = now_ms() + 2000;
        XINPUT_STATE st{};
        WORD btn = 0;
        for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i) {
            if (!probe && !(connected & (1u << i))) continue;
            const bool ok = (raw_state ? raw_state(i, &st) : XInputGetState(i, &st)) == ERROR_SUCCESS;
            connected = ok ? connected | (1u << i) : connected & ~(1u << i);
            if (ok) btn |= st.Gamepad.wButtons;
        }
        const WORD down = btn & ~prev; // just pressed
        prev = btn;

        // Phone app open (kept alive by the script's heartbeat): capture the pad.
        // On close, keep the mask until every button is up: B released after the unmask would
        // otherwise reach the game as a fresh press and also close the phone.
        const bool app_open = can_capture && (now_ms() < g.app_open_until.load() ||
                                              (masked && (btn & (XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN |
                                                                 XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_RIGHT |
                                                                 XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B))));
        if (app_open != masked) {
            // Only what the app reads: sticks, triggers and other buttons stay with the game, so
            // you can still drive while using it, like the stock phone apps.
            constexpr uint16_t kAppButtons = XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN | XINPUT_GAMEPAD_DPAD_LEFT |
                                             XINPUT_GAMEPAD_DPAD_RIGHT | XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B;
            set_mask(app_open ? kAppButtons : 0);
            masked = app_open;
            emit("apple_music:capture", app_open ? "true" : "false");
            prev = btn; // no stale edges across the switch
            continue;
        }
        if (app_open) {
            const char* nav = nullptr;
            const WORD vert = btn & (XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN);
            if (down & XINPUT_GAMEPAD_DPAD_UP) nav = "up", repeat_at = now_ms() + 400;
            else if (down & XINPUT_GAMEPAD_DPAD_DOWN) nav = "down", repeat_at = now_ms() + 400;
            else if (vert && now_ms() >= repeat_at) // held: scroll
                nav = vert & XINPUT_GAMEPAD_DPAD_UP ? "up" : "down", repeat_at = now_ms() + 110;
            else if (down & XINPUT_GAMEPAD_DPAD_LEFT) nav = "left";
            else if (down & XINPUT_GAMEPAD_DPAD_RIGHT) nav = "right";
            else if (down & XINPUT_GAMEPAD_A) nav = "accept";
            else if (down & XINPUT_GAMEPAD_B) nav = "back";
            if (nav) emit("apple_music:nav", json_str(nav));
            Sleep(16);
            continue;
        }

        // Hold L3 (horn in a car, the least disruptive modifier: LB is the weapon wheel).
        if ((btn & XINPUT_GAMEPAD_LEFT_THUMB) && g.active.load()) {
            if (down & XINPUT_GAMEPAD_DPAD_LEFT) g.cmd = 1, g.card_until = now_ms() + kCardMs;
            else if (down & XINPUT_GAMEPAD_DPAD_RIGHT) g.cmd = 3, g.card_until = now_ms() + kCardMs;
            else if (down & XINPUT_GAMEPAD_RIGHT_THUMB) g.cmd = 2, g.card_until = now_ms() + kCardMs;
            else if (down & XINPUT_GAMEPAD_DPAD_UP) push_cmd("vol:+");
            else if (down & XINPUT_GAMEPAD_DPAD_DOWN) push_cmd("vol:-");
        }
        Sleep(25);
    }
    if (masked) set_mask(0); // never leave the game without its pad
}

void VISE_CALL on_hud(void*, const vise_draw_api_v1* d)
{
    if (!g.active.load() || g.native_card.load() || now_ms() > g.card_until.load())
        return;
    if (!d || d->size < sizeof(vise_draw_api_v1) || !d->draw_rect || !d->draw_text)
        return;
    Track t;
    {
        std::lock_guard lk(g.mu);
        t = g.track;
    }

    // Fade/slide in over 250 ms from when the card appeared, out over the last 400 ms.
    static uint64_t shown_from = 0, last_frame = 0; // render thread only
    const uint64_t now = now_ms(), end = g.card_until.load();
    if (now - last_frame > 200) shown_from = now;
    last_frame = now;
    const float a = std::clamp(std::min((now - shown_from) / 250.0f, (end - now) / 400.0f), 0.0f, 1.0f);

    const float s = d->viewport_height / 1440.0f; // laid out for 1440p, scaled to the screen
    const float w = 660 * s, h = 216 * s, cover = 176 * s, m = 20 * s;
    const float x = d->viewport_width - w - 40 * s + (1 - a) * 60 * s, y = 48 * s;

    auto text = [&](float tx, float ty, const std::string& str, float sc, float r, float gg, float b, float al,
                    float maxw) {
        std::string out = str;
        if (d->measure_text) { // cut to fit, on a UTF-8 boundary
            float tw = 0, th = 0;
            for (d->measure_text(d->ctx, vise::view(std::string_view(out)), sc, &tw, &th); tw > maxw && out.size() > 1;
                 d->measure_text(d->ctx, vise::view(std::string_view(out)), sc, &tw, &th)) {
                size_t cut = out.size() - (out.size() > 3 && out.ends_with("...") ? 4 : 1);
                while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) --cut;
                out = out.substr(0, cut) + "...";
            }
        }
        d->draw_text(d->ctx, tx, ty, vise::view(std::string_view(out)), sc, r, gg, b, al * a, VISE_TEXT_ALIGN_LEFT);
    };

    // Card + Vice-style pink -> orange stripe along the bottom.
    d->draw_rect(d->ctx, x, y, w, h, 0.035f, 0.03f, 0.055f, 0.88f * a, 14 * s);
    constexpr int kSlices = 32;
    for (int i = 0; i < kSlices; ++i) {
        const float f = i / float(kSlices - 1);
        d->draw_rect(d->ctx, x + 14 * s + (w - 28 * s) * i / kSlices, y + h - 7 * s, (w - 28 * s) / kSlices + 1,
                     4 * s, 1.0f, 0.22f + 0.43f * f, 0.58f - 0.38f * f, a, 0);
    }

    // Album cover, one rect per pixel.
    const float cx = x + m, cy = y + m;
    if (t.cover.size() == kCoverPx * kCoverPx) {
        const float cell = cover / kCoverPx;
        for (uint32_t py = 0; py < kCoverPx; ++py)
            for (uint32_t px = 0; px < kCoverPx; ++px) {
                const uint32_t c = t.cover[py * kCoverPx + px]; // BGRA
                d->draw_rect(d->ctx, cx + px * cell, cy + py * cell, cell + 0.6f, cell + 0.6f,
                             ((c >> 16) & 0xFF) / 255.0f, ((c >> 8) & 0xFF) / 255.0f, (c & 0xFF) / 255.0f, a, 0);
            }
    } else {
        d->draw_rect(d->ctx, cx, cy, cover, cover, 0.98f, 0.24f, 0.33f, a, 8 * s);
        text(cx + 52 * s, cy + 62 * s, "AM", 2.6f * s, 1, 1, 1, 1, cover);
    }

    // Text column.
    const float tx = cx + cover + 26 * s, maxw = x + w - m - tx;
    const bool fr = g.french.load();
    const char* head = !t.session ? (fr ? "APPLE MUSIC  -  OUVRE L'APP" : "APPLE MUSIC  -  OPEN THE APP")
                       : t.playing ? (fr ? "APPLE MUSIC  -  EN LECTURE" : "APPLE MUSIC  -  PLAYING")
                                   : (fr ? "APPLE MUSIC  -  EN PAUSE" : "APPLE MUSIC  -  PAUSED");
    text(tx, cy + 4 * s, head, 0.95f * s, 1.0f, 0.36f, 0.48f, 1, maxw);
    text(tx, cy + 40 * s, t.title.empty() ? "-" : t.title, 1.9f * s, 1, 1, 1, 1, maxw);
    text(tx, cy + 92 * s, t.artist, 1.35f * s, 0.86f, 0.86f, 0.9f, 1, maxw);
    text(tx, cy + 132 * s, t.album, 1.05f * s, 0.58f, 0.58f, 0.64f, 1, maxw);
}

void cleanup() noexcept
{
    g.stop = true;
    {
        std::lock_guard lk(g.q_mu); // wake ui_main under the lock so it can't miss the stop
    }
    g.q_cv.notify_all();
    if (vise_handle_valid(g.ev)) (void)g.host.unsubscribe_event(g.ev);
    if (vise_handle_valid(g.key)) (void)g.host.unregister_key(g.key);
    if (vise_handle_valid(g.hud)) (void)g.host.unregister_hud(g.hud);
    if (vise_handle_valid(g.script)) (void)g.host.unregister_script(g.script);
    g.key = g.hud = g.script = {};
    if (g.media.joinable()) g.media.join();
    if (g.pad.joinable()) g.pad.join();
    if (g.ui.joinable()) g.ui.join();
    g.ev = {};
}

} // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info)
{
    try {
        const vise::Host api(host);
        if (const auto st = api.check(); st != VISE_OK) return st;
        if (g.host) return VISE_ERR_ALREADY_REGISTERED;
        if (!api.has_fibers()) return VISE_ERR_NOT_SUPPORTED;
        if (const auto st = vise::fill_info(info, "apple-radio", "1.0.0", "Dowflamingow"); st != VISE_OK) return st;

        g.host = api;
        g.stop = false;
        { // <vodka>\plugins\apple-radio.asi -> <vodka>\scripts
            HMODULE self = nullptr;
            wchar_t path[MAX_PATH]{};
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(&fiber), &self);
            if (GetModuleFileNameW(self, path, MAX_PATH)) {
                std::wstring p = path;
                p.resize(p.rfind(L'\\'));                  // ...\plugins
                g.scripts_dir = p.substr(0, p.rfind(L'\\')) + L"\\scripts";
            }
        }
        if (const auto st = api.register_script(&fiber, nullptr, &g.script); st != VISE_OK) {
            g.host = vise::Host{nullptr};
            return st;
        }
        if (api.has_overlay_draw()) (void)api.register_hud(&on_hud, nullptr, &g.hud);
        if (api.has_keyboard()) (void)api.register_key(&on_key, nullptr, &g.key);

        g.media = std::thread([] {
            launch_apple_music_if_closed();
            media_main();
        });
        g.french = vodka_is_french();
    log("language: %s (Vodka launcher)", g.french.load() ? "French" : "English");
    g.pad = std::thread(pad_main);
        g.ui = std::thread(ui_main);
        if (api.has_events()) (void)api.subscribe_event("apple_music:cmd", &on_phone_cmd, nullptr, &g.ev);
        log("initialized");
        return VISE_OK;
    } catch (...) {
        cleanup();
        g.host = vise::Host{nullptr};
        return VISE_ERR_INTERNAL;
    }
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host)
{
    if (!g.host || g.host.get() != host) return;
    cleanup();
    g.host = vise::Host{nullptr};
}
