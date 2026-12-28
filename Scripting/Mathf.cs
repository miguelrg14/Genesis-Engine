// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;

namespace Genesis
{
    /// <summary>Calculations with float.</summary>
    public static class Mathf
    {
        /// <summary>3.14159...</summary>
        public const float PI = MathF.PI;
        /// <summary>From degrees to radians.</summary>
        public const float Deg2Rad = PI / 180f;
        /// <summary>From radians to degrees.</summary>
        public const float Rad2Deg = 180f / PI;

        /// <summary>Sine of radians.</summary>
        public static float Sin(float f) => MathF.Sin(f);
        /// <summary>Cosine of radians.</summary>
        public static float Cos(float f) => MathF.Cos(f);
        /// <summary>Square root.</summary>
        public static float Sqrt(float f) => MathF.Sqrt(f);
        /// <summary>Without sign.</summary>
        public static float Abs(float f) => MathF.Abs(f);
        /// <summary>The smallest.</summary>
        public static float Min(float a, float b) => MathF.Min(a, b);
        /// <summary>The largest.</summary>
        public static float Max(float a, float b) => MathF.Max(a, b);
        /// <summary>Down to a whole number.</summary>
        public static float Floor(float f) => MathF.Floor(f);
        /// <summary>To the closest whole number.</summary>
        public static float Round(float f) => MathF.Round(f);
        /// <summary>Kept between two numbers.</summary>
        public static float Clamp(float value, float min, float max) => value < min ? min : value > max ? max : value;
        /// <summary>Kept between 0 and 1.</summary>
        public static float Clamp01(float value) => Clamp(value, 0f, 1f);
        /// <summary>Between a (t = 0) and b (t = 1).</summary>
        public static float Lerp(float a, float b, float t) => a + (b - a) * Clamp01(t);
        /// <summary>From current to target, no more than maxDelta.</summary>
        public static float MoveTowards(float current, float target, float maxDelta) =>
            Abs(target - current) <= maxDelta ? target : current + MathF.Sign(target - current) * maxDelta;
    }
}
