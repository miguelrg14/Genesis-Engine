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
        public delegate* unmanaged[Cdecl]<Value*, int> get_error;
        public delegate* unmanaged[Cdecl]<uint, int> is_alive;
        public delegate* unmanaged[Cdecl]<byte*, int, uint*, int> find;
        public delegate* unmanaged[Cdecl]<byte*, int, uint*, int, int*, int> find_all;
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
        public delegate* unmanaged[Cdecl]<uint, uint*, int> get_parent;
        public delegate* unmanaged[Cdecl]<uint, uint, int, int> set_parent;
        public delegate* unmanaged[Cdecl]<uint, uint*, int, int*, int> get_children;
        public delegate* unmanaged[Cdecl]<uint, int> destroy;
        public delegate* unmanaged[Cdecl]<byte*, int, Vector3*, Quaternion*, uint, uint*, int> instantiate;
        public delegate* unmanaged[Cdecl]<byte*, int, int> load_scene;
        public delegate* unmanaged[Cdecl]<uint, byte*, int, int> has_component;
        public delegate* unmanaged[Cdecl]<uint, byte*, int, int> add_component;
        public delegate* unmanaged[Cdecl]<uint, byte*, int, int> remove_component;
        public delegate* unmanaged[Cdecl]<uint, byte*, int, byte*, int, Value*, int> get_component;
        public delegate* unmanaged[Cdecl]<uint, byte*, int, byte*, int, Value*, int> set_component;
        public delegate* unmanaged[Cdecl]<byte*, int, int, int> input_action;
        public delegate* unmanaged[Cdecl]<byte*, int, Vector2*, int> input_direction;
        public delegate* unmanaged[Cdecl]<int, int, int> input_key;
        public delegate* unmanaged[Cdecl]<int, int, int> input_button;
        public delegate* unmanaged[Cdecl]<Mouse*, int> input_mouse;
        public delegate* unmanaged[Cdecl]<int, int> capture_mouse;
        public delegate* unmanaged[Cdecl]<Vector3*, Vector3*, float, uint, Hit*, int> raycast;
        public delegate* unmanaged[Cdecl]<Vector3*, float, uint*, int, int*, int> overlap;
        public delegate* unmanaged[Cdecl]<uint, int, Vector3*, int> get_body;
        public delegate* unmanaged[Cdecl]<uint, int, Vector3*, int> set_body;
        public delegate* unmanaged[Cdecl]<uint, Vector3*, Vector3*, int> push;
        public delegate* unmanaged[Cdecl]<byte*, int, Vector3*, float, float, int> play_sound;
        public delegate* unmanaged[Cdecl]<float*, int> sound_volume;
        public delegate* unmanaged[Cdecl]<uint, byte*, int, float, int, int> anim_set;
        public delegate* unmanaged[Cdecl]<uint, byte*, int, float*, int> anim_get;
        public delegate* unmanaged[Cdecl]<uint, byte*, int, float, int> anim_play;
        public delegate* unmanaged[Cdecl]<uint, byte*, int, Value*, int> anim_state;
        public delegate* unmanaged[Cdecl]<uint, int> wake;
        public delegate* unmanaged[Cdecl]<uint, byte*, int, int> add_script;
        public delegate* unmanaged[Cdecl]<uint, int, int> remove_script;
        public delegate* unmanaged[Cdecl]<uint, byte*, int, Value*, int, int> send;
        public delegate* unmanaged[Cdecl]<byte*, int, int> listen;
        public delegate* unmanaged[Cdecl]<byte*, int, Pair*, int, int> publish;
    }
}
