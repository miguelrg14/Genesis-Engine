// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.Text;

namespace Genesis
{
    /// <summary>What is thrown when an object that was destroyed is used.</summary>
    public class MissingReferenceException : Exception
    {
        /// <summary>With the reason.</summary>
        public MissingReferenceException(string message) : base(message) { }
    }

    // Every way into the engine goes through here.
    internal static unsafe class Guard
    {
        internal static int main;

        private const string Gone = "The object has been destroyed and a script still uses it.";

        internal static void Check()
        {
            if (Environment.CurrentManagedThreadId != main)
                throw new InvalidOperationException("The engine can only be used from the main thread, not from a Task or a Thread.");
        }

        internal static void Check(EngineObject used)
        {
            if (!used.isAlive) throw new MissingReferenceException(Gone);
        }

        // What a function of the table answered.
        internal static void Result(int status)
        {
            if (status == 0) return;
            if (status == 1) throw new MissingReferenceException(Gone);
            if (status == 2) throw new MissingReferenceException("The object does not have that component.");

            Value value = default;
            Host.native.get_error(&value);
            throw new InvalidOperationException(value.Text());
        }

        internal static void Send(delegate* unmanaged[Cdecl]<byte*, int, void> to, string text)
        {
            byte[] bytes = Encoding.UTF8.GetBytes(text);
            fixed (byte* start = bytes) to(start, bytes.Length);
        }
    }
}
