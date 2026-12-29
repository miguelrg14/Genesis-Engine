// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

namespace Genesis
{
    // Cs_Value of C++: one value for everything that crosses. The kinds are the ones of Script_Field::Kind.
    [StructLayout(LayoutKind.Explicit, Size = 32)]
    internal unsafe struct Value
    {
        [FieldOffset(0)] public int kind;
        [FieldOffset(4)] public int count;
        [FieldOffset(8)] public float x;
        [FieldOffset(12)] public float y;
        [FieldOffset(16)] public float z;
        [FieldOffset(20)] public float w;
        [FieldOffset(8)] public double number;
        [FieldOffset(8)] public long whole;
        [FieldOffset(8)] public uint entity;
        [FieldOffset(24)] public byte* data;

        internal readonly string Text() => data == null ? "" : Encoding.UTF8.GetString(data, count);

        // A value of a message or an event. A text is pinned in `held`, which the caller frees.
        internal static Value From(object given, List<GCHandle> held)
        {
            var value = new Value();

            switch (given)
            {
                case null: value.kind = (int)Kind.Object; value.entity = uint.MaxValue; break;
                case bool flag: value.kind = (int)Kind.Toggle; value.whole = flag ? 1 : 0; break;
                case int or long or short or byte or uint: value.kind = (int)Kind.Whole; value.whole = Convert.ToInt64(given); break;
                case float or double: value.kind = (int)Kind.Number; value.number = Convert.ToDouble(given); break;
                case Vector2 v: value.kind = (int)Kind.Vec2; value.x = v.x; value.y = v.y; break;
                case Vector3 v: value.kind = (int)Kind.Vec3; value.x = v.x; value.y = v.y; value.z = v.z; break;
                case Color c: value.kind = (int)Kind.Color; value.x = c.r; value.y = c.g; value.z = c.b; break;
                case Quaternion q: value.kind = (int)Kind.Rotation; value.x = q.x; value.y = q.y; value.z = q.z; value.w = q.w; break;
                case EngineObject o: value.kind = (int)Kind.Object; value.entity = o.entity; break;
                case string or Enum or Asset:
                    var pinned = GCHandle.Alloc(Encoding.UTF8.GetBytes(given is Asset asset ? asset.path : given.ToString()), GCHandleType.Pinned);
                    held.Add(pinned);
                    value.kind = (int)Kind.Text;
                    value.data = (byte*)pinned.AddrOfPinnedObject();
                    value.count = ((byte[])pinned.Target).Length;
                    break;
                default: throw new ArgumentException($"A {given.GetType().Name} cannot travel in a message or an event.");
            }

            return value;
        }

        // What C# gets for it.
        internal readonly object Boxed() => (Kind)kind switch
        {
            Kind.Toggle => whole != 0,
            Kind.Number => number,
            Kind.Whole => whole,
            Kind.Text => Text(),
            Kind.Vec2 => new Vector2(x, y),
            Kind.Vec3 => new Vector3(x, y, z),
            Kind.Color => new Color(x, y, z),
            Kind.Rotation => new Quaternion(x, y, z, w),
            Kind.Object => GameObject.Of(entity),
            _ => null
        };
    }

    internal enum Kind { Toggle, Number, Whole, Text, Choice, Vec2, Vec3, Color, Rotation, Points, Object, Asset, Empty }

    // The bytes of the names that are used again and again, so that no frame makes garbage.
    internal static class Utf8
    {
        private static readonly Dictionary<string, byte[]> known = new();

        internal static byte[] Of(string text)
        {
            text ??= "";
            if (known.TryGetValue(text, out byte[] bytes)) return bytes;

            if (known.Count > 2000) known.Clear();

            // Never empty: `fixed` of an empty array is null.
            bytes = text.Length == 0 ? new byte[1] : Encoding.UTF8.GetBytes(text);
            if (text.Length > 0) known[text] = bytes;
            return text.Length == 0 ? Array.Empty<byte>() : bytes;
        }
    }
}
