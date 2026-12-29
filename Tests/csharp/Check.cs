// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.Runtime.CompilerServices;
using Genesis;

// What the tests in C# use: a failed check is an exception, which says its file and line.
public static class Check
{
    public static void That(bool condition, [CallerArgumentExpression("condition")] string said = null)
    {
        if (!condition) throw new Exception("check failed: " + said);
    }

    public static void Near(float a, float b, [CallerArgumentExpression("a")] string said = null)
    {
        if (Mathf.Abs(a - b) > 0.001f) throw new Exception($"check failed: {said} is {a}, not {b}");
    }

    public static void Near(Vector3 a, Vector3 b, [CallerArgumentExpression("a")] string said = null)
    {
        if (Vector3.Distance(a, b) > 0.002f) throw new Exception($"check failed: {said} is {a}, not {b}");
    }

    public static T Throws<T>(Action action, [CallerArgumentExpression("action")] string said = null) where T : Exception
    {
        try { action(); }
        catch (T exception) { return exception; }

        throw new Exception("check failed: nothing was thrown by " + said);
    }
}
