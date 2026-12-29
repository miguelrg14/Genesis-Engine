// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.Collections;
using System.Collections.Generic;
using System.Reflection;

namespace Genesis
{
    /// <summary>
    /// A script: the MonoBehaviour of the engine. The class has to be called like its file. Methods are found by
    /// name, public or not: Awake, OnEnable, Start, FixedUpdate, Update, LateUpdate, OnDisable, OnDestroy,
    /// OnTriggerEnter, OnTriggerExit (GameObject), OnCollisionEnter (Collision), OnClick, OnChanged (float) and
    /// OnAnimationEvent (string). Start and the ones below it can return IEnumerator.
    /// </summary>
    public abstract class Behaviour : Component
    {
        internal int handle;                                        // in C++; 0 once it has been released
        internal readonly List<Coroutine> coroutines = new();
        internal readonly List<Invocation> invocations = new();

        // Scripts are told apart by the object itself: there can be two of a class on one object.
        internal override bool is_same(EngineObject other) => ReferenceEquals(this, other);

        /// <summary>Writes a message in the console.</summary>
        public static void print(object message) => Debug.Log(message);

        /// <summary>Runs a method that can stop with yield return. It goes on while this script exists.</summary>
        public Coroutine StartCoroutine(IEnumerator routine)
        {
            Guard.Check();
            var coroutine = new Coroutine(routine);
            coroutine.Run();                                        // until it first waits, as in Unity
            if (!coroutine.done) coroutines.Add(coroutine);
            return coroutine;
        }

        /// <summary>Stops one that StartCoroutine gave.</summary>
        public void StopCoroutine(Coroutine coroutine)
        {
            if (coroutine != null) coroutine.done = true;
        }

        /// <summary>Stops the one that was started with this same object.</summary>
        public void StopCoroutine(IEnumerator routine)
        {
            foreach (Coroutine each in coroutines) if (each.root == routine) each.done = true;
        }

        /// <summary>Stops all the coroutines of this script.</summary>
        public void StopAllCoroutines()
        {
            foreach (Coroutine each in coroutines) each.done = true;
        }

        /// <summary>Calls a method of this script, without parameters, in some seconds.</summary>
        public void Invoke(string methodName, float time) => Add(methodName, time, 0f);

        /// <summary>Calls a method in `time` seconds and then every `repeatRate` seconds.</summary>
        public void InvokeRepeating(string methodName, float time, float repeatRate) => Add(methodName, time, Mathf.Max(repeatRate, 0.0001f));

        /// <summary>Forgets what Invoke and InvokeRepeating have pending.</summary>
        public void CancelInvoke() => invocations.ForEach(each => each.done = true);

        /// <summary>Forgets what is pending of one method.</summary>
        public void CancelInvoke(string methodName) => invocations.ForEach(each => each.done |= each.name == methodName);

        /// <summary>True if something is pending with Invoke.</summary>
        public bool IsInvoking() => invocations.Exists(each => !each.done);

        /// <summary>True if that method is pending with Invoke.</summary>
        public bool IsInvoking(string methodName) => invocations.Exists(each => !each.done && each.name == methodName);

        private void Add(string name, float time, float period)
        {
            Guard.Check();

            MethodInfo method = null;

            for (Type type = GetType(); method == null && type != typeof(Behaviour); type = type.BaseType)
                method = type.GetMethod(name, BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly, Type.EmptyTypes);

            if (method == null) throw new ArgumentException($"{GetType().Name} has no method {name} () without parameters.");

            Action call = method.ReturnType == typeof(IEnumerator)
                ? () => StartCoroutine((IEnumerator)method.Invoke(this, null))
                : (Action)Delegate.CreateDelegate(typeof(Action), this, method);

            invocations.Add(new Invocation { name = name, call = call, left = time, period = period });
        }
    }

    /// <summary>The same as Behaviour, with the name of Unity.</summary>
    public abstract class MonoBehaviour : Behaviour { }

    /// <summary>Shows a private field in the inspector and saves it.</summary>
    [AttributeUsage(AttributeTargets.Field)]
    public sealed class SerializeField : Attribute { }
}
