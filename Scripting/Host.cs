// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Runtime.Loader;
using System.Text;
using System.Text.Json;
using System.Threading;

namespace Genesis
{
    // What C++ calls. Nothing may get out of these methods: an exception that crosses ends the program.
    internal static unsafe class Host
    {
        internal static Native native;

        private sealed class Scripts : AssemblyLoadContext
        {
            public Scripts() : base("scripts", isCollectible: true) { }

            // A second copy of this library would make two different Behaviour.
            protected override Assembly Load(AssemblyName name) => name.Name == "Genesis.Scripting" ? typeof(Host).Assembly : null;
        }

        private sealed class Loaded
        {
            public Scripts context;
            public string root;                                     // of the assets, to say where an error is
            public Dictionary<string, Class_Info> classes = new();
        }

        private sealed class Instance
        {
            public Behaviour behaviour;
            public Class_Info info;
            public string root;
            public readonly Delegate[] calls = new Delegate[Class_Info.Methods.Length];
        }

        private static readonly Dictionary<int, Loaded> assemblies = new();
        private static readonly Dictionary<int, Instance> instances = new();
        private static int next_assembly, next_instance;

        internal static readonly Dictionary<uint, List<Behaviour>> scripts = new();     // the ones of each object
        internal static Behaviour current;                                              // the one that is running
        private static Main_Context context = new();
        private static readonly List<(EngineObject what, float left)> delayed = new();
        private static string last_root;

        // Texts that go back to C++ are valid until the next call.
        private static byte[] answer = GC.AllocateArray<byte>(256, pinned: true);

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        public static int Init(void* table, int size)
        {
            try
            {
                if (size != sizeof(Native) || sizeof(Value) != 32) return 0;

                native = *(Native*)table;
                Guard.main = Environment.CurrentManagedThreadId;
                CultureInfo.DefaultThreadCurrentCulture = CultureInfo.CurrentCulture = CultureInfo.InvariantCulture;
                Console.SetOut(new Debug.Writer());
                System.Threading.Tasks.TaskScheduler.UnobservedTaskException += (_, raised) => raised.SetObserved();
                return 1;
            }
            catch { return 0; }
        }

        // The id of the loaded assembly and, in `description`, its classes and their fields as JSON.
        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        public static int Load(byte* dll, int dll_size, byte* pdb, int pdb_size, byte* root, int root_size, Value* description)
        {
            try
            {
                var loaded = new Loaded { context = new Scripts(), root = Encoding.UTF8.GetString(root, root_size) };
                last_root = loaded.root;

                // From bytes: the file is not locked.
                var assembly = loaded.context.LoadFromStream(new MemoryStream(new ReadOnlySpan<byte>(dll, dll_size).ToArray()),
                                                             new MemoryStream(new ReadOnlySpan<byte>(pdb, pdb_size).ToArray()));

                var json = new MemoryStream();

                using (var writer = new Utf8JsonWriter(json))
                {
                    writer.WriteStartArray();

                    foreach (Type type in assembly.GetTypes())
                    {
                        if (!type.IsSubclassOf(typeof(Behaviour))) continue;
                        Describe(loaded, type, writer);
                    }

                    writer.WriteEndArray();
                }

                Answer(description, json.ToArray());

                assemblies[++next_assembly] = loaded;
                return next_assembly;
            }
            catch (Exception exception) { Report(exception, null); return -1; }
        }

        private static void Describe(Loaded loaded, Type type, Utf8JsonWriter writer)
        {
            writer.WriteStartObject();
            writer.WriteString("name", type.Name);

            try
            {
                if (type.IsAbstract || type.ContainsGenericParameters) throw new InvalidOperationException($"{type.Name} cannot be put on an object.");

                var info = new Class_Info(type);
                var first = Activator.CreateInstance(type);             // its first values are the ones of the class

                writer.WriteStartArray("fields");

                foreach (var (field, kind) in info.fields)
                {
                    writer.WriteStartObject();
                    writer.WriteString("name", field.Name);
                    writer.WriteNumber("kind", (int)kind);
                    if (field.FieldType == typeof(Transform)) writer.WriteBoolean("transform", true);

                    object value = field.GetValue(first);

                    switch (kind)
                    {
                        case Kind.Toggle: writer.WriteBoolean("first", (bool)value); break;
                        case Kind.Number:
                        case Kind.Whole:
                            double number = Convert.ToDouble(value);
                            writer.WriteNumber("first", double.IsFinite(number) ? number : 0);
                            break;
                        case Kind.Text: writer.WriteString("first", (string)value ?? ""); break;
                        case Kind.Vec2: { var v = (Vector2)value; Numbers(writer, v.x, v.y); break; }
                        case Kind.Vec3: { var v = (Vector3)value; Numbers(writer, v.x, v.y, v.z); break; }
                        case Kind.Color: { var v = (Color)value; Numbers(writer, v.r, v.g, v.b); break; }
                        case Kind.Rotation:
                            var q = (Quaternion)value;
                            if (q.x == 0f && q.y == 0f && q.z == 0f && q.w == 0f) q = Quaternion.identity;      // not written
                            Numbers(writer, q.x, q.y, q.z, q.w);
                            break;
                    }

                    writer.WriteEndObject();
                }

                writer.WriteEndArray();
                loaded.classes[type.FullName] = info;
                writer.WriteString("key", type.FullName);
            }
            catch (Exception exception)
            {
                writer.WriteString("problem", (exception is TargetInvocationException { InnerException: not null } wrapped ? wrapped.InnerException : exception).Message);
            }

            writer.WriteEndObject();
        }

