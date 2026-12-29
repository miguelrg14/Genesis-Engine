// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.Globalization;
using System.Runtime.InteropServices;

namespace Genesis
{
    /// <summary>A point or a direction.</summary>
    [StructLayout(LayoutKind.Sequential)]
    public struct Vector3 : IEquatable<Vector3>
    {
        /// <summary>Right.</summary>
        public float x;
        /// <summary>Up.</summary>
        public float y;
        /// <summary>Back: forward is -Z.</summary>
        public float z;

        /// <summary>From its numbers.</summary>
        public Vector3(float x, float y, float z = 0f) { this.x = x; this.y = y; this.z = z; }

        /// <summary>(0, 0, 0)</summary>
        public static Vector3 zero => new(0f, 0f, 0f);
        /// <summary>(1, 1, 1)</summary>
        public static Vector3 one => new(1f, 1f, 1f);
        /// <summary>(0, 1, 0)</summary>
        public static Vector3 up => new(0f, 1f, 0f);
        /// <summary>(0, -1, 0)</summary>
        public static Vector3 down => new(0f, -1f, 0f);
        /// <summary>(1, 0, 0)</summary>
        public static Vector3 right => new(1f, 0f, 0f);
        /// <summary>(-1, 0, 0)</summary>
        public static Vector3 left => new(-1f, 0f, 0f);
        /// <summary>(0, 0, -1): the engine is right-handed.</summary>
        public static Vector3 forward => new(0f, 0f, -1f);
        /// <summary>(0, 0, 1)</summary>
        public static Vector3 back => new(0f, 0f, 1f);

        /// <summary>Length.</summary>
        public readonly float magnitude => MathF.Sqrt(x * x + y * y + z * z);
        /// <summary>Length squared.</summary>
        public readonly float sqrMagnitude => x * x + y * y + z * z;
        /// <summary>The same direction with length 1.</summary>
        public readonly Vector3 normalized { get { float length = magnitude; return length > 1e-5f ? this / length : zero; } }

