--!strict
-- Apple Music phone app (part of the apple-radio mod, plugins/apple-radio.asi).
-- A tile on the phone's home screen opens a list of your Apple Music playlists. Pick one and it
-- starts in the car, on the APPLE MUSIC radio station. The plugin drives Apple Music; this script
-- is only the phone screen and talks to it over VISE events:
--   us -> plugin  "apple_music:cmd"        "list" | "play:<id>" | "shuffle:<id>" | "prev" | "next" | "toggle"
--                                          | "vol" | "vol:<0..100>"
--                                          | "ui:1" (heartbeat while open) | "ui:0" (closed)
--   plugin -> us  "apple_music:volume"     0..100, or -1 when Apple Music has no sound session yet
--                 "apple_music:capture"    true: the plugin hides the pad from the game and sends
--                 "apple_music:nav"        "up" | "down" | "left" | "right" | "accept" | "back"
--   plugin -> us  "apple_music:playlists"  [{ name, id }]
--                 "apple_music:now"        { title, artist, playing }
--                 "apple_music:picked"     true | false
--                 "apple_music:lang"       "en" | "fr" (the game's language; English until told)
--   us -> plugin  "lang" asks for it again.
-- Fallback when the home tile does not show: NUMPAD 9 opens / closes the app.

local PhoneApp = require("phone_app")

local shuffle = vise.storage.get("shuffle") == true
local playlists: { { name: string, id: string } } = {}
local now_title, now_artist, now_playing = "", "", false
-- Texts, English by default; French when the game is in French.
local TEXT = {
    en = {
        loading = "Loading playlists...", nothing = "Nothing playing", play_pause = "Play / Pause",
        next = "Next", prev = "Previous", shuffle = "Shuffle", refresh = "Refresh list",
        starting = "Starting...", open_pc = "Open Apple Music on the PC", playing = "Playing",
        paused = "Paused", yes = "On", no = "Off", hint = "A Select    B Back    < > Adjust",
        subtitle = "Plays in the car on APPLE MUSIC",
        picked = "Playlist ready: get in a car on APPLE MUSIC", pick_failed = "Could not start the playlist",
    },
    fr = {
        loading = "Chargement des playlists...", nothing = "Rien en cours", play_pause = "Lecture / Pause",
        next = "Suivant", prev = "Precedent", shuffle = "Aleatoire", refresh = "Actualiser la liste",
        starting = "Lancement...", open_pc = "Ouvre Apple Music sur le PC", playing = "En lecture",
        paused = "En pause", yes = "Oui", no = "Non", hint = "A Choisir    B Retour    < > Regler",
        subtitle = "Joue en voiture sur APPLE MUSIC",
        picked = "Playlist prete : monte en voiture sur APPLE MUSIC", pick_failed = "Impossible de lancer la playlist",
    },
}
local lang = "en"
local function tr(key: string): string
    return (TEXT :: any)[lang][key] or (TEXT :: any).en[key] or key
end
local status = "loading" -- a TEXT key, or "" once playlists are in

-- The overlay font stops at Latin-1 (é, à, ç are fine) and shows "?" for anything past it.
-- Swap the usual offenders in titles, artists and playlist names for look-alikes.
local LOOKALIKE = {
    ["\u{2014}"] = "-", ["\u{2013}"] = "-", ["\u{2010}"] = "-", ["\u{2212}"] = "-",
    ["\u{2018}"] = "'", ["\u{2019}"] = "'", ["\u{201C}"] = '"', ["\u{201D}"] = '"',
    ["\u{2026}"] = "...", ["\u{0153}"] = "oe", ["\u{0152}"] = "OE", ["\u{2022}"] = "*",
}
local function clean(s: string): string
    for from, to in LOOKALIKE do
        s = string.gsub(s, from, to)
    end
    return s
end
local tile_id: number? = nil
local tile_tried = false
local poll_wait = 0
local VOLUME_STEPS = { "0%", "10%", "20%", "30%", "40%", "50%", "60%", "70%", "80%", "90%", "100%" }
local volume_index = 11 -- 1..11, refreshed from the plugin when the app opens

local function cmd(s: string)
    vise.events.emit("apple_music:cmd", s)
end

local app: PhoneApp.AppInstance

local function now_label(): string
    if now_title == "" then
        return tr("nothing")
    end
    return (if now_playing then "> " else "|| ") .. now_title .. (if now_artist ~= "" then "  -  " .. now_artist else "")
end

local function build_rows()
    local rows: { PhoneApp.AppRow } = {
        { kind = "info", label = now_label() },
        { kind = "action", label = tr("play_pause"), on_select = function() cmd("toggle") end },
        { kind = "action", label = tr("next"), on_select = function() cmd("next") end },
        { kind = "action", label = tr("prev"), on_select = function() cmd("prev") end },
        {
            kind = "choice",
            label = "Volume",
            choices = VOLUME_STEPS,
            value = volume_index,
            on_change = function(v: any)
                volume_index = v :: number
                cmd("vol:" .. tostring((volume_index - 1) * 10))
            end,
        },
        {
            kind = "toggle",
            label = tr("shuffle"),
            value = shuffle,
            on_change = function(v: any)
                shuffle = v == true
                vise.storage.set("shuffle", shuffle)
            end,
        },
        { kind = "header", label = "Playlists" },
    }
    if #playlists == 0 then
        table.insert(rows, { kind = "info", label = tr(status) })
    end
    for _, p in playlists do
        local id = p.id
        table.insert(rows, {
            kind = "action",
            label = p.name,
            on_select = function()
                status = "starting"
                cmd((if shuffle then "shuffle:" else "play:") .. id)
            end,
        })
    end
    table.insert(rows, { kind = "action", label = tr("refresh"), on_select = function() cmd("list") end })
    local keep = app.selected
    app:set_rows(rows)
    local row = rows[keep]
    if row ~= nil and (row.kind == "action" or row.kind == "toggle") then
        app.selected = keep
    end
end

app = PhoneApp.create_app({
    id = "apple_music",
    title = "Apple Music",
    subtitle = tr("subtitle"),
    theme = {
        accent = { 0.98, 0.24, 0.33, 1.0 },
        header_bg = { 0.16, 0.05, 0.08, 0.98 },
        row_selected = { 0.32, 0.10, 0.14, 0.98 },
    },
    rows = { { kind = "action", label = "..." } },
    on_back = function()
        close_app()
    end,
})
build_rows()

local opened_from_phone = false

local captured = false -- the plugin owns the pad: take its nav events, not the raw pad
local beat = 0

local function open_app(from_phone: boolean)
    app.visible = true
    opened_from_phone = from_phone
    beat = 0
    cmd("ui:1")
    cmd("list")
    cmd("vol")
end

local function close_app()
    app.visible = false
    captured = false
    cmd("ui:0")
end

local function nav(n: string)
    if n == "up" then
        app:move_selection(-1)
    elseif n == "down" then
        app:move_selection(1)
    elseif n == "left" then
        app:adjust_selected(-1)
    elseif n == "right" then
        app:adjust_selected(1)
    elseif n == "accept" then
        app:activate_selected()
    elseif n == "back" then
        close_app()
    end
end

vise.events.on("apple_music:lang", function(l: any)
    if (l == "en" or l == "fr") and l ~= lang then
        lang = l
        build_rows()
    end
end)
cmd("lang") -- the plugin may have sent it before this script loaded

vise.events.on("apple_music:capture", function(on: any)
    captured = on == true
end)

vise.events.on("apple_music:nav", function(n: any)
    if app.visible and type(n) == "string" then
        nav(n)
    end
end)

vise.events.on("apple_music:volume", function(v: any)
    if type(v) ~= "number" or v < 0 then
        return
    end
    volume_index = math.clamp(math.floor(v / 10 + 0.5) + 1, 1, #VOLUME_STEPS)
    for _, row in app.rows do
        if row.label == "Volume" then
            row.value = volume_index -- in place, like the now-playing line
        end
    end
end)

vise.events.on("apple_music:playlists", function(list: any)
    playlists = {}
    if type(list) == "table" then
        for _, p in list do
            if type(p) == "table" and type(p.name) == "string" and type(p.id) == "string" then
                table.insert(playlists, { name = clean(p.name), id = p.id })
            end
        end
    end
    status = if #playlists == 0 then "open_pc" else ""
    build_rows()
end)

vise.events.on("apple_music:now", function(n: any)
    if type(n) ~= "table" then
        return
    end
    now_title = if type(n.title) == "string" then clean(n.title) else ""
    now_artist = if type(n.artist) == "string" then clean(n.artist) else ""
    now_playing = n.playing == true
    if app.rows[1] ~= nil then
        app.rows[1].label = now_label() -- in place: rebuilding would reset the scroll
    end
end)

vise.events.on("apple_music:picked", function(ok: any)
    if ok == true then
        vise.gameui.notice("toast", "Apple Music", tr("picked"))
    else
        vise.gameui.notice("toast", "Apple Music", tr("pick_failed"))
    end
end)

vise.on_tick(function(_dt: number)
    local ui = vise.gameui
    if not tile_tried and type(ui) == "table" and ui.available() then
        tile_tried = true
        -- Own file: the plugin already loaded tile.png for the radio wheel.
        local key, key_err = ui.picture_load("apple-radio/phone_icon.png", "apple_music_phone_icon")
        if type(key) ~= "string" then
            vise.log("apple-music phone icon refused: " .. tostring(key_err))
        else
            local id, err = ui.phone.app_add("apple_music", "Apple Music", key)
            if type(id) == "number" then
                tile_id = id
            else
                vise.log("apple-music phone tile refused: " .. tostring(err) .. " (NUMPAD 9 opens the app)")
            end
        end
    end

    poll_wait -= _dt
    if tile_id ~= nil and poll_wait <= 0 then
        poll_wait = 0.2 -- launches stay queued, no need to ask the game every frame
        local opened = ui.phone.app_poll(tile_id)
        if type(opened) == "number" and opened ~= 0 then
            open_app(true)
        end
    end

    if vise.input.just_pressed("NUMPAD9") then
        if app.visible then
            close_app()
        else
            open_app(false)
        end
    end

    -- Putting the phone away closes the app it was opened from.
    if app.visible and opened_from_phone and type(ui) == "table" and not ui.phone.is_open() then
        close_app()
    end

    if app.visible then
        beat += _dt
        if beat >= 0.5 then -- the plugin drops the capture if this stops (script error, unload)
            beat = 0
            cmd("ui:1")
        end
        local i = vise.input
        if i.just_pressed("UP") then nav("up")
        elseif i.just_pressed("DOWN") then nav("down")
        elseif i.just_pressed("LEFT") then nav("left")
        elseif i.just_pressed("RIGHT") then nav("right")
        elseif i.just_pressed("ENTER") then nav("accept")
        elseif i.just_pressed("BACKSPACE") then nav("back")
        elseif not captured then -- no capture: read the pad ourselves (the game sees it too)
            if i.pad_just_pressed("DPAD_UP") then nav("up")
            elseif i.pad_just_pressed("DPAD_DOWN") then nav("down")
            elseif i.pad_just_pressed("DPAD_LEFT") then nav("left")
            elseif i.pad_just_pressed("DPAD_RIGHT") then nav("right")
            elseif i.pad_just_pressed("A") then nav("accept")
            elseif i.pad_just_pressed("B") then nav("back")
            end
        end
    end
end)

-- Drawn like a stock app: it fills the phone's glass (VISE's projected screen rect), dark with
-- Apple Music red, a now-playing card on top, then the list. No VISE OS status bar or footer.
local BG = { 0.06, 0.06, 0.07 }
local CARD = { 0.13, 0.13, 0.15 }
local RED = { 0.98, 0.24, 0.33 }
local TXT = { 0.96, 0.96, 0.97 }
local MUTED = { 0.60, 0.60, 0.64 }
local SEL = { 0.98, 0.24, 0.33, 0.22 }

local function fit(s: string, max_w: number): string
    if vise.ui.measure_text(s) <= max_w then
        return s
    end
    while #s > 1 and vise.ui.measure_text(s .. "...") > max_w do
        local cut = #s
        while cut > 1 and bit32.band(string.byte(s, cut), 0xC0) == 0x80 do -- keep UTF-8 whole
            cut -= 1
        end
        s = string.sub(s, 1, cut - 1)
    end
    return s .. "..."
end

local function draw_app()
    if not app.visible then
        return
    end
    local r = PhoneApp.screen_pixels()
    local x, y, w, h = r.x, r.y, r.w, r.h
    local ui = vise.ui
    ui.push_clip_rect(x, y, w, h)
    ui.draw_rect(x, y, w, h, BG[1], BG[2], BG[3], 1, 18)

    local pad = math.max(10, math.floor(w * 0.06))
    local cy = y + pad
    ui.draw_text(x + pad, cy, "Apple Music", RED[1], RED[2], RED[3], 1)
    cy += 26

    -- Now playing
    local card_h = 62
    ui.draw_rect(x + pad, cy, w - pad * 2, card_h, CARD[1], CARD[2], CARD[3], 1, 12)
    ui.draw_rect(x + pad, cy + 10, 4, card_h - 20, RED[1], RED[2], RED[3], 1, 2)
    local tw = w - pad * 2 - 24
    if now_title == "" then
        ui.draw_text(x + pad + 14, cy + 22, tr("nothing"), MUTED[1], MUTED[2], MUTED[3], 1)
    else
        ui.draw_text(x + pad + 14, cy + 10, fit(now_title, tw), TXT[1], TXT[2], TXT[3], 1)
        ui.draw_text(x + pad + 14, cy + 34, fit((tr(if now_playing then "playing" else "paused") .. "  -  ") .. now_artist, tw),
            MUTED[1], MUTED[2], MUTED[3], 1)
    end
    cy += card_h + 12

    -- List (rows 2.. ; row 1 is the old now-playing line, drawn as the card above)
    local hint_h = 22
    local row_h = 32
    local list_h = y + h - hint_h - cy
    local visible = math.max(1, math.floor(list_h / row_h))
    local first = 2
    if app.selected - visible + 1 > first then
        first = app.selected - visible + 1
    end
    local ry = cy
    for idx = first, math.min(#app.rows, first + visible - 1) do
        local row = app.rows[idx]
        if row.kind == "header" then
            ui.draw_text(x + pad, ry + 10, string.upper(row.label), RED[1], RED[2], RED[3], 1)
        elseif row.kind == "info" then
            ui.draw_text(x + pad, ry + 8, fit(row.label, w - pad * 2), MUTED[1], MUTED[2], MUTED[3], 1)
        else
            if idx == app.selected then
                ui.draw_rect(x + pad - 6, ry + 1, w - pad * 2 + 12, row_h - 2, SEL[1], SEL[2], SEL[3], SEL[4], 8)
            end
            local right = ""
            if row.kind == "toggle" then
                right = tr(if row.value == true then "yes" else "no")
            elseif row.kind == "choice" and row.choices ~= nil then
                right = "<  " .. row.choices[row.value :: number] .. "  >"
            end
            local rw = if right ~= "" then ui.measure_text(right) + 8 else 0
            ui.draw_text(x + pad, ry + 8, fit(row.label, w - pad * 2 - rw), TXT[1], TXT[2], TXT[3], 1)
            if right ~= "" then
                ui.draw_text(x + w - pad - rw + 8, ry + 8, right, RED[1], RED[2], RED[3], 1)
            end
            ui.draw_line(x + pad, ry + row_h, x + w - pad, ry + row_h, 1, 1, 1, 0.06, 1)
        end
        ry += row_h
    end

    ui.draw_text(x + pad, y + h - hint_h, tr("hint"), MUTED[1], MUTED[2], MUTED[3], 1)
    ui.pop_clip_rect()
end

vise.ui.on_hud(draw_app)

vise.on_unload(function()
    cmd("ui:0")
    if tile_id ~= nil and type(vise.gameui) == "table" then
        vise.gameui.phone.app_remove(tile_id)
    end
end)
