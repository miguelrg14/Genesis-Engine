// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.Collections.Generic;

namespace Genesis
{
    /// <summary>What belongs to an object of the scene. Once it is destroyed it is equal to null.</summary>
    public abstract unsafe class EngineObject
    {
        internal uint entity = uint.MaxValue;
        internal bool dead;                                         // once seen dead it stays so: handles are used again

        /// <summary>False once the object has been destroyed.</summary>
        public bool isAlive
        {
            get
            {
                Guard.Check();
                if (!dead && Host.native.is_alive(entity) != 0) dead = true;
                return !dead;
            }
        }

        internal void Kill() => dead = true;

        /// <summary>The name of the object.</summary>
        public string name
        {
            get
            {
                Guard.Check(this);
                Value value = default;
                Guard.Result(Host.native.get_name(entity, &value));
                return value.Text();
            }
            set
            {
                Guard.Check(this);
                byte[] bytes = Utf8.Of(value);
                fixed (byte* start = bytes) Guard.Result(Host.native.set_name(entity, start, bytes.Length));
            }
        }

        internal virtual bool is_same(EngineObject other) => entity == other.entity && GetType() == other.GetType();

        /// <summary>The same object. A destroyed one is equal to null.</summary>
        public static bool operator ==(EngineObject left, EngineObject right)
        {
            if (left is null) return right is null || !right.isAlive;
            if (right is null) return !left.isAlive;
            return left.is_same(right);
        }

        /// <summary>Another object, or one that exists against null.</summary>
        public static bool operator !=(EngineObject left, EngineObject right) => !(left == right);

        /// <summary>True if it exists: if (target) ...</summary>
        public static implicit operator bool(EngineObject value) => value != null;

        /// <inheritdoc/>
        public override bool Equals(object other) => other is EngineObject value && this == value;

        /// <inheritdoc/>
        public override int GetHashCode() => (int)entity;

        /// <summary>
        /// Removes an object (with what hangs from it), a script or a component when the scripts of the frame
        /// have run, or in `delay` seconds.
        /// </summary>
        public static void Destroy(EngineObject obj, float delay = 0f)
        {
            Guard.Check();
            if (obj is null || !obj.isAlive) return;

            if (delay > 0f) { Host.Later(obj, delay); return; }

            switch (obj)
            {
                case GameObject gameObject: Host.native.destroy(gameObject.entity); break;
                case Behaviour script: Guard.Result(Host.native.remove_script(script.entity, script.handle)); break;
                case Transform: throw new InvalidOperationException("A Transform cannot be destroyed: destroy its gameObject.");
                case Component component:
                    byte[] bytes = component.native_name ?? throw new InvalidOperationException("This component cannot be destroyed.");
                    fixed (byte* start = bytes) Guard.Result(Host.native.remove_component(component.entity, start, bytes.Length));
                    break;
            }
        }

        /// <summary>A copy of a prefab, "prefabs/coin.json". It is not saved with the scene.</summary>
        public static GameObject Instantiate(Prefab original) => Make(original, null, null, null);

        /// <summary>A copy of a prefab under a parent.</summary>
        public static GameObject Instantiate(Prefab original, Transform parent) => Make(original, null, null, parent);

        /// <summary>A copy of a prefab at a place of the world.</summary>
        public static GameObject Instantiate(Prefab original, Vector3 position, Quaternion rotation) => Make(original, position, rotation, null);

        /// <summary>A copy of a prefab at a place of the world, under a parent.</summary>
        public static GameObject Instantiate(Prefab original, Vector3 position, Quaternion rotation, Transform parent) => Make(original, position, rotation, parent);

        private static GameObject Make(Prefab prefab, Vector3? position, Quaternion? rotation, Transform parent)
        {
            Guard.Check();
            if (prefab is null) throw new ArgumentNullException(nameof(prefab), "There is no prefab.");

            byte[] bytes = Utf8.Of(prefab.path);
            Vector3 at = position ?? default;
            Quaternion turn = rotation ?? default;
            uint made;

            fixed (byte* start = bytes)
            {
                Guard.Result(Host.native.instantiate(start, bytes.Length, position.HasValue ? &at : null, rotation.HasValue ? &turn : null,
                                                     parent is null ? uint.MaxValue : parent.entity, &made));
            }

            return GameObject.Of(made);
        }
    }

    /// <summary>An object of the scene.</summary>
    public sealed unsafe class GameObject : EngineObject
    {
        // One for each object, so that asking again costs nothing.
        internal static readonly Dictionary<uint, GameObject> objects = new();

        private Transform place;
        private Dictionary<Type, Component> parts;

        private GameObject(uint id) { entity = id; }

        internal static GameObject Of(uint id)
        {
            if (id == uint.MaxValue) return null;
            if (!objects.TryGetValue(id, out GameObject found) || found.dead) objects[id] = found = new GameObject(id);
            return found;
        }

        /// <summary>Where the object is.</summary>
        public Transform transform => place is null ? place = new Transform(entity) : place;

