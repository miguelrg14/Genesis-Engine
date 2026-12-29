// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;

namespace Genesis
{
    /// <summary>A file of the assets, by its path: AudioClip clip = "sounds/knock.wav";</summary>
    public abstract class Asset
    {
        /// <summary>Inside the assets, or the name of a material.</summary>
        public string path { get; }

        private protected Asset(string path) { this.path = path ?? throw new ArgumentNullException(nameof(path)); }

        /// <inheritdoc/>
        public override bool Equals(object other) => other is Asset asset && asset.GetType() == GetType() && asset.path == path;
        /// <inheritdoc/>
        public override int GetHashCode() => path.GetHashCode();
        /// <inheritdoc/>
        public override string ToString() => path;
    }

    /// <summary>A sound.</summary>
    public sealed class AudioClip : Asset
    {
        private AudioClip(string path) : base(path) { }
        /// <summary>From its path; null if it is empty.</summary>
        public static implicit operator AudioClip(string path) => string.IsNullOrEmpty(path) ? null : new AudioClip(path);
    }

    /// <summary>A prefab, for Instantiate.</summary>
    public sealed class Prefab : Asset
    {
        private Prefab(string path) : base(path) { }
        /// <summary>From its path; null if it is empty.</summary>
        public static implicit operator Prefab(string path) => string.IsNullOrEmpty(path) ? null : new Prefab(path);
    }

    /// <summary>A picture.</summary>
    public sealed class Texture : Asset
    {
        private Texture(string path) : base(path) { }
        /// <summary>From its path; null if it is empty.</summary>
        public static implicit operator Texture(string path) => string.IsNullOrEmpty(path) ? null : new Texture(path);
    }

    /// <summary>A material of the library, by its name.</summary>
    public sealed class Material : Asset
    {
        private Material(string path) : base(path) { }
        /// <summary>From its name; null if it is empty.</summary>
        public static implicit operator Material(string path) => string.IsNullOrEmpty(path) ? null : new Material(path);
    }

    /// <summary>A mesh: a file or "cube", "sphere", "plane".</summary>
    public sealed class Mesh : Asset
    {
        private Mesh(string path) : base(path) { }
        /// <summary>From its path; null if it is empty.</summary>
        public static implicit operator Mesh(string path) => string.IsNullOrEmpty(path) ? null : new Mesh(path);
    }

    /// <summary>A glTF file with a skeleton and clips.</summary>
    public sealed class Model : Asset
    {
        private Model(string path) : base(path) { }
        /// <summary>From its path; null if it is empty.</summary>
        public static implicit operator Model(string path) => string.IsNullOrEmpty(path) ? null : new Model(path);
    }

    /// <summary>A shader, by its name.</summary>
    public sealed class Shader : Asset
    {
        private Shader(string path) : base(path) { }
        /// <summary>From its name; null if it is empty.</summary>
        public static implicit operator Shader(string path) => string.IsNullOrEmpty(path) ? null : new Shader(path);
    }

    /// <summary>A TrueType font.</summary>
    public sealed class Font : Asset
    {
        private Font(string path) : base(path) { }
        /// <summary>From its path; null if it is empty.</summary>
        public static implicit operator Font(string path) => string.IsNullOrEmpty(path) ? null : new Font(path);
    }

    /// <summary>An animation graph.</summary>
    public sealed class AnimationGraph : Asset
    {
        private AnimationGraph(string path) : base(path) { }
        /// <summary>From its path; null if it is empty.</summary>
        public static implicit operator AnimationGraph(string path) => string.IsNullOrEmpty(path) ? null : new AnimationGraph(path);
    }
}
