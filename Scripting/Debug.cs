// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.IO;
using System.Text;

namespace Genesis
{
    /// <summary>Messages of the console of the engine. Console.WriteLine goes there too.</summary>
    public static unsafe class Debug
    {
        /// <summary>A message.</summary>
        public static void Log(object message) => Write(0, message);

        /// <summary>A message about an object.</summary>
        public static void Log(object message, EngineObject context) => Write(0, message);
        /// <summary>A warning about an object.</summary>
        public static void LogWarning(object message, EngineObject context) => Write(1, message);
        /// <summary>An error about an object.</summary>
        public static void LogError(object message, EngineObject context) => Write(2, message);

        /// <summary>A warning, in yellow.</summary>
        public static void LogWarning(object message) => Write(1, message);

        /// <summary>An error, in red.</summary>
        public static void LogError(object message) => Write(2, message);

        /// <summary>An error if the condition is false.</summary>
        public static void Assert(bool condition, object message = null)
        {
            if (!condition) Write(2, message ?? "Assertion failed");
        }

        // From any thread, as in Unity: the log of the engine takes it.
        internal static void Write(int level, object message)
        {
            byte[] bytes = Encoding.UTF8.GetBytes(Convert.ToString(message, System.Globalization.CultureInfo.InvariantCulture) ?? "Null");
            fixed (byte* start = bytes) Host.native.log(level, start, bytes.Length);
        }

        // Console.Write: a line at a time.
        internal sealed class Writer : TextWriter
        {
            private readonly StringBuilder line = new();

            public override Encoding Encoding => Encoding.UTF8;

            public override void Write(char value)
            {
                if (value == '\n') { Log(line.ToString()); line.Clear(); }
                else if (value != '\r') line.Append(value);
            }
        }
    }
}
