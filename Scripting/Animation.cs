// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

namespace Genesis
{
    // The object can be the one with the Animator or one above it.
    public sealed unsafe partial class Animator
    {
        private void Write(string name, float value, bool trigger)
        {
            Guard.Check(this);
            byte[] bytes = Utf8.Of(name);
            fixed (byte* start = bytes) Guard.Result(Host.native.anim_set(entity, start, bytes.Length, value, trigger ? 1 : 0));
        }

        /// <summary>Writes a number of the graph.</summary>
        public void SetFloat(string name, float value) => Write(name, value, false);
        /// <summary>Writes a whole number of the graph.</summary>
        public void SetInteger(string name, int value) => Write(name, value, false);
        /// <summary>Writes a toggle of the graph.</summary>
        public void SetBool(string name, bool value) => Write(name, value ? 1f : 0f, false);
        /// <summary>Fires a trigger of the graph.</summary>
        public void SetTrigger(string name) => Write(name, 1f, true);

        /// <summary>Reads a number of the graph.</summary>
        public float GetFloat(string name)
        {
            Guard.Check(this);
            byte[] bytes = Utf8.Of(name);
            float value;
            fixed (byte* start = bytes) Guard.Result(Host.native.anim_get(entity, start, bytes.Length, &value));
            return value;
        }

        /// <summary>Reads a whole number of the graph.</summary>
        public int GetInteger(string name) => (int)GetFloat(name);
        /// <summary>Reads a toggle of the graph.</summary>
        public bool GetBool(string name) => GetFloat(name) != 0f;

        /// <summary>Goes to a state, or without a graph to a clip, in `fade` seconds.</summary>
        public void Play(string stateName, float fade = -1f)
        {
            Guard.Check(this);
            byte[] bytes = Utf8.Of(stateName);
            fixed (byte* start = bytes) Guard.Result(Host.native.anim_play(entity, start, bytes.Length, fade));
        }

        /// <summary>The same as Play, with the seconds of the change.</summary>
        public void CrossFade(string stateName, float fadeSeconds) => Play(stateName, fadeSeconds);

        /// <summary>The state of a layer, the first one without a name. Unity has GetCurrentAnimatorStateInfo.</summary>
        public string GetState(string layer = null)
        {
            Guard.Check(this);
            byte[] bytes = Utf8.Of(layer);
            Value value = default;
            fixed (byte* start = bytes) Guard.Result(Host.native.anim_state(entity, start, bytes.Length, &value));
            return value.Text();
        }
    }
}
