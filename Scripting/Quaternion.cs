// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.Globalization;
using System.Runtime.InteropServices;

namespace Genesis
{
    /// <summary>A rotation. The degrees are the ones that the inspector shows.</summary>
    [StructLayout(LayoutKind.Sequential)]
    public struct Quaternion : IEquatable<Quaternion>
    {
        /// <summary>First of the axis.</summary>
        public float x;
        /// <summary>Second of the axis.</summary>
        public float y;
        /// <summary>Third of the axis.</summary>
        public float z;
        /// <summary>The turn.</summary>
        public float w;

        /// <summary>From its numbers.</summary>
        public Quaternion(float x, float y, float z, float w) { this.x = x; this.y = y; this.z = z; this.w = w; }

        /// <summary>No rotation.</summary>
        public static Quaternion identity => new(0f, 0f, 0f, 1f);

        /// <summary>Degrees around an axis.</summary>
        public static Quaternion AngleAxis(float angle, Vector3 axis)
        {
            float half = angle * Mathf.Deg2Rad * 0.5f;
            Vector3 v = axis.normalized * MathF.Sin(half);
            return new Quaternion(v.x, v.y, v.z, MathF.Cos(half));
        }

        /// <summary>From degrees around X, Y and Z.</summary>
        public static Quaternion Euler(float x, float y, float z)
        {
            float cx = MathF.Cos(x * Mathf.Deg2Rad * 0.5f), sx = MathF.Sin(x * Mathf.Deg2Rad * 0.5f);
            float cy = MathF.Cos(y * Mathf.Deg2Rad * 0.5f), sy = MathF.Sin(y * Mathf.Deg2Rad * 0.5f);
            float cz = MathF.Cos(z * Mathf.Deg2Rad * 0.5f), sz = MathF.Sin(z * Mathf.Deg2Rad * 0.5f);

            return new Quaternion(sx * cy * cz - cx * sy * sz,
                                  cx * sy * cz + sx * cy * sz,
                                  cx * cy * sz - sx * sy * cz,
                                  cx * cy * cz + sx * sy * sz);
        }

        /// <summary>From degrees around X, Y and Z.</summary>
        public static Quaternion Euler(Vector3 euler) => Euler(euler.x, euler.y, euler.z);

        /// <summary>Degrees around X, Y and Z.</summary>
        public readonly Vector3 eulerAngles
        {
            get
            {
                float pitch = MathF.Atan2(2f * (y * z + w * x), w * w - x * x - y * y + z * z);
                float yaw = MathF.Asin(Math.Clamp(-2f * (x * z - w * y), -1f, 1f));
                float roll = MathF.Atan2(2f * (x * y + w * z), w * w + x * x - y * y - z * z);
                return new Vector3(pitch, yaw, roll) * Mathf.Rad2Deg;
            }
        }

        /// <summary>The same with length 1.</summary>
        public readonly Quaternion normalized
        {
            get
            {
                float length = MathF.Sqrt(x * x + y * y + z * z + w * w);
                return length > 0f ? new Quaternion(x / length, y / length, z / length, w / length) : identity;
            }
        }

        /// <summary>The opposite turn.</summary>
        public static Quaternion Inverse(Quaternion q) => new(-q.x, -q.y, -q.z, q.w);

        /// <summary>Between a (t = 0) and b (t = 1), by the short way.</summary>
        public static Quaternion Slerp(Quaternion a, Quaternion b, float t)
        {
            var result = System.Numerics.Quaternion.Slerp(new System.Numerics.Quaternion(a.x, a.y, a.z, a.w),
                                                          new System.Numerics.Quaternion(b.x, b.y, b.z, b.w), Mathf.Clamp01(t));
            return new Quaternion(result.X, result.Y, result.Z, result.W);
        }

        /// <summary>The turn that makes forward (-Z) look along `forwards`.</summary>
        public static Quaternion LookRotation(Vector3 forwards) => LookRotation(forwards, Vector3.up);

