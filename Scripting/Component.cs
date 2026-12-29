// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.Reflection;

namespace Genesis
{
    /// <summary>The name in the engine of a class of component.</summary>
    [AttributeUsage(AttributeTargets.Class)]
    public sealed class NativeAttribute : Attribute
    {
        internal readonly string name;

        /// <summary>With the name that the scene files use.</summary>
        public NativeAttribute(string name) { this.name = name; }
    }

    // Looked for once for each type. Null for what is not a component of the engine.
    internal static class Native_Name<T>
    {
        internal static readonly byte[] bytes = Native_Name.Of(typeof(T));
    }

    internal static class Native_Name
    {
        internal static byte[] Of(Type type) =>
            type.GetCustomAttribute<NativeAttribute>() is NativeAttribute attribute ? System.Text.Encoding.UTF8.GetBytes(attribute.name) : null;
    }

    /// <summary>A part of an object of the scene.</summary>
    public abstract unsafe class Component : EngineObject
    {
        private GameObject owner;
        private byte[] engine_name;
        private bool asked;

        internal byte[] native_name
        {
            get
            {
                if (!asked) { engine_name = Native_Name.Of(GetType()); asked = true; }
                return engine_name;
            }
        }

        /// <summary>The object it is on.</summary>
        public GameObject gameObject => owner is null ? owner = GameObject.Of(entity) : owner;

        /// <summary>Where the object is.</summary>
        public Transform transform => gameObject.transform;

        /// <summary>A component or a script of the same object, or null.</summary>
        public T GetComponent<T>() where T : class => gameObject.GetComponent<T>();

        /// <summary>Like GetComponent, and says whether there is one.</summary>
        public bool TryGetComponent<T>(out T component) where T : class => gameObject.TryGetComponent(out component);

        /// <summary>Every script of the object that is of that type, or its component.</summary>
        public T[] GetComponents<T>() where T : class => gameObject.GetComponents<T>();

        /// <summary>In this object or the first one under it that has it.</summary>
        public T GetComponentInChildren<T>() where T : class => gameObject.GetComponentInChildren<T>();

        /// <summary>In this object or the closest one above it that has it.</summary>
        public T GetComponentInParent<T>() where T : class => gameObject.GetComponentInParent<T>();

        /// <summary>Calls the method of that name in every script of the object, C# and Lua.</summary>
        public void SendMessage(string methodName, params object[] values) => gameObject.SendMessage(methodName, values);

        private Value Read(ReadOnlySpan<byte> field)
        {
            Guard.Check(this);
            byte[] component = native_name;
            Value value = default;

            fixed (byte* type = component)
            fixed (byte* start = field)
            {
                Guard.Result(Host.native.get_component(entity, type, component.Length, start, field.Length, &value));
            }

            return value;
        }

        private void Write(ReadOnlySpan<byte> field, Value value)
        {
            Guard.Check(this);
            byte[] component = native_name;

            fixed (byte* type = component)
            fixed (byte* start = field)
            {
                Guard.Result(Host.native.set_component(entity, type, component.Length, start, field.Length, &value));
            }
        }

        // For the generated classes, also the ones of the components of a game.
        /// <summary>Reads a toggle of the component.</summary>
        protected bool GetBool(ReadOnlySpan<byte> field) => Read(field).whole != 0;
        /// <summary>Reads a whole number.</summary>
        protected int GetInt(ReadOnlySpan<byte> field) => (int)Read(field).whole;
        /// <summary>Reads a number.</summary>
        protected float GetFloat(ReadOnlySpan<byte> field) => (float)Read(field).number;
        /// <summary>Reads a text or the path of an asset.</summary>
        protected string GetString(ReadOnlySpan<byte> field) => Read(field).Text();
        /// <summary>Reads two numbers.</summary>
        protected Vector2 GetVector2(ReadOnlySpan<byte> field) { Value v = Read(field); return new Vector2(v.x, v.y); }
        /// <summary>Reads three numbers.</summary>
        protected Vector3 GetVector3(ReadOnlySpan<byte> field) { Value v = Read(field); return new Vector3(v.x, v.y, v.z); }
        /// <summary>Reads a colour.</summary>
        protected Color GetColor(ReadOnlySpan<byte> field) { Value v = Read(field); return new Color(v.x, v.y, v.z); }
        /// <summary>Reads a rotation.</summary>
        protected Quaternion GetQuaternion(ReadOnlySpan<byte> field) { Value v = Read(field); return new Quaternion(v.x, v.y, v.z, v.w); }
        /// <summary>Reads an object.</summary>
        protected GameObject GetObject(ReadOnlySpan<byte> field) => GameObject.Of(Read(field).entity);

        /// <summary>Writes a toggle.</summary>
        protected void Set(ReadOnlySpan<byte> field, bool value) => Write(field, new Value { kind = (int)Kind.Toggle, whole = value ? 1 : 0 });
        /// <summary>Writes a whole number.</summary>
        protected void Set(ReadOnlySpan<byte> field, int value) => Write(field, new Value { kind = (int)Kind.Whole, whole = value });
        /// <summary>Writes a number.</summary>
        protected void Set(ReadOnlySpan<byte> field, float value) => Write(field, new Value { kind = (int)Kind.Number, number = value });
        /// <summary>Writes two numbers.</summary>
        protected void Set(ReadOnlySpan<byte> field, Vector2 value) => Write(field, new Value { kind = (int)Kind.Vec2, x = value.x, y = value.y });
        /// <summary>Writes three numbers.</summary>
        protected void Set(ReadOnlySpan<byte> field, Vector3 value) => Write(field, new Value { kind = (int)Kind.Vec3, x = value.x, y = value.y, z = value.z });
        /// <summary>Writes a colour; the alpha is not kept.</summary>
        protected void Set(ReadOnlySpan<byte> field, Color value) => Write(field, new Value { kind = (int)Kind.Color, x = value.r, y = value.g, z = value.b });
        /// <summary>Writes a rotation.</summary>
        protected void Set(ReadOnlySpan<byte> field, Quaternion value) => Write(field, new Value { kind = (int)Kind.Rotation, x = value.x, y = value.y, z = value.z, w = value.w });
        /// <summary>Writes an object, or null.</summary>
        protected void Set(ReadOnlySpan<byte> field, GameObject value) => Write(field, new Value { kind = (int)Kind.Object, entity = value is null ? uint.MaxValue : value.entity });

        /// <summary>Writes a text or the path of an asset.</summary>
        protected void Set(ReadOnlySpan<byte> field, string value)
        {
            byte[] bytes = Utf8.Of(value);
            fixed (byte* text = bytes) Write(field, new Value { kind = (int)Kind.Text, data = text, count = bytes.Length });
        }
    }
}