        /// <summary>Dot product.</summary>
        public static float Dot(Vector3 a, Vector3 b) => a.x * b.x + a.y * b.y + a.z * b.z;
        /// <summary>Cross product.</summary>
        public static Vector3 Cross(Vector3 a, Vector3 b) => new(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
        /// <summary>Distance between two points.</summary>
        public static float Distance(Vector3 a, Vector3 b) => (a - b).magnitude;
        /// <summary>Between a (t = 0) and b (t = 1).</summary>
        public static Vector3 Lerp(Vector3 a, Vector3 b, float t) => a + (b - a) * Mathf.Clamp01(t);

        /// <summary>From current to target, no more than maxDistanceDelta.</summary>
        public static Vector3 MoveTowards(Vector3 current, Vector3 target, float maxDistanceDelta)
        {
            Vector3 way = target - current;
            float length = way.magnitude;
            return length <= maxDistanceDelta || length == 0f ? target : current + way / length * maxDistanceDelta;
        }

        /// <summary>Multiplies part by part.</summary>
        public static Vector3 Scale(Vector3 a, Vector3 b) => new(a.x * b.x, a.y * b.y, a.z * b.z);
        /// <summary>The smallest of each part.</summary>
        public static Vector3 Min(Vector3 a, Vector3 b) => new(MathF.Min(a.x, b.x), MathF.Min(a.y, b.y), MathF.Min(a.z, b.z));
        /// <summary>The largest of each part.</summary>
        public static Vector3 Max(Vector3 a, Vector3 b) => new(MathF.Max(a.x, b.x), MathF.Max(a.y, b.y), MathF.Max(a.z, b.z));
        /// <summary>The same with a length of maxLength at most.</summary>
        public static Vector3 ClampMagnitude(Vector3 vector, float maxLength) =>
            vector.sqrMagnitude > maxLength * maxLength ? vector.normalized * maxLength : vector;
        /// <summary>The part of a vector along another.</summary>
        public static Vector3 Project(Vector3 vector, Vector3 onNormal)
        {
            float length = onNormal.sqrMagnitude;
            return length < 1e-10f ? zero : onNormal * (Dot(vector, onNormal) / length);
        }
        /// <summary>The part of a vector along a plane.</summary>
        public static Vector3 ProjectOnPlane(Vector3 vector, Vector3 planeNormal) => vector - Project(vector, planeNormal);
        /// <summary>Bounced off a surface.</summary>
        public static Vector3 Reflect(Vector3 direction, Vector3 normal) => direction - normal * (2f * Dot(direction, normal));
        /// <summary>Degrees between two directions.</summary>
        public static float Angle(Vector3 from, Vector3 to)
        {
            float length = MathF.Sqrt(from.sqrMagnitude * to.sqrMagnitude);
            return length < 1e-10f ? 0f : MathF.Acos(Math.Clamp(Dot(from, to) / length, -1f, 1f)) * Mathf.Rad2Deg;
        }
        /// <summary>Degrees between two directions, with the side as seen around an axis.</summary>
        public static float SignedAngle(Vector3 from, Vector3 to, Vector3 axis) => Angle(from, to) * (Dot(axis, Cross(from, to)) < 0f ? -1f : 1f);
        /// <summary>Turns a towards b, and goes from one length to the other.</summary>
        public static Vector3 Slerp(Vector3 a, Vector3 b, float t)
        {
            t = Mathf.Clamp01(t);
            Quaternion turn = Quaternion.Slerp(Quaternion.identity, Quaternion.FromToRotation(a, b), t);
            return turn * a.normalized * Mathf.Lerp(a.magnitude, b.magnitude, t);
        }
        /// <summary>Goes to a target softly. `currentVelocity` is kept between calls.</summary>
        public static Vector3 SmoothDamp(Vector3 current, Vector3 target, ref Vector3 currentVelocity, float smoothTime,
                                         float maxSpeed = Mathf.Infinity) => new(
            Mathf.SmoothDamp(current.x, target.x, ref currentVelocity.x, smoothTime, maxSpeed),
            Mathf.SmoothDamp(current.y, target.y, ref currentVelocity.y, smoothTime, maxSpeed),
            Mathf.SmoothDamp(current.z, target.z, ref currentVelocity.z, smoothTime, maxSpeed));

        /// <summary>Gives it length 1.</summary>
        public void Normalize() => this = normalized;

        /// <summary>Sum.</summary>
        public static Vector3 operator +(Vector3 a, Vector3 b) => new(a.x + b.x, a.y + b.y, a.z + b.z);
        /// <summary>Difference.</summary>
        public static Vector3 operator -(Vector3 a, Vector3 b) => new(a.x - b.x, a.y - b.y, a.z - b.z);
        /// <summary>Opposite.</summary>
        public static Vector3 operator -(Vector3 a) => new(-a.x, -a.y, -a.z);
        /// <summary>Scaled.</summary>
        public static Vector3 operator *(Vector3 a, float s) => new(a.x * s, a.y * s, a.z * s);
        /// <summary>Scaled.</summary>
        public static Vector3 operator *(float s, Vector3 a) => a * s;
        /// <summary>Divided.</summary>
        public static Vector3 operator /(Vector3 a, float s) => new(a.x / s, a.y / s, a.z / s);
        /// <summary>Almost the same.</summary>
        public static bool operator ==(Vector3 a, Vector3 b) => (a - b).sqrMagnitude < 1e-10f;
        /// <summary>Different.</summary>
        public static bool operator !=(Vector3 a, Vector3 b) => !(a == b);

        /// <inheritdoc/>
        public readonly bool Equals(Vector3 other) => x.Equals(other.x) && y.Equals(other.y) && z.Equals(other.z);
        /// <inheritdoc/>
        public override readonly bool Equals(object other) => other is Vector3 value && Equals(value);
        /// <inheritdoc/>
        public override readonly int GetHashCode() => HashCode.Combine(x, y, z);
        /// <inheritdoc/>
        public override readonly string ToString() => string.Format(CultureInfo.InvariantCulture, "({0:F2}, {1:F2}, {2:F2})", x, y, z);
    }
}
