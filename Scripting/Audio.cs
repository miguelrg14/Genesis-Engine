// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;

namespace Genesis
{
    /// <summary>Sounds that are played once.</summary>
    public static unsafe class Audio
    {
        private static void Send(AudioClip clip, Vector3* at, float volume, float pitch)
        {
            Guard.Check();
            if (clip is null) throw new ArgumentNullException(nameof(clip), "There is no sound.");

            byte[] bytes = Utf8.Of(clip.path);
            fixed (byte* start = bytes) Guard.Result(Host.native.play_sound(start, bytes.Length, at, volume, pitch));
        }

        /// <summary>The same in both ears.</summary>
        public static void Play(AudioClip clip, float volume = 1f, float pitch = 1f) => Send(clip, null, volume, pitch);

        /// <summary>Heard from a point of the world.</summary>
        public static void PlayAt(AudioClip clip, Vector3 position, float volume = 1f, float pitch = 1f) => Send(clip, &position, volume, pitch);

        /// <summary>Of everything that sounds, from 0 to 1.</summary>
        public static float volume
        {
            get { Guard.Check(); float value = -1f; Host.native.sound_volume(&value); return Mathf.Max(value, 0f); }
            set { Guard.Check(); float wanted = Mathf.Clamp01(value); Host.native.sound_volume(&wanted); }
        }
    }

    public sealed partial class AudioSource
    {
        /// <summary>Plays a sound at a point of the world.</summary>
        public static void PlayClipAtPoint(AudioClip clip, Vector3 position, float volume = 1f) => Audio.PlayAt(clip, position, volume);

        /// <summary>Plays a sound once, with the volume, pitch and place of this source.</summary>
        public void PlayOneShot(AudioClip sound, float volumeScale = 1f)
        {
            if (inWorld) Audio.PlayAt(sound, transform.position, volume * volumeScale, pitch);
            else Audio.Play(sound, volume * volumeScale, pitch);
        }

        /// <summary>Plays its clip once. There is no Stop or loop.</summary>
        public void Play() => PlayOneShot(clip);
    }
}
