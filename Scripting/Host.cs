// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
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
            public readonly Action[] calls = new Action[Class_Info.Methods.Length];
        }

        private static readonly Dictionary<int, Loaded> assemblies = new();
        private static readonly Dictionary<int, Instance> instances = new();
        private static int next_assembly, next_instance;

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
                    instance.calls[i] = (Action)method.CreateDelegate(typeof(Action), instance.behaviour);
                    *methods |= 1 << i;
                }

                instances[++next_instance] = instance;
                return next_instance;
            }
            catch (Exception exception) { Report(exception, root); return -1; }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        public static void Release(int handle)
        {
            try { instances.Remove(handle); }
            catch (Exception exception) { Report(exception, null); }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        public static int Call(int handle, int method)
        {
            Instance instance = null;

            try
            {
                if (!instances.TryGetValue(handle, out instance)) return 0;
                instance.calls[method]?.Invoke();
                return 0;
            }
            catch (Exception exception) { Report(exception, instance?.root); return 3; }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        public static void Tick(float delta_time, float time, int frame)
        {
            Time.deltaTime = delta_time;
            Time.time = time;
            Time.frameCount = frame;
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
                                 : field.FieldType == typeof(Transform) ? new Transform(value->entity) : new GameObject(value->entity),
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
        private static void Report(Exception exception, string root)
        {
            try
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

                Guard.Send(native.set_error, $"{place}{exception.GetType().Name}: {exception.Message.ReplaceLineEndings(" ")}\n{exception.StackTrace}");
            }
            catch { }                                           // nowhere left to say it
        }
    }
}
