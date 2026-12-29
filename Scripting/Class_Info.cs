// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.Collections;
using System.Collections.Generic;
using System.Reflection;

namespace Genesis
{
    // A class of the scripts: its methods by name and its fields.
    internal sealed class Class_Info
    {
        // The order of Cs_Method of C++, and what each one can take.
        internal static readonly string[] Methods = { "Awake", "OnEnable", "Start", "Update", "LateUpdate", "OnDisable", "OnDestroy", "FixedUpdate",
                                                      "OnTriggerEnter", "OnTriggerExit", "OnCollisionEnter", "OnClick", "OnChanged", "OnAnimationEvent" };

        private static readonly Type[] Takes = { null, null, null, null, null, null, null, null,
                                                 typeof(GameObject), typeof(GameObject), typeof(Collision), null, typeof(float), typeof(string) };

        private const BindingFlags Declared = BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly;

        internal readonly Type type;
        internal readonly MethodInfo[] methods = new MethodInfo[Methods.Length];
        internal readonly List<(FieldInfo field, Kind kind)> fields = new();

        private readonly Dictionary<string, List<MethodInfo>> named = new();

        // For SendMessage: the one that takes that many values, or else one that takes none.
        internal MethodInfo Find(string name, int count)
        {
            if (!named.TryGetValue(name, out List<MethodInfo> found))
            {
                named[name] = found = new List<MethodInfo>();

                for (Type each = type; each != typeof(Behaviour); each = each.BaseType)
                    foreach (MethodInfo method in each.GetMethods(Declared)) if (method.Name == name && !method.ContainsGenericParameters) found.Add(method);
            }

            return found.Find(method => method.GetParameters().Length == count) ?? found.Find(method => method.GetParameters().Length == 0);
        }

        internal Class_Info(Type given)
        {
            type = given;

            // From Behaviour down: the fields of a base class first, and the method of the derived one wins.
            var chain = new List<Type>();
            for (Type each = type; each != typeof(Behaviour); each = each.BaseType) chain.Insert(0, each);

            foreach (Type each in chain)
            {
                var declared = each.GetFields(Declared);
                Array.Sort(declared, (a, b) => a.MetadataToken.CompareTo(b.MetadataToken));

                foreach (FieldInfo field in declared)
                {
                    bool shown = field.IsPublic ? !field.IsDefined(typeof(NonSerializedAttribute)) : field.IsDefined(typeof(SerializeField));
                    if (shown && !field.IsInitOnly && Kind_Of(field.FieldType) is Kind kind) fields.Add((field, kind));
                }

                for (int i = 0; i < Methods.Length; ++i)
                {
                    MethodInfo found = (Takes[i] == null ? null : each.GetMethod(Methods[i], Declared, new[] { Takes[i] }))
                                       ?? each.GetMethod(Methods[i], Declared, Type.EmptyTypes);

                    if (found == null)
                    {
                        if (Array.Exists(each.GetMethods(Declared), other => other.Name == Methods[i]))
                            Debug.LogWarning($"C#: {each.Name}.{Methods[i]} is not run: it takes {(Takes[i] == null ? "nothing" : "a " + Takes[i].Name)}");

                        continue;
                    }

                    // Start and what happens to the object can be coroutines; what runs each frame cannot.
                    bool can_wait = i == 2 || i >= 8;

                    if (found.ReturnType == typeof(void) || (can_wait && found.ReturnType == typeof(IEnumerator))) methods[i] = found;
                    else Debug.LogWarning($"C#: {each.Name}.{found.Name} is not run: it has to return void{(can_wait ? " or IEnumerator" : "")}");
                }
            }
        }

        private static Kind? Kind_Of(Type of)
        {
            if (of == typeof(bool)) return Kind.Toggle;
            if (of == typeof(float) || of == typeof(double)) return Kind.Number;
            if (of == typeof(int) || of == typeof(long) || of == typeof(short) || of == typeof(byte)) return Kind.Whole;
            if (of == typeof(string)) return Kind.Text;
            if (of == typeof(Vector2)) return Kind.Vec2;
            if (of == typeof(Vector3)) return Kind.Vec3;
            if (of == typeof(Color)) return Kind.Color;
            if (of == typeof(Quaternion)) return Kind.Rotation;
            if (of == typeof(GameObject) || of == typeof(Transform)) return Kind.Object;
            return null;
        }
    }
}