        /// <summary>Itself: collider.gameObject and other.gameObject work as in Unity.</summary>
        public GameObject gameObject => this;

        /// <summary>The first object with that name, or null.</summary>
        public static GameObject Find(string name)
        {
            Guard.Check();
            byte[] bytes = Utf8.Of(name);
            uint found;

            fixed (byte* start = bytes)
            {
                if (Host.native.find(start, bytes.Length, &found) != 0) return null;
            }

            return Of(found);
        }

        /// <summary>All the objects with that name.</summary>
        public static GameObject[] FindAll(string name)
        {
            Guard.Check();
            byte[] bytes = Utf8.Of(name);
            int count;

            fixed (byte* start = bytes)
            {
                Guard.Result(Host.native.find_all(start, bytes.Length, null, 0, &count));
                uint[] found = new uint[count];
                fixed (uint* into = found) Guard.Result(Host.native.find_all(start, bytes.Length, into, found.Length, &count));
                return Array.ConvertAll(found, Of);
            }
        }

        /// <summary>A component or a script of this object, or null.</summary>
        public T GetComponent<T>() where T : class
        {
            Guard.Check(this);

            if (typeof(T) == typeof(Transform)) return (T)(object)transform;

            byte[] native = Native_Name<T>.bytes;

            if (native != null)
            {
                int status;
                fixed (byte* start = native) status = Host.native.has_component(entity, start, native.Length);
                if (status == 2) return null;
                Guard.Result(status);

                parts ??= new Dictionary<Type, Component>();

                if (!parts.TryGetValue(typeof(T), out Component part))
                {
                    part = (Component)Activator.CreateInstance(typeof(T), true);
                    part.entity = entity;
                    parts[typeof(T)] = part;
                }

                return (T)(object)part;
            }

            // A script, or something that a script is. Those not made yet run Awake first.
            Guard.Result(Host.native.wake(entity));

            if (Host.scripts.TryGetValue(entity, out List<Behaviour> list))
            {
                for (int i = 0; i < list.Count; ++i) if (list[i] is T found) return found;
            }

            return null;
        }

        /// <summary>Like GetComponent, and says whether there is one.</summary>
        public bool TryGetComponent<T>(out T component) where T : class => (component = GetComponent<T>()) != null;

        /// <summary>Every script of this object that is of that type, or its component.</summary>
        public T[] GetComponents<T>() where T : class
        {
            if (Native_Name<T>.bytes != null || typeof(T) == typeof(Transform))
            {
                T one = GetComponent<T>();
                return one is null ? Array.Empty<T>() : new[] { one };
            }

            Guard.Check(this);
            Guard.Result(Host.native.wake(entity));

            var found = new List<T>();
            if (Host.scripts.TryGetValue(entity, out List<Behaviour> list)) foreach (Behaviour each in list) if (each is T match) found.Add(match);
            return found.ToArray();
        }

        /// <summary>In this object or the first one under it that has it.</summary>
        public T GetComponentInChildren<T>() where T : class
        {
            T found = GetComponent<T>();
            if (found != null) return found;

            for (int i = 0, count = transform.childCount; i < count; ++i)
            {
                found = transform.GetChild(i).gameObject.GetComponentInChildren<T>();
                if (found != null) return found;
            }

            return null;
        }

        /// <summary>In this object or the closest one above it that has it.</summary>
        public T GetComponentInParent<T>() where T : class
        {
            for (GameObject each = this; each is not null; each = each.transform.parent?.gameObject)
            {
                T found = each.GetComponent<T>();
                if (found != null) return found;
            }

            return null;
        }

        /// <summary>Adds a component of the engine, or a script by its class, and gives it.</summary>
        public T AddComponent<T>() where T : class
        {
            Guard.Check(this);
            byte[] native = Native_Name<T>.bytes;
            byte[] bytes = native ?? Utf8.Of(typeof(T).Name);

            fixed (byte* start = bytes)
            {
                Guard.Result(native != null ? Host.native.add_component(entity, start, bytes.Length) : Host.native.add_script(entity, start, bytes.Length));
            }

            return GetComponent<T>();
        }

        /// <summary>
        /// Calls the method of that name in every script of the object, C# and Lua. With no values or with as
        /// many as it has parameters.
        /// </summary>
        public void SendMessage(string methodName, params object[] values)
        {
            Guard.Check(this);

            byte[] bytes = Utf8.Of(methodName);
            var sent = new Value[values?.Length ?? 0];
            var held = new List<System.Runtime.InteropServices.GCHandle>();

            try
            {
                for (int i = 0; i < sent.Length; ++i) sent[i] = Value.From(values[i], held);

                fixed (byte* start = bytes)
                fixed (Value* first = sent)
                {
                    Guard.Result(Host.native.send(entity, start, bytes.Length, first, sent.Length));
                }
            }
            finally
            {
                foreach (var handle in held) handle.Free();
            }
        }
    }
}
