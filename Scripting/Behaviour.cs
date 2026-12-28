// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;

namespace Genesis
{
    /// <summary>
    /// A script: the MonoBehaviour of the engine. The class has to be called like its file. Methods are found by
    /// name, public or not: Awake, OnEnable, Start, Update, LateUpdate, OnDisable and OnDestroy.
    /// </summary>
    public abstract class Behaviour : Component
    {
        /// <summary>Writes a message in the console.</summary>
        public static void print(object message) => Debug.Log(message);
    }

    /// <summary>Shows a private field in the inspector and saves it.</summary>
    [AttributeUsage(AttributeTargets.Field)]
    public sealed class SerializeField : Attribute { }
}
