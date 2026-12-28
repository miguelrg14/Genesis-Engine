// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;

namespace Genesis
{
    /// <summary>A colour, from 0 to 1. A field of a script does not keep the alpha.</summary>
    public struct Color : IEquatable<Color>
    {
        /// <summary>Red.</summary>
        public float r;
        /// <summary>Green.</summary>
        public float g;
        /// <summary>Blue.</summary>
        public float b;
        /// <summary>Opacity.</summary>
        public float a;

        /// <summary>From its numbers.</summary>
        public Color(float r, float g, float b, float a = 1f) { this.r = r; this.g = g; this.b = b; this.a = a; }

        /// <summary>White.</summary>
        public static Color white => new(1f, 1f, 1f);
        /// <summary>Black.</summary>
        public static Color black => new(0f, 0f, 0f);
        /// <summary>Red.</summary>
        public static Color red => new(1f, 0f, 0f);
        /// <summary>Green.</summary>
        public static Color green => new(0f, 1f, 0f);
        /// <summary>Blue.</summary>
        public static Color blue => new(0f, 0f, 1f);
        /// <summary>Yellow.</summary>
        public static Color yellow => new(1f, 0.92f, 0.016f);

        /// <summary>Between two colours.</summary>
        public static Color Lerp(Color from, Color to, float t)
        {
            t = Mathf.Clamp01(t);
            return new Color(from.r + (to.r - from.r) * t, from.g + (to.g - from.g) * t, from.b + (to.b - from.b) * t, from.a + (to.a - from.a) * t);
        }

        /// <summary>The same.</summary>
        public static bool operator ==(Color left, Color right) => left.Equals(right);
        /// <summary>Different.</summary>
        public static bool operator !=(Color left, Color right) => !left.Equals(right);

        /// <inheritdoc/>
        public readonly bool Equals(Color other) => r.Equals(other.r) && g.Equals(other.g) && b.Equals(other.b) && a.Equals(other.a);
        /// <inheritdoc/>
        public override readonly bool Equals(object other) => other is Color value && Equals(value);
        /// <inheritdoc/>
        public override readonly int GetHashCode() => HashCode.Combine(r, g, b, a);
    }
}
