// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.Globalization;
using System.Runtime.InteropServices;

namespace Genesis
{
    /// <summary>Two numbers.</summary>
    [StructLayout(LayoutKind.Sequential)]
    public struct Vector2 : IEquatable<Vector2>
    {
        /// <summary>First.</summary>
        public float x;
        /// <summary>Second.</summary>
        public float y;

        /// <summary>From its numbers.</summary>
        public Vector2(float x, float y) { this.x = x; this.y = y; }

        /// <summary>(0, 0)</summary>
        public static Vector2 zero => new(0f, 0f);
        /// <summary>(1, 1)</summary>
        public static Vector2 one => new(1f, 1f);
        /// <summary>(0, 1)</summary>
        public static Vector2 up => new(0f, 1f);
        /// <summary>(1, 0)</summary>
        public static Vector2 right => new(1f, 0f);

        /// <summary>Length.</summary>
        public readonly float magnitude => MathF.Sqrt(x * x + y * y);
        /// <summary>Length squared.</summary>
        public readonly float sqrMagnitude => x * x + y * y;
        /// <summary>The same direction with length 1.</summary>
        public readonly Vector2 normalized { get { float length = magnitude; return length > 1e-5f ? this / length : zero; } }

        /// <summary>Dot product.</summary>
        public static float Dot(Vector2 a, Vector2 b) => a.x * b.x + a.y * b.y;
        /// <summary>Distance between two points.</summary>
        public static float Distance(Vector2 a, Vector2 b) => (a - b).magnitude;
        /// <summary>Between a (t = 0) and b (t = 1).</summary>
        public static Vector2 Lerp(Vector2 a, Vector2 b, float t) => a + (b - a) * Mathf.Clamp01(t);

        /// <summary>From current to target, no more than maxDistanceDelta.</summary>
        public static Vector2 MoveTowards(Vector2 current, Vector2 target, float maxDistanceDelta)
        {
            Vector2 way = target - current;
            float length = way.magnitude;
            return length <= maxDistanceDelta || length == 0f ? target : current + way / length * maxDistanceDelta;
        }
        /// <summary>The same with a length of maxLength at most.</summary>
        public static Vector2 ClampMagnitude(Vector2 vector, float maxLength) =>
            vector.sqrMagnitude > maxLength * maxLength ? vector.normalized * maxLength : vector;
        /// <summary>Gives it length 1.</summary>
        public void Normalize() => this = normalized;
        /// <summary>In the plane XY.</summary>
        public static implicit operator Vector3(Vector2 v) => new(v.x, v.y, 0f);
        /// <summary>Forgets z.</summary>
        public static implicit operator Vector2(Vector3 v) => new(v.x, v.y);

        /// <summary>Sum.</summary>
        public static Vector2 operator +(Vector2 a, Vector2 b) => new(a.x + b.x, a.y + b.y);
        /// <summary>Difference.</summary>
        public static Vector2 operator -(Vector2 a, Vector2 b) => new(a.x - b.x, a.y - b.y);
        /// <summary>Opposite.</summary>
        public static Vector2 operator -(Vector2 a) => new(-a.x, -a.y);
        /// <summary>Scaled.</summary>
        public static Vector2 operator *(Vector2 a, float s) => new(a.x * s, a.y * s);
        /// <summary>Scaled.</summary>
        public static Vector2 operator *(float s, Vector2 a) => a * s;
        /// <summary>Divided.</summary>
        public static Vector2 operator /(Vector2 a, float s) => new(a.x / s, a.y / s);
        /// <summary>Almost the same.</summary>
        public static bool operator ==(Vector2 a, Vector2 b) => (a - b).sqrMagnitude < 1e-10f;
        /// <summary>Different.</summary>
        public static bool operator !=(Vector2 a, Vector2 b) => !(a == b);

        /// <inheritdoc/>
        public readonly bool Equals(Vector2 other) => x.Equals(other.x) && y.Equals(other.y);
        /// <inheritdoc/>
        public override readonly bool Equals(object other) => other is Vector2 value && Equals(value);
        /// <inheritdoc/>
        public override readonly int GetHashCode() => HashCode.Combine(x, y);
        /// <inheritdoc/>
        public override readonly string ToString() => string.Format(CultureInfo.InvariantCulture, "({0:F2}, {1:F2})", x, y);
    }
}
