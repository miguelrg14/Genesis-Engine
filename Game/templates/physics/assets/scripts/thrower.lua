-- On the camera: it aims, throws balls and counts the boxes that left their place.

local Thrower = script ()

Thrower.ball        = asset ("prefab", "prefabs/ball.json")
Thrower.speed       = range (24, 5, 60)                 -- of a ball, in units per second
Thrower.aim_speed   = 55                                -- degrees per second, with keys or a stick
Thrower.sensitivity = 0.12                              -- of the mouse, while the right button is held

function Thrower:on_create ()
    self.yaw, self.pitch = 0, -13
    self.thrown = 0

    -- Where each box is at the start.
    self.boxes = {}

    for _, box in ipairs (find_all ("Box")) do
        table.insert (self.boxes, { object = box, place = box.transform.position })
    end

    self.fallen_text = find ("Fallen")
    self.thrown_text = find ("Thrown")

    self:every (0.25, self.count)
end

function Thrower:count ()
    local down = 0

    for _, box in ipairs (self.boxes) do
        if box.object.is_alive and box.object.transform.position:distance (box.place) > 0.6 then down = down + 1 end
    end

    self.fallen_text:get ("Ui_Text").text = "Boxes down: " .. down .. " of " .. #self.boxes
end

function Thrower:on_update (dt)
    -- Aim.
    local keys  = input.direction ("move")
    local stick = input.direction ("aim")
    local x     = math.clamp (keys.x + stick.x, -1, 1)
    local y     = math.clamp (keys.y + stick.y, -1, 1)

    self.yaw   = self.yaw   - x * self.aim_speed * dt
    self.pitch = self.pitch + y * self.aim_speed * dt

    if input.is_down ("drag") then
        local mouse = input.mouse_delta ()

        self.yaw   = self.yaw   - mouse.x * self.sensitivity
        self.pitch = self.pitch - mouse.y * self.sensitivity
    end

    self.yaw   = math.clamp (self.yaw,   -55, 55)
    self.pitch = math.clamp (self.pitch, -35, 20)

    local turn = quat.around (vec3 (0, 1, 0), self.yaw) * quat.around (vec3 (1, 0, 0), self.pitch)
    self.transform.rotation = turn

    -- Throw, a bit upwards so that it falls where the sight is.
    if input.was_pressed ("throw") then
        local forward = turn * vec3 (0, 0, -1)
        local ball    = spawn (self.ball, self.transform.position + forward * 1.2 + vec3 (0, -0.35, 0))

        physics.set_velocity (ball, forward * self.speed + vec3 (0, 2.5, 0))
        sound.play ("sounds/knock.wav", 0.5, 1.6)

        self.thrown = self.thrown + 1
        self.thrown_text:get ("Ui_Text").text = "Balls thrown: " .. self.thrown
    end

    -- Everything back: the scene is read again.
    if input.was_pressed ("reset") then load_scene ("scenes/main.json") end
end
