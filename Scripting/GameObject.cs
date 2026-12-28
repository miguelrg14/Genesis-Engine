// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System.Text;

namespace Genesis
{
    /// <summary>What belongs to an object of the scene. Once it is destroyed it is equal to null.</summary>
    public abstract unsafe class EngineObject
    {
        internal uint entity = uint.MaxValue;

        /// <summary>False once the object has been destroyed.</summary>
        public bool isAlive { get { Guard.Check(); return Host.native.is_alive(entity) == 0; } }

        /// <summary>The name of the object.</summary>
        public string name
        {
            get
            {
                Guard.Check();
                Value value = default;
                Guard.Result(Host.native.get_name(entity, &value));
                return Encoding.UTF8.GetString(value.data, value.count);
            }
            set
            {
                Guard.Check();
                byte[] bytes = Encoding.UTF8.GetBytes(value ?? "");
                fixed (byte* start = bytes) Guard.Result(Host.native.set_name(entity, start, bytes.Length));
            }
        }

        /// <summary>The same object. A destroyed one is equal to null.</summary>
        public static bool operator ==(EngineObject left, EngineObject right)
        {
            if (left is null) return right is null || !right.isAlive;
            if (right is null) return !left.isAlive;
            return left.entity == right.entity && left.GetType() == right.GetType();
        }

        /// <summary>Another object, or one that exists against null.</summary>
        public static bool operator !=(EngineObject left, EngineObject right) => !(left == right);

        /// <summary>True if it exists: if (target) ...</summary>
        public static implicit operator bool(EngineObject value) => value != null;

        /// <inheritdoc/>
        public override bool Equals(object other) => other is EngineObject value && this == value;

        /// <inheritdoc/>
        public override int GetHashCode() => (int)entity;
    }

    /// <summary>A part of an object of the scene.</summary>
    public abstract class Component : EngineObject
    {
        private GameObject owner;
        private Transform place;

        /// <summary>The object it is on.</summary>
        public GameObject gameObject => owner is null ? owner = new GameObject(entity) : owner;

        /// <summary>Where the object is.</summary>
        public Transform transform => place is null ? place = new Transform(entity) : place;
    }

    /// <summary>An object of the scene.</summary>
    public sealed unsafe class GameObject : EngineObject
    {
        private Transform place;

        internal GameObject(uint id) { entity = id; }

        /// <summary>Where the object is.</summary>
        public Transform transform => place is null ? place = new Transform(entity) : place;

        /// <summary>The first object with that name, or null.</summary>
        public static GameObject Find(string name)
        {
            Guard.Check();
            byte[] bytes = Encoding.UTF8.GetBytes(name ?? "");
            uint found;
            fixed (byte* start = bytes)
            {
                if (Host.native.find(start, bytes.Length, &found) != 0) return null;
            }
            return new GameObject(found);
        }
    }
}
