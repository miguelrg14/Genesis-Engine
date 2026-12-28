// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

namespace Genesis
{
    /// <summary>
    /// Position, rotation and scale of an object. As in Unity, position and rotation are of the world and the
    /// local ones are relative to the parent. The engine is right-handed: forward is -Z.
    /// </summary>
    public sealed unsafe class Transform : Component
    {
        internal Transform(uint id) { entity = id; }

        /// <summary>Position in the world.</summary>
        public Vector3 position
        {
            get { Guard.Check(); Vector3 value; Quaternion turn; Guard.Result(Host.native.get_world(entity, &value, &turn)); return value; }
            set { Guard.Check(); Guard.Result(Host.native.set_world_position(entity, &value)); }
        }

        /// <summary>Rotation in the world.</summary>
        public Quaternion rotation
        {
            get { Guard.Check(); Vector3 at; Quaternion value; Guard.Result(Host.native.get_world(entity, &at, &value)); return value; }
            set { Guard.Check(); Guard.Result(Host.native.set_world_rotation(entity, &value)); }
        }

        /// <summary>Position relative to the parent.</summary>
        public Vector3 localPosition
        {
            get { Guard.Check(); Vector3 value; Guard.Result(Host.native.get_local_position(entity, &value)); return value; }
            set { Guard.Check(); Guard.Result(Host.native.set_local_position(entity, &value)); }
        }

        /// <summary>Rotation relative to the parent.</summary>
        public Quaternion localRotation
        {
            get { Guard.Check(); Quaternion value; Guard.Result(Host.native.get_local_rotation(entity, &value)); return value; }
            set { Guard.Check(); Guard.Result(Host.native.set_local_rotation(entity, &value)); }
        }

        /// <summary>Size relative to the parent.</summary>
        public Vector3 localScale
        {
            get { Guard.Check(); Vector3 value; Guard.Result(Host.native.get_local_scale(entity, &value)); return value; }
            set { Guard.Check(); Guard.Result(Host.native.set_local_scale(entity, &value)); }
        }

        /// <summary>The rotation in the world, in degrees, as the inspector shows it.</summary>
        public Vector3 eulerAngles { get => rotation.eulerAngles; set => rotation = Quaternion.Euler(value); }

        /// <summary>The rotation relative to the parent, in degrees.</summary>
        public Vector3 localEulerAngles { get => localRotation.eulerAngles; set => localRotation = Quaternion.Euler(value); }

        /// <summary>Where it looks, in the world. It is -Z without rotation.</summary>
        public Vector3 forward => rotation * Vector3.forward;

        /// <summary>Its right, in the world.</summary>
        public Vector3 right => rotation * Vector3.right;

        /// <summary>Its top, in the world.</summary>
        public Vector3 up => rotation * Vector3.up;

        /// <summary>Moves it. By default the directions are its own.</summary>
        public void Translate(Vector3 translation, Space relativeTo = Space.Self)
        {
            position += relativeTo == Space.Self ? rotation * translation : translation;
        }

        /// <summary>Moves it along its own axes.</summary>
        public void Translate(float x, float y, float z) => Translate(new Vector3(x, y, z));

        /// <summary>Turns it, in degrees. By default around its own axes.</summary>
        public void Rotate(Vector3 eulers, Space relativeTo = Space.Self)
        {
            Quaternion turn = Quaternion.Euler(eulers);
            if (relativeTo == Space.Self) localRotation = (localRotation * turn).normalized;
            else rotation = (turn * rotation).normalized;
        }

        /// <summary>Turns it around its own axes, in degrees.</summary>
        public void Rotate(float x, float y, float z) => Rotate(new Vector3(x, y, z));
    }

    /// <summary>The axes that a movement or a turn uses.</summary>
    public enum Space
    {
        /// <summary>The ones of the world.</summary>
        World,
        /// <summary>The ones of the object.</summary>
        Self
    }
}
