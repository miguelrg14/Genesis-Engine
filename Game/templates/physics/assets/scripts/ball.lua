-- A thrown ball goes away after a while, so they do not pile up.

local Ball = script ()

Ball.seconds = 9

function Ball:on_create ()
    self:after (self.seconds, function (self) self:destroy () end)
end

function Ball:on_collision (other, normal, speed)
    if speed > 6 then sound.play_at ("sounds/knock.wav", self.transform.position, 0.6) end
end
