// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.Collections;

namespace Genesis
{
    /// <summary>
    /// Position, rotation and scale of an object. As in Unity, position and rotation are of the world and the
    /// local ones are relative to the parent. The engine is right-handed: forward is -Z.
    /// </summary>
    public sealed unsafe class Transform : Component, IEnumerable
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

        /// <summary>Position relative to the parent. It is the one that the inspector and Lua show.</summary>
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

        /// <summary>The object above, or null. Writing it keeps the place in the world.</summary>
        public Transform parent
        {
            get { Guard.Check(); uint found; Guard.Result(Host.native.get_parent(entity, &found)); return GameObject.Of(found)?.transform; }
            set => SetParent(value);
        }

        /// <summary>The one at the top.</summary>
        public Transform root
        {
            get
            {
                Transform each = this;
                while (each.parent is Transform above) each = above;
                return each;
            }
        }

        /// <summary>Hangs it from another, or from nothing with null.</summary>
        public void SetParent(Transform newParent, bool worldPositionStays = true)
        {
            Guard.Check();
            Guard.Result(Host.native.set_parent(entity, newParent is null ? uint.MaxValue : newParent.entity, worldPositionStays ? 1 : 0));
        }

        /// <summary>How many objects hang from it.</summary>
        public int childCount { get { Guard.Check(); int count; Guard.Result(Host.native.get_children(entity, null, 0, &count)); return count; } }

        /// <summary>One of the objects that hang from it.</summary>
        public Transform GetChild(int index)
        {
            Guard.Check();
            int count = childCount;
            if (index < 0 || index >= count) throw new ArgumentOutOfRangeException(nameof(index), $"It has {count} children.");

            Span<uint> found = count <= 128 ? stackalloc uint[count] : new uint[count];
            fixed (uint* into = found) Guard.Result(Host.native.get_children(entity, into, found.Length, &count));
            return GameObject.Of(found[index]).transform;
        }

        /// <summary>The child with that name, or null. "arm/hand" goes down.</summary>
        public Transform Find(string path)
        {
            Transform each = this;

            foreach (string part in path.Split('/'))
            {
                Transform next = null;
                foreach (Transform child in each) if (child.name == part) { next = child; break; }
                if (next is null) return null;
                each = next;
            }

            return each;
        }

        /// <summary>foreach (Transform child in transform)</summary>
        public IEnumerator GetEnumerator()
        {
            var children = new Transform[childCount];
            for (int i = 0; i < children.Length; ++i) children[i] = GetChild(i);
            return children.GetEnumerator();
        }

        /// <summary>Position and rotation of the world at once.</summary>
        public void SetPositionAndRotation(Vector3 position, Quaternion rotation)
        {
            this.position = position;
            this.rotation = rotation;
        }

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

        /// <summary>Turns it around an axis, in degrees.</summary>
        public void Rotate(Vector3 axis, float angle, Space relativeTo = Space.Self)
        {
            Quaternion turn = Quaternion.AngleAxis(angle, axis);
            if (relativeTo == Space.Self) localRotation = (localRotation * turn).normalized;
            else rotation = (turn * rotation).normalized;
        }

        /// <summary>Turns it so that its forward (-Z) goes to a point of the world.</summary>
        public void LookAt(Vector3 worldPosition) => LookAt(worldPosition, Vector3.up);

        /// <summary>The same with another top.</summary>
        public void LookAt(Vector3 worldPosition, Vector3 worldUp)
        {
            Vector3 way = worldPosition - position;
            if (way.sqrMagnitude > 1e-10f) rotation = Quaternion.LookRotation(way, worldUp);
        }

        /// <summary>Turns it towards another object.</summary>
        public void LookAt(Transform target) => LookAt(target.position);

        /// <summary>A point of the object, in the world.</summary>
        public Vector3 TransformPoint(Vector3 point)
        {
            for (Transform each = this; each is not null; each = each.parent)
                point = each.localPosition + each.localRotation * Vector3.Scale(each.localScale, point);

            return point;
        }

        /// <summary>A point of the world, as seen from the object.</summary>
        public Vector3 InverseTransformPoint(Vector3 point)
        {
            if (parent is Transform above) point = above.InverseTransformPoint(point);

            Vector3 local = Quaternion.Inverse(localRotation) * (point - localPosition);
            Vector3 scale = localScale;
            return new Vector3(local.x / scale.x, local.y / scale.y, local.z / scale.z);
        }

        /// <summary>A direction of the object, in the world. The scale does not change it.</summary>
        public Vector3 TransformDirection(Vector3 direction) => rotation * direction;

        /// <summary>A direction of the world, as seen from the object.</summary>
        public Vector3 InverseTransformDirection(Vector3 direction) => Quaternion.Inverse(rotation) * direction;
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
