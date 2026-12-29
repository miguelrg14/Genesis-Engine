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

        /// <summary>Larger than any number.</summary>
        public const float Infinity = float.PositiveInfinity;
        /// <summary>Smaller than any number.</summary>
        public const float NegativeInfinity = float.NegativeInfinity;
        /// <summary>A very small number.</summary>
        public const float Epsilon = float.Epsilon;

        /// <summary>Tangent of radians.</summary>
        public static float Tan(float f) => MathF.Tan(f);
        /// <summary>Radians of a sine.</summary>
        public static float Asin(float f) => MathF.Asin(f);
        /// <summary>Radians of a cosine.</summary>
        public static float Acos(float f) => MathF.Acos(f);
        /// <summary>Radians of a tangent.</summary>
        public static float Atan(float f) => MathF.Atan(f);
        /// <summary>Radians of the direction (x, y).</summary>
        public static float Atan2(float y, float x) => MathF.Atan2(y, x);
        /// <summary>f to the power p.</summary>
        public static float Pow(float f, float p) => MathF.Pow(f, p);
        /// <summary>e to a power.</summary>
        public static float Exp(float power) => MathF.Exp(power);
        /// <summary>Natural logarithm.</summary>
        public static float Log(float f) => MathF.Log(f);
        /// <summary>Logarithm of base 10.</summary>
        public static float Log10(float f) => MathF.Log10(f);
        /// <summary>Up to a whole number.</summary>
        public static float Ceil(float f) => MathF.Ceiling(f);
        /// <summary>Down, as int.</summary>
        public static int FloorToInt(float f) => (int)MathF.Floor(f);
        /// <summary>Up, as int.</summary>
        public static int CeilToInt(float f) => (int)MathF.Ceiling(f);
        /// <summary>To the closest, as int.</summary>
        public static int RoundToInt(float f) => (int)MathF.Round(f);
        /// <summary>1 or -1; 0 counts as positive, as in Unity.</summary>
        public static float Sign(float f) => f < 0f ? -1f : 1f;
        /// <summary>The smallest.</summary>
        public static int Min(int a, int b) => Math.Min(a, b);
        /// <summary>The largest.</summary>
        public static int Max(int a, int b) => Math.Max(a, b);
        /// <summary>Without sign.</summary>
        public static int Abs(int value) => Math.Abs(value);
        /// <summary>Kept between two numbers.</summary>
        public static int Clamp(int value, int min, int max) => value < min ? min : value > max ? max : value;
        /// <summary>t again and again from 0 to length.</summary>
        public static float Repeat(float t, float length) => Clamp(t - MathF.Floor(t / length) * length, 0f, length);
        /// <summary>From 0 to length and back.</summary>
        public static float PingPong(float t, float length) => length - MathF.Abs(Repeat(t, length * 2f) - length);
        /// <summary>The shortest way from an angle to another, in degrees.</summary>
        public static float DeltaAngle(float current, float target)
        {
            float delta = Repeat(target - current, 360f);
            return delta > 180f ? delta - 360f : delta;
        }
        /// <summary>Lerp of angles in degrees, by the short way.</summary>
        public static float LerpAngle(float a, float b, float t) => a + DeltaAngle(a, b) * Clamp01(t);
        /// <summary>MoveTowards of angles in degrees.</summary>
        public static float MoveTowardsAngle(float current, float target, float maxDelta)
        {
            float delta = DeltaAngle(current, target);
            return MathF.Abs(delta) <= maxDelta ? target : MoveTowards(current, current + delta, maxDelta);
        }
        /// <summary>Lerp that goes past the ends.</summary>
        public static float LerpUnclamped(float a, float b, float t) => a + (b - a) * t;
        /// <summary>The t that Lerp would need to give value.</summary>
        public static float InverseLerp(float a, float b, float value) => a == b ? 0f : Clamp01((value - a) / (b - a));
        /// <summary>Lerp that starts and ends softly.</summary>
        public static float SmoothStep(float from, float to, float t)
        {
            t = Clamp01(t);
            return Lerp(from, to, t * t * (3f - 2f * t));
        }
        /// <summary>Almost the same.</summary>
        public static bool Approximately(float a, float b) => MathF.Abs(b - a) < MathF.Max(1e-6f * MathF.Max(MathF.Abs(a), MathF.Abs(b)), 1e-5f);

        /// <summary>Goes to a target softly, without going past. `currentVelocity` is kept between calls.</summary>
        public static float SmoothDamp(float current, float target, ref float currentVelocity, float smoothTime, float maxSpeed = Infinity)
        {
            float delta = Time.deltaTime;
            smoothTime = Max(0.0001f, smoothTime);

            float omega = 2f / smoothTime, x = omega * delta;
            float decay = 1f / (1f + x + 0.48f * x * x + 0.235f * x * x * x);
            float change = Clamp(current - target, -maxSpeed * smoothTime, maxSpeed * smoothTime);
            float near = current - change;
            float temp = (currentVelocity + omega * change) * delta;

            currentVelocity = (currentVelocity - omega * temp) * decay;
            float output = near + (change + temp) * decay;

            if (target - current > 0f == output > target)
            {
                output = target;
                currentVelocity = 0f;
            }

            return output;
        }
    }
}
