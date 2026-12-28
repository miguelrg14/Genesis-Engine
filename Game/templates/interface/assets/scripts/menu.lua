-- All the menus. Each screen is an object "Screen <name>" under the canvas "Menu", and only one
-- is seen. A button says what it does with its name: "open Options", "Back", "item Sword"...

local Menu = script ()

local screens = { "Main", "Inventory", "Levels", "Options", "Pause" }

function Menu:on_create ()
    self.screen = {}

    for _, name in ipairs (screens) do self.screen[name] = find ("Screen " .. name) end

    self.hud    = find ("Game HUD")
    self.music  = find ("Music")
    self.shapes = find_all ("Shape")

    self.turns = {}
    for i, shape in ipairs (self.shapes) do self.turns[i] = shape:get ("Velocity").angular end

    self.stars     = 0
    self.spins     = true
    self.has_music = true
    self.history   = {}
    self.current   = "Main"

    sound.set_volume (find ("Volume"):get ("Ui_Bar").value)

    self:on ("ui_clicked", function (event) self:clicked (event.button.name) end)
    self:on ("ui_changed", function (event)
        if event.bar.name == "Volume" then
            sound.set_volume (event.value)
            find ("Volume text"):get ("Ui_Text").text = "Volume  " .. math.floor (event.value * 100 + 0.5) .. " %"
        end
    end)
end

-- Shows one screen, or the game.
function Menu:show (name)
    self.current = name

    for _, each in ipairs (screens) do self.screen[each]:get ("Ui_Element").visible = each == name end

    self.entity:get ("Ui_Canvas").visible = name ~= "Game"
    self.hud:get ("Ui_Canvas").visible    = name == "Game" or name == "Pause"
    self:turn_shapes ()
end

-- The shapes stop while the game is paused, or if the option says so.
function Menu:turn_shapes ()
    local still = not self.spins or self.current == "Pause"

    for i, shape in ipairs (self.shapes) do
        shape:get ("Velocity").angular = still and vec3 (0, 0, 0) or self.turns[i]
    end
end

-- A screen opened from another remembers it, for "Back".
function Menu:open (name)
    if name == "Game" or name == "Main" or name == "Pause" then self.history = {}
    else table.insert (self.history, self.current) end

    self:show (name)
end

function Menu:back ()
    local before = table.remove (self.history)

    if before then self:show (before)
    elseif self.current == "Pause" then self:show ("Game") end
end

function Menu:clicked (name)
    local screen = name:match ("^open (.+)")
    local item   = name:match ("^item (.+)")
    local level  = name:match ("^level (.+)")

    if screen then
        self:open (screen)
    elseif name == "Back" then
        self:back ()
    elseif item then
        find ("Chosen"):get ("Ui_Text").text = "You picked: " .. item
    elseif level then
        self:open ("Game")
        find ("Hint"):get ("Ui_Text").text = level .. ". Esc or Start: pause"
    elseif name == "Catch" then
        self:catch ()
    elseif name == "Music" then
        self.has_music = not self.has_music
        self.music:get ("Audio_Source").volume = self.has_music and 0.35 or 0
        self:label ("Music", "Music: " .. (self.has_music and "on" or "off"))
    elseif name == "Spin" then
        self.spins = not self.spins
        self:turn_shapes ()
        self:label ("Spin", "Turning shapes: " .. (self.spins and "on" or "off"))
    end
end

-- The text of a button: the scene has other objects with that name ("Music" is also the sound).
function Menu:label (name, text)
    for _, each in ipairs (find_all (name)) do
        local words = each:get ("Ui_Text")
        if words then words.text = text end
    end
end

function Menu:catch ()
    self.stars = self.stars + 1
    find ("Stars"):get ("Ui_Text").text = "Stars: " .. self.stars
end

function Menu:on_update (dt)
    if self.current == "Game" then
        if input.was_pressed ("pause") then self:open ("Pause")
        elseif input.was_pressed ("catch") then self:catch () end
    elseif input.was_pressed ("pause") or input.was_pressed ("back") then
        self:back ()
    end
end