        /// <summary>The same with another top.</summary>
        public static Quaternion LookRotation(Vector3 forwards, Vector3 upwards)
        {
            Vector3 back = -forwards.normalized;
            if (back.sqrMagnitude < 0.5f) return identity;

            Vector3 side = Vector3.Cross(upwards, back);
            if (side.sqrMagnitude < 1e-8f) side = Vector3.Cross(MathF.Abs(back.y) < 0.9f ? Vector3.up : Vector3.right, back);
            side = side.normalized;
            Vector3 top = Vector3.Cross(back, side);

            var matrix = new System.Numerics.Matrix4x4(side.x, side.y, side.z, 0f, top.x, top.y, top.z, 0f, back.x, back.y, back.z, 0f, 0f, 0f, 0f, 1f);
            var turn = System.Numerics.Quaternion.CreateFromRotationMatrix(matrix);
            return new Quaternion(turn.X, turn.Y, turn.Z, turn.W);
        }

        /// <summary>The shortest turn that takes a direction to another.</summary>
        public static Quaternion FromToRotation(Vector3 from, Vector3 to)
        {
            Vector3 a = from.normalized, b = to.normalized;
            float dot = Vector3.Dot(a, b);

            if (dot < -0.999999f) return AngleAxis(180f, Vector3.Cross(MathF.Abs(a.x) < 0.9f ? Vector3.right : Vector3.up, a));

            Vector3 axis = Vector3.Cross(a, b);
            return new Quaternion(axis.x, axis.y, axis.z, 1f + dot).normalized;
        }

        /// <summary>Degrees between two turns.</summary>
        public static float Angle(Quaternion a, Quaternion b)
        {
            float dot = MathF.Abs(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w);
            return dot > 0.999999f ? 0f : 2f * MathF.Acos(MathF.Min(dot, 1f)) * Mathf.Rad2Deg;
        }

        /// <summary>From one turn to another, no more than maxDegreesDelta.</summary>
        public static Quaternion RotateTowards(Quaternion from, Quaternion to, float maxDegreesDelta)
        {
            float angle = Angle(from, to);
            return angle == 0f ? to : Slerp(from, to, Mathf.Clamp01(maxDegreesDelta / angle));
        }

        /// <summary>The same as Slerp.</summary>
        public static Quaternion Lerp(Quaternion a, Quaternion b, float t) => Slerp(a, b, t);

        /// <summary>Two turns, the right one first.</summary>
        public static Quaternion operator *(Quaternion a, Quaternion b) => new(
            a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y + a.y * b.w + a.z * b.x - a.x * b.z,
            a.w * b.z + a.z * b.w + a.x * b.y - a.y * b.x,
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z);

        /// <summary>A direction, turned.</summary>
        public static Vector3 operator *(Quaternion q, Vector3 v)
        {
            Vector3 axis = new(q.x, q.y, q.z);
            Vector3 twice = Vector3.Cross(axis, v) * 2f;
            return v + twice * q.w + Vector3.Cross(axis, twice);
        }

        /// <summary>Almost the same turn.</summary>
        public static bool operator ==(Quaternion a, Quaternion b) => MathF.Abs(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w) > 0.999999f;
        /// <summary>Different.</summary>
        public static bool operator !=(Quaternion a, Quaternion b) => !(a == b);

        /// <inheritdoc/>
        public readonly bool Equals(Quaternion other) => x.Equals(other.x) && y.Equals(other.y) && z.Equals(other.z) && w.Equals(other.w);
        /// <inheritdoc/>
        public override readonly bool Equals(object other) => other is Quaternion value && Equals(value);
        /// <inheritdoc/>
        public override readonly int GetHashCode() => HashCode.Combine(x, y, z, w);
        /// <inheritdoc/>
        public override readonly string ToString() => string.Format(CultureInfo.InvariantCulture, "({0:F2}, {1:F2}, {2:F2}, {3:F2})", x, y, z, w);
    }
}
