// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Text;

namespace Genesis
{
    [StructLayout(LayoutKind.Sequential)]
    internal unsafe struct Pair
    {
        public byte* name;
        public int name_size, unused;
        public Value value;
    }

    /// <summary>An event that has arrived.</summary>
    public sealed class Event
    {
        private readonly Dictionary<string, object> values;

        internal Event(string name, Dictionary<string, object> values)
        {
            this.name = name;
            this.values = values;
        }

        /// <summary>The name it was published with.</summary>
        public string name { get; }

        /// <summary>A value, or null. Whole numbers are long, the others double.</summary>
        public object this[string key] => values.TryGetValue(key, out object value) ? value : null;

        /// <summary>A value as a type: e.Get&lt;int&gt;("points"). The default of the type if it is not there.</summary>
        public T Get<T>(string key)
        {
            object value = this[key];
            if (value is T same) return same;
            if (value is IConvertible) return (T)Convert.ChangeType(value, typeof(T), CultureInfo.InvariantCulture);
            return default;
        }
    }

    /// <summary>The events of the engine, the game, Lua and C#: one bus for all. They arrive after the scripts of the frame.</summary>
    public static unsafe class Events
    {
        private struct Listener
        {
            public string name;
            public Action<Event> handler;
            public Behaviour owner;                                 // null: until the game stops
        }

        private static readonly List<Listener> listeners = new();

        /// <summary>Hears an event while the script that asks for it exists.</summary>
        public static void On(string name, Action<Event> handler)
        {
            Guard.Check();
            if (handler == null) throw new ArgumentNullException(nameof(handler));

            byte[] bytes = Utf8.Of(name);
            fixed (byte* start = bytes) Guard.Result(Host.native.listen(start, bytes.Length));

            listeners.Add(new Listener { name = name, handler = handler, owner = handler.Target as Behaviour ?? Host.current });
        }

        /// <summary>Sends an event: Events.Publish("picked_up", ("points", 5), ("by", gameObject)).</summary>
        public static void Publish(string name, params (string key, object value)[] values)
        {
            Guard.Check();
            byte[] bytes = Utf8.Of(name);
            var pairs = new Pair[values?.Length ?? 0];
            var held = new List<GCHandle>();

            try
            {
                for (int i = 0; i < pairs.Length; ++i)
                {
                    var key = GCHandle.Alloc(Encoding.UTF8.GetBytes(values[i].key), GCHandleType.Pinned);
                    held.Add(key);
                    pairs[i].name = (byte*)key.AddrOfPinnedObject();
                    pairs[i].name_size = ((byte[])key.Target).Length;
                    pairs[i].value = Value.From(values[i].value, held);
                }

                fixed (byte* start = bytes)
                fixed (Pair* first = pairs)
                {
                    Guard.Result(Host.native.publish(start, bytes.Length, first, pairs.Length));
                }
            }
            finally
            {
                foreach (GCHandle handle in held) handle.Free();
            }
        }

        internal static void Heard(string name, Pair* pairs, int count)
        {
            var values = new Dictionary<string, object>();
            for (int i = 0; i < count; ++i) values[Encoding.UTF8.GetString(pairs[i].name, pairs[i].name_size)] = pairs[i].value.Boxed();

            var heard = new Event(name, values);

            // A copy: a handler can start listening.
            foreach (Listener each in listeners.ToArray())
            {
                if (each.name != name) continue;

                Host.current = each.owner;
                try { each.handler(heard); }
                catch (Exception exception) { Host.Say(exception); }
                finally { Host.current = null; }
            }
        }

        internal static void Forget(Behaviour owner) => listeners.RemoveAll(each => ReferenceEquals(each.owner, owner));

        internal static void Clear() => listeners.Clear();
    }

    /// <summary>The scenes of the game.</summary>
    public static unsafe class SceneManager
    {
        /// <summary>Loads "levels/two.json" before the scripts of the next frame.</summary>
        public static void LoadScene(string path)
        {
            Guard.Check();
            byte[] bytes = Utf8.Of(path);
            fixed (byte* start = bytes) Guard.Result(Host.native.load_scene(start, bytes.Length));
        }
    }
}
