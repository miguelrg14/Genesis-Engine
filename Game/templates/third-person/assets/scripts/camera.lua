-- A camera behind the player: the mouse or the right stick turn it around.

local Camera = script ()

Camera.target      = object ()                          -- what it follows
Camera.distance    = range (5, 2, 12)
Camera.height      = 0.9                                -- it looks a bit over the feet
Camera.sensitivity = 0.15                               -- of the mouse, in degrees per pixel
Camera.stick_speed = 130                                -- degrees per second

function Camera:on_create ()
    self.yaw   = 0
    self.pitch = -18
end

function Camera:on_update (dt)
    local mouse = input.is_mouse_captured () and input.mouse_delta () or vec2 (0, 0)
    local stick = input.direction ("look")

    self.yaw   = self.yaw - mouse.x * self.sensitivity - stick.x * self.stick_speed * dt
    self.pitch = math.clamp (self.pitch - mouse.y * self.sensitivity + stick.y * self.stick_speed * dt, -65, 15)

    local turn  = quat.around (vec3 (0, 1, 0), self.yaw) * quat.around (vec3 (1, 0, 0), self.pitch)
    local back  = turn * vec3 (0, 0, 1)
    local focus = self.target.transform.world_position + vec3 (0, self.height, 0)

    -- A wall between the player and the camera brings it closer.
    local far = self.distance
    local hit = physics.raycast (focus, back, far, { ignore = self.target, only_static = true })

    if hit then far = math.max (hit.distance - 0.25, 0.6) end

    self.transform.position = focus + back * far
    self.transform.rotation = turn
end
