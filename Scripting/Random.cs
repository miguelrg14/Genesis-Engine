// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;

namespace Genesis
{
    /// <summary>Chance, with the names of Unity.</summary>
    public static class Random
    {
        private static System.Random source = new();

        /// <summary>The same numbers again for the same seed.</summary>
        public static void InitState(int seed) => source = new System.Random(seed);

        /// <summary>From 0 to 1.</summary>
        public static float value => source.NextSingle();

        /// <summary>From min to max, both possible.</summary>
        public static float Range(float min, float max) => min + (max - min) * source.NextSingle();

        /// <summary>A whole number from min up to max, which is not possible, as in Unity.</summary>
        public static int Range(int min, int max) => min >= max ? min : source.Next(min, max);

        /// <summary>A point inside a ball of radius 1.</summary>
        public static Vector3 insideUnitSphere
        {
            get
            {
                Vector3 point;
                do point = new Vector3(Range(-1f, 1f), Range(-1f, 1f), Range(-1f, 1f));
                while (point.sqrMagnitude > 1f);
                return point;
            }
        }

        /// <summary>A point of the surface of that ball.</summary>
        public static Vector3 onUnitSphere
        {
            get
            {
                Vector3 point;
                do point = insideUnitSphere;
                while (point.sqrMagnitude < 0.01f);
                return point.normalized;
            }
        }

        /// <summary>A point inside a circle of radius 1.</summary>
        public static Vector2 insideUnitCircle
        {
            get
            {
                Vector2 point;
                do point = new Vector2(Range(-1f, 1f), Range(-1f, 1f));
                while (point.sqrMagnitude > 1f);
                return point;
            }
        }

        /// <summary>Any rotation.</summary>
        public static Quaternion rotation => Quaternion.LookRotation(onUnitSphere, onUnitSphere);
    }
}
