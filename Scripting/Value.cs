// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System.Runtime.InteropServices;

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
    }

    internal enum Kind { Toggle, Number, Whole, Text, Choice, Vec2, Vec3, Color, Rotation, Points, Object, Asset }
}