        private static void Numbers(Utf8JsonWriter writer, params float[] numbers)
        {
            writer.WriteStartArray("first");
            foreach (float number in numbers) writer.WriteNumberValue(float.IsFinite(number) ? number : 0f);
            writer.WriteEndArray();
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        public static void Unload(int assembly)
        {
            try
            {
                if (!assemblies.Remove(assembly, out Loaded loaded)) return;
                loaded.context.Unload();
                GC.Collect();
            }
            catch (Exception exception) { Report(exception, null); }
        }

        // The handle of a new object of the class `key`, or -1. `methods` gets a bit for each method it has.
        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        public static int Create(int assembly, byte* key, int key_size, uint entity, int* methods)
        {
            string root = null;

            try
            {
                Loaded loaded = assemblies[assembly];
                root = loaded.root;

                var instance = new Instance { info = loaded.classes[Encoding.UTF8.GetString(key, key_size)], root = root };
                instance.behaviour = (Behaviour)Activator.CreateInstance(instance.info.type);
                instance.behaviour.entity = entity;

                *methods = 0;

                for (int i = 0; i < Class_Info.Methods.Length; ++i)
                {
                    if (instance.info.methods[i] is not MethodInfo method) continue;
                    instance.calls[i] = Bind(method, instance.behaviour);
                    *methods |= 1 << i;
                }

                instances[++next_instance] = instance;
                instance.behaviour.handle = next_instance;

                if (!scripts.TryGetValue(entity, out List<Behaviour> list)) scripts[entity] = list = new List<Behaviour>();
                list.Add(instance.behaviour);
                return next_instance;
            }
            catch (Exception exception) { Report(exception, root); return -1; }
        }

        // The delegate that the method needs: nothing is looked for in each frame.
        private static Delegate Bind(MethodInfo method, Behaviour behaviour)
        {
            ParameterInfo[] takes = method.GetParameters();
            Type takes_type = takes.Length == 0 ? null : takes[0].ParameterType;

            if (method.ReturnType == typeof(void))
            {
                return method.CreateDelegate(takes_type == null ? typeof(Action) : typeof(Action<>).MakeGenericType(takes_type), behaviour);
            }

            Delegate routine = method.CreateDelegate(takes_type == null ? typeof(Func<IEnumerator>)
                                                                        : typeof(Func<,>).MakeGenericType(takes_type, typeof(IEnumerator)), behaviour);

            // A coroutine that starts when it happens.
            if (takes_type == null) return (Action)(() => behaviour.StartCoroutine(((Func<IEnumerator>)routine)()));
            if (takes_type == typeof(GameObject)) return (Action<GameObject>)(a => behaviour.StartCoroutine(((Func<GameObject, IEnumerator>)routine)(a)));
            if (takes_type == typeof(Collision)) return (Action<Collision>)(a => behaviour.StartCoroutine(((Func<Collision, IEnumerator>)routine)(a)));
            if (takes_type == typeof(float)) return (Action<float>)(a => behaviour.StartCoroutine(((Func<float, IEnumerator>)routine)(a)));
            return (Action<string>)(a => behaviour.StartCoroutine(((Func<string, IEnumerator>)routine)(a)));
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        public static void Release(int handle)
        {
            try
            {
                if (!instances.Remove(handle, out Instance instance)) return;

                Behaviour behaviour = instance.behaviour;

                if (scripts.TryGetValue(behaviour.entity, out List<Behaviour> list))
                {
                    list.Remove(behaviour);
                    if (list.Count == 0) scripts.Remove(behaviour.entity);
                }

                behaviour.handle = 0;
                behaviour.coroutines.Clear();
                behaviour.invocations.Clear();
                Events.Forget(behaviour);
                behaviour.Kill();                                   // what still has it sees it as destroyed
            }
            catch (Exception exception) { Report(exception, null); }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        public static int Call(int handle, int method, Value* arguments, int count)
        {
            Instance instance = null;

            try
            {
                if (!instances.TryGetValue(handle, out instance)) return 0;

                Behaviour behaviour = instance.behaviour;
                bool fixed_step = method == 7;

                current = behaviour;
                Time.in_fixed_step = fixed_step;

                switch (instance.calls[method])
                {
                    case Action call: call(); break;
                    case Action<GameObject> call: call(GameObject.Of(arguments[0].entity)); break;
                    case Action<Collision> call:
                        call(new Collision(GameObject.Of(arguments[0].entity), new Vector3(arguments[1].x, arguments[1].y, arguments[1].z), (float)arguments[2].number));
                        break;
                    case Action<float> call: call((float)arguments[0].number); break;
                    case Action<string> call: call(arguments[0].Text()); break;
                }

                // After Update and FixedUpdate: coroutines and what Invoke left.
                if (method == 3 || fixed_step) Schedule.Run(behaviour, fixed_step);

                return 0;
            }
            catch (Exception exception) { Report(exception, instance?.root); return 3; }
            finally { current = null; Time.in_fixed_step = false; }
        }

        // SendMessage, from C# or Lua.
        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        public static int Send(int handle, byte* name, int name_size, Value* arguments, int count)
        {
            Instance instance = null;

            try
            {
                if (!instances.TryGetValue(handle, out instance)) return 0;

                MethodInfo method = instance.info.Find(Encoding.UTF8.GetString(name, name_size), count);
                if (method == null) return 0;

                ParameterInfo[] takes = method.GetParameters();
                var given = new object[takes.Length];

                for (int i = 0; i < takes.Length; ++i)
                {
                    object value = arguments[i].Boxed();
                    Type wanted = takes[i].ParameterType;

                    given[i] = value == null || wanted.IsInstanceOfType(value) ? value
                             : wanted == typeof(Transform) && value is GameObject o ? o.transform
                             : wanted.IsEnum && value is string text ? Enum.Parse(wanted, text)
                             : Convert.ChangeType(value, wanted, CultureInfo.InvariantCulture);
                }

                current = instance.behaviour;

                if (method.Invoke(instance.behaviour, BindingFlags.DoNotWrapExceptions, null, given, null) is IEnumerator routine)
                    instance.behaviour.StartCoroutine(routine);

                return 0;
            }
            catch (Exception exception) { Report(exception, instance?.root); return 3; }
            finally { current = null; }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        public static void Heard(byte* name, int name_size, Pair* values, int count)
        {
            try { Events.Heard(Encoding.UTF8.GetString(name, name_size), values, count); }
            catch (Exception exception) { Say(exception); }
        }

        // The game has stopped, or the scripts are about to be others.
        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        public static void Reset()
        {
            try
            {
                Events.Clear();
                delayed.Clear();
                GameObject.objects.Clear();

                foreach (Instance instance in instances.Values)
                {
                    instance.behaviour.coroutines.Clear();
                    instance.behaviour.invocations.Clear();
                }

                context = new Main_Context();                       // what waits after an await never comes back
                System.Threading.SynchronizationContext.SetSynchronizationContext(context);
                Time.in_fixed_step = false;
            }
            catch (Exception exception) { Say(exception); }
        }

        internal static void Later(EngineObject what, float delay) => delayed.Add((what, delay));

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        public static void Tick(float delta_time, float time, int frame)
        {
            try
            {
                Time.deltaTime = delta_time;
                Time.time = time;
                Time.frameCount = frame;

                System.Threading.SynchronizationContext.SetSynchronizationContext(context);
                context.Pump(Say);

                for (int i = delayed.Count - 1; i >= 0; --i)
                {
                    var (what, left) = delayed[i];
                    left -= delta_time;

                    if (left > 1e-5f) { delayed[i] = (what, left); continue; }

                    delayed.RemoveAt(i);
                    EngineObject.Destroy(what);
                }
            }
            catch (Exception exception) { Say(exception); }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        public static int Get_Field(int handle, byte* name, int name_size, Value* value)
        {
            try
            {
                if (!Find(handle, name, name_size, out Instance instance, out FieldInfo field, out Kind kind)) return 1;

                object held = field.GetValue(instance.behaviour);
                *value = default;
                value->kind = (int)kind;

                switch (kind)
                {
                    case Kind.Toggle: value->whole = (bool)held ? 1 : 0; break;
                    case Kind.Number: value->number = Convert.ToDouble(held); break;
                    case Kind.Whole: value->whole = Convert.ToInt64(held); break;
                    case Kind.Text: Answer(value, Encoding.UTF8.GetBytes((string)held ?? "")); break;
                    case Kind.Vec2: { var v = (Vector2)held; value->x = v.x; value->y = v.y; break; }
                    case Kind.Vec3: { var v = (Vector3)held; value->x = v.x; value->y = v.y; value->z = v.z; break; }
                    case Kind.Color: { var v = (Color)held; value->x = v.r; value->y = v.g; value->z = v.b; break; }
                    case Kind.Rotation: { var v = (Quaternion)held; value->x = v.x; value->y = v.y; value->z = v.z; value->w = v.w; break; }
                    case Kind.Object: value->entity = held is EngineObject other ? other.entity : uint.MaxValue; break;
                }

                return 0;
            }
            catch (Exception exception) { Report(exception, null); return 3; }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        public static int Set_Field(int handle, byte* name, int name_size, Value* value)
        {
            try
            {
                if (!Find(handle, name, name_size, out Instance instance, out FieldInfo field, out Kind kind)) return 1;

                object held = kind switch
                {
                    Kind.Toggle => value->whole != 0,
                    Kind.Number => Convert.ChangeType(value->number, field.FieldType),
                    Kind.Whole => Convert.ChangeType(value->whole, field.FieldType),
                    Kind.Text => Encoding.UTF8.GetString(value->data, value->count),
                    Kind.Vec2 => new Vector2(value->x, value->y),
                    Kind.Vec3 => new Vector3(value->x, value->y, value->z),
                    Kind.Color => new Color(value->x, value->y, value->z, ((Color)field.GetValue(instance.behaviour)).a),
                    Kind.Rotation => new Quaternion(value->x, value->y, value->z, value->w),
                    Kind.Object => value->entity == uint.MaxValue ? null
                                 : field.FieldType == typeof(Transform) ? GameObject.Of(value->entity).transform : GameObject.Of(value->entity),
                    _ => null
                };

                field.SetValue(instance.behaviour, held);
                return 0;
            }
            catch (Exception exception) { Report(exception, null); return 3; }
        }

        private static bool Find(int handle, byte* name, int name_size, out Instance instance, out FieldInfo field, out Kind kind)
        {
            field = null;
            kind = default;
            if (!instances.TryGetValue(handle, out instance)) return false;

            string wanted = Encoding.UTF8.GetString(name, name_size);

            foreach (var each in instance.info.fields)
            {
                if (each.field.Name != wanted) continue;
                (field, kind) = each;
                return true;
            }

            return false;
        }

        private static void Answer(Value* value, byte[] bytes)
        {
            if (bytes.Length > answer.Length) answer = GC.AllocateArray<byte>(bytes.Length * 2, pinned: true);
            bytes.CopyTo(answer, 0);
            value->data = (byte*)Unsafe.AsPointer(ref MemoryMarshal.GetArrayDataReference(answer));
            value->count = bytes.Length;
        }

        // "scripts/Door.cs:12: NullReferenceException: ..." and, under it, the whole trace.
        private static string Describe(Exception exception, string root)
        {
            if (exception is TargetInvocationException { InnerException: not null }) exception = exception.InnerException;

            string place = "";

            if (root != null)
            {
                foreach (StackFrame frame in new StackTrace(exception, true).GetFrames())
                {
                    string file = frame.GetFileName()?.Replace('\\', '/');
                    if (file == null || !file.StartsWith(root, StringComparison.OrdinalIgnoreCase)) continue;
                    place = $"{file.Substring(root.Length)}:{frame.GetFileLineNumber()}: ";
                    break;
                }
            }

            return $"{place}{exception.GetType().Name}: {exception.Message.ReplaceLineEndings(" ")}\n{exception.StackTrace}";
        }

        // Kept for C++, which says it and stops the script.
        private static void Report(Exception exception, string root)
        {
            try { Guard.Send(native.set_error, Describe(exception, root)); }
            catch { }                                           // nowhere left to say it
        }

        // Of an event, an await or a thread: nothing stops, it is said.
        internal static void Say(Exception exception)
        {
            try { Debug.Write(2, "Script: " + Describe(exception, last_root)); }
            catch { }
        }
    }
}
