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
