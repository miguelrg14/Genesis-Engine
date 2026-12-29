// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.Collections;
using System.Collections.Generic;

namespace Genesis
{
    /// <summary>What a coroutine can wait for with yield return.</summary>
    public abstract class YieldInstruction { }

    /// <summary>yield return new WaitForSeconds(2f): seconds of game.</summary>
    public sealed class WaitForSeconds : YieldInstruction
    {
        internal readonly float seconds;

        /// <summary>With the seconds to wait.</summary>
        public WaitForSeconds(float seconds) { this.seconds = seconds; }
    }

    /// <summary>Waits for the next FixedUpdate.</summary>
    public sealed class WaitForFixedUpdate : YieldInstruction { }

    /// <summary>The engine has no end of frame for scripts: it waits for the next frame.</summary>
    public sealed class WaitForEndOfFrame : YieldInstruction { }

    /// <summary>Waits until the condition is true. It is asked once a frame.</summary>
    public sealed class WaitUntil : YieldInstruction
    {
        internal readonly Func<bool> condition;

        /// <summary>With the condition.</summary>
        public WaitUntil(Func<bool> predicate) { condition = predicate; }
    }

    /// <summary>Waits while the condition is true.</summary>
    public sealed class WaitWhile : YieldInstruction
    {
        internal readonly Func<bool> condition;

        /// <summary>With the condition.</summary>
        public WaitWhile(Func<bool> predicate) { condition = predicate; }
    }

    /// <summary>A coroutine that is running: StopCoroutine takes it, and another can wait for it.</summary>
    public sealed class Coroutine : YieldInstruction
    {
        internal readonly IEnumerator root;
        internal bool done;

        private readonly Stack<IEnumerator> stack = new();
        private object waiting;
        private float left;
        private int born;

        internal Coroutine(IEnumerator routine)
        {
            root = routine ?? throw new ArgumentNullException(nameof(routine));
            born = Time.frameCount;
            stack.Push(routine);
        }

        // Each frame, or each fixed step: goes on if what it waited for has happened.
        internal void Step(bool fixedStep)
        {
            if (done) return;

            if (fixedStep) { if (waiting is WaitForFixedUpdate) Run(); return; }

            if (born == Time.frameCount) return;                    // what starts in this frame goes on in the next

            switch (waiting)
            {
                case WaitForSeconds: if ((left -= Time.deltaTime) > 1e-5f) return; break;
                case WaitForFixedUpdate: return;
                case WaitUntil until: if (!until.condition()) return; break;
                case WaitWhile during: if (during.condition()) return; break;
                case Coroutine other: if (!other.done) return; break;
            }

            Run();
        }

        internal void Run()
        {
            try
            {
                while (!done)
                {
                    IEnumerator top = stack.Peek();

                    if (!top.MoveNext())
                    {
                        stack.Pop();
                        if (stack.Count == 0) done = true;
                        continue;                                   // the one that waited for it goes on at once
                    }

                    waiting = top.Current;

                    if (waiting is IEnumerator inner) { stack.Push(inner); continue; }
                    if (waiting is WaitForSeconds wait) left = wait.seconds;
                    return;
                }
            }
            catch
            {
                done = true;
                throw;
            }
        }
    }

    // What Invoke and InvokeRepeating keep.
    internal sealed class Invocation
    {
        internal string name;
        internal Action call;
        internal float left, period;
        internal bool done;
    }

    // What runs after Update and after FixedUpdate.
    internal static class Schedule
    {
        internal static void Run(Behaviour behaviour, bool fixedStep)
        {
            List<Coroutine> coroutines = behaviour.coroutines;

            if (coroutines.Count > 0)
            {
                for (int i = 0, count = coroutines.Count; i < count && i < coroutines.Count; ++i) coroutines[i].Step(fixedStep);
                coroutines.RemoveAll(Done);
            }

            List<Invocation> invocations = behaviour.invocations;

            if (!fixedStep && invocations.Count > 0)
            {
                for (int i = 0, count = invocations.Count; i < count && i < invocations.Count; ++i)
                {
                    Invocation each = invocations[i];
                    if (each.done || (each.left -= Time.deltaTime) > 1e-5f) continue;

                    if (each.period > 0f) each.left += each.period;
                    else each.done = true;

                    each.call();
                }

                invocations.RemoveAll(Ended);
            }
        }

        private static readonly Predicate<Coroutine> Done = each => each.done;
        private static readonly Predicate<Invocation> Ended = each => each.done;
    }

    // Where what follows an await comes back: the main thread, once a frame.
    internal sealed class Main_Context : System.Threading.SynchronizationContext
    {
        private readonly System.Collections.Concurrent.ConcurrentQueue<(System.Threading.SendOrPostCallback, object)> pending = new();

        public override void Post(System.Threading.SendOrPostCallback work, object state) => pending.Enqueue((work, state));

        public override System.Threading.SynchronizationContext CreateCopy() => this;

        internal void Pump(Action<Exception> report)
        {
            // Only what was there: what one posts now waits for the next frame.
            for (int count = pending.Count; count > 0 && pending.TryDequeue(out var next); --count)
            {
                try { next.Item1(next.Item2); }
                catch (Exception exception) { report(exception); }
            }
        }
    }
}
