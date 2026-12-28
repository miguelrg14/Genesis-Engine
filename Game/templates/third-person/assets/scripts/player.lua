-- The player: it walks and runs where the camera looks, and jumps.
-- The object has a Character, which stops at walls and walks up steps; the fox is its child.

local Player = script ()

Player.camera = object ()                               -- "move" goes where this one looks
Player.walk_speed = range (2.4, 0, 10)                      -- units per second
Player.run_speed  = range (6, 0, 15)
Player.jump_speed = range (8, 0, 20)                        -- upwards speed of a jump

function Player:on_create ()
    self.start = self.transform.position
end

function Player:on_update (dt)
    local character = self.entity:get ("Character")
    local way       = input.direction ("move")          -- x to the right, y forward

    -- The floor directions of the camera.
    local forward = self.camera.transform.forward:with_y (0):normalized ()
    local right   = self.camera.transform.right:with_y (0):normalized ()

    local move = right * way.x + forward * way.y
    if move:length () > 1 then move = move:normalized () end

    local speed = input.is_down ("run") and self.run_speed or self.walk_speed
    local velocity = move * speed

    -- Gravity is in y and stays, except when it jumps.
    local up = character.velocity.y

    if character.is_grounded and input.was_pressed ("jump") then
        up = self.jump_speed
        sound.play ("sounds/jump.wav", 0.4)
    end

    character.velocity = velocity:with_y (up)

    -- It turns little by little to where it goes.
    if move:length () > 0.1 then
        self.transform.rotation = quat.slerp (self.transform.rotation, quat.look (move), math.clamp (dt * 12, 0, 1))
    end

    -- The animation graph chooses the clip with these two (animations/fox_jump.json).
    animation.set (self.entity, "speed", velocity:length ())
    animation.set (self.entity, "air", not character.is_grounded)

    -- Fallen out of the world: back to the start.
    if self.transform.position.y < -10 then self.transform.position = self.start end
end

-- The walk and run clips mark when a paw touches the ground.
function Player:on_animation_event (name)
    local character = self.entity:get ("Character")

    if name ~= "step" or not character.is_grounded then return end

    sound.play ("sounds/land.wav", 0.12, 1.7)

    -- Running raises dust.
    if animation.get (self.entity, "speed") > 4.5 then spawn ("prefabs/dust.json", self.transform.world_position) end
end
