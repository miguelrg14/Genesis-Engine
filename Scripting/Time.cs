// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

namespace Genesis
{
    /// <summary>The time of the game.</summary>
    public static class Time
    {
        private static float frame;
        internal static bool in_fixed_step;

        /// <summary>Seconds since the last frame; in FixedUpdate, the fixed step.</summary>
        public static float deltaTime { get => in_fixed_step ? fixedDeltaTime : frame; internal set => frame = value; }

        /// <summary>Seconds of game since it started.</summary>
        public static float time { get; internal set; }

        /// <summary>Frames since it started.</summary>
        public static int frameCount { get; internal set; }

        /// <summary>The step of the physics.</summary>
        public static float fixedDeltaTime => 1f / 60f;
    }
}
