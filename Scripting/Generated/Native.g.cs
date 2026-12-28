// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

// Written from Cs_Table.cpp by Genesis_Engine_Tests.exe --write-bindings. Do not edit.

using System.Runtime.InteropServices;

namespace Genesis
{
    [StructLayout(LayoutKind.Sequential)]
    internal unsafe struct Native
    {
        public delegate* unmanaged[Cdecl]<int, byte*, int, void> log;
        public delegate* unmanaged[Cdecl]<byte*, int, void> set_error;
        public delegate* unmanaged[Cdecl]<uint, int> is_alive;
        public delegate* unmanaged[Cdecl]<byte*, int, uint*, int> find;
        public delegate* unmanaged[Cdecl]<uint, Value*, int> get_name;
        public delegate* unmanaged[Cdecl]<uint, byte*, int, int> set_name;
        public delegate* unmanaged[Cdecl]<uint, Vector3*, int> get_local_position;
        public delegate* unmanaged[Cdecl]<uint, Vector3*, int> set_local_position;
        public delegate* unmanaged[Cdecl]<uint, Quaternion*, int> get_local_rotation;
        public delegate* unmanaged[Cdecl]<uint, Quaternion*, int> set_local_rotation;
        public delegate* unmanaged[Cdecl]<uint, Vector3*, int> get_local_scale;
        public delegate* unmanaged[Cdecl]<uint, Vector3*, int> set_local_scale;
        public delegate* unmanaged[Cdecl]<uint, Vector3*, Quaternion*, int> get_world;
        public delegate* unmanaged[Cdecl]<uint, Vector3*, int> set_world_position;
        public delegate* unmanaged[Cdecl]<uint, Quaternion*, int> set_world_rotation;
    }
}
