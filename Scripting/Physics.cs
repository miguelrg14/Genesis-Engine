// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.Runtime.InteropServices;

namespace Genesis
{
    /// <summary>A half line.</summary>
    public struct Ray
    {
        /// <summary>Where it starts.</summary>
        public Vector3 origin;
        /// <summary>Where it goes, with length 1.</summary>
        public Vector3 direction;

        /// <summary>From a point towards a direction.</summary>
        public Ray(Vector3 origin, Vector3 direction) { this.origin = origin; this.direction = direction.normalized; }

        /// <summary>The point at that distance.</summary>
        public readonly Vector3 GetPoint(float distance) => origin + direction * distance;
    }

    /// <summary>What a ray has hit.</summary>
    [StructLayout(LayoutKind.Sequential)]
    public struct RaycastHit
    {
        internal uint id;

        /// <summary>From the start of the ray.</summary>
        public float distance;
        /// <summary>Where it hits, in the world.</summary>
        public Vector3 point;
        /// <summary>Normal of the face that it goes into.</summary>
        public Vector3 normal;

        /// <summary>The object that is hit.</summary>
        public readonly GameObject gameObject => GameObject.Of(id);
        /// <summary>The same object: hit.collider.gameObject and hit.collider.name work as in Unity.</summary>
        public readonly GameObject collider => GameObject.Of(id);
        /// <summary>Its transform.</summary>
        public readonly Transform transform => GameObject.Of(id)?.transform;
        /// <summary>Its body, or null.</summary>
        public readonly Rigidbody rigidbody => GameObject.Of(id)?.GetComponent<Rigidbody>();
    }

    /// <summary>A contact between two solids.</summary>
    public sealed class Collision
    {
        internal Collision(GameObject other, Vector3 normal, float speed)
        {
            gameObject = other;
            this.normal = normal;
            this.speed = speed;
        }

        /// <summary>The other object.</summary>
        public GameObject gameObject { get; }
        /// <summary>The same as gameObject.</summary>
        public GameObject collider => gameObject;
        /// <summary>Its transform.</summary>
        public Transform transform => gameObject.transform;
        /// <summary>From the other one towards this one. Unity has it in contacts[0].normal.</summary>
        public Vector3 normal { get; }
        /// <summary>Speed of the hit; 0 if neither was moved by the physics.</summary>
        public float speed { get; }
        /// <summary>The speed along the normal: the engine does not tell the rest.</summary>
        public Vector3 relativeVelocity => normal * speed;
    }

    /// <summary>How a force counts.</summary>
    public enum ForceMode
    {
        /// <summary>A force, during a fixed step.</summary>
        Force = 0,
        /// <summary>A blow: mass by speed.</summary>
        Impulse = 1,
        /// <summary>A change of speed, whatever the mass.</summary>
        VelocityChange = 2,
        /// <summary>An acceleration, during a fixed step, whatever the mass.</summary>
        Acceleration = 5
    }

    /// <summary>
    /// Questions about the solids of the scene. Unlike Unity there are no layer masks here, and a GameObject
    /// can be given to be ignored.
    /// </summary>
    public static unsafe class Physics
    {
        /// <summary>The first solid along a ray. The direction can have any length.</summary>
        public static bool Raycast(Vector3 origin, Vector3 direction, out RaycastHit hitInfo, float maxDistance = Mathf.Infinity, GameObject ignore = null)
        {
            Guard.Check();
            RaycastHit hit = default;
            int status = Host.native.raycast(&origin, &direction, maxDistance, ignore is null ? uint.MaxValue : ignore.entity, (Hit*)&hit);

            hitInfo = hit;
            if (status == 4) return false;
            Guard.Result(status);
            return true;
        }

        /// <summary>Whether there is a solid along a ray.</summary>
        public static bool Raycast(Vector3 origin, Vector3 direction, float maxDistance = Mathf.Infinity, GameObject ignore = null) =>
            Raycast(origin, direction, out _, maxDistance, ignore);

        /// <summary>The first solid along a ray.</summary>
        public static bool Raycast(Ray ray, out RaycastHit hitInfo, float maxDistance = Mathf.Infinity, GameObject ignore = null) =>
            Raycast(ray.origin, ray.direction, out hitInfo, maxDistance, ignore);

        /// <summary>The solids that touch a sphere, written in `results`; how many there are of them. No garbage.</summary>
        public static int OverlapSphereNonAlloc(Vector3 position, float radius, GameObject[] results)
        {
            Guard.Check();
            Span<uint> found = stackalloc uint[256];
            int count, room = Math.Min(results.Length, found.Length);

            fixed (uint* into = found) Guard.Result(Host.native.overlap(&position, radius, into, room, &count));

            count = Math.Min(count, room);
            for (int i = 0; i < count; ++i) results[i] = GameObject.Of(found[i]);
            return count;
        }

        /// <summary>The objects whose solids touch a sphere. Unity gives colliders.</summary>
        public static GameObject[] OverlapSphere(Vector3 position, float radius)
        {
            Guard.Check();
            int count;
            Guard.Result(Host.native.overlap(&position, radius, null, 0, &count));

            var found = new uint[count];
            fixed (uint* into = found) Guard.Result(Host.native.overlap(&position, radius, into, found.Length, &count));
            return Array.ConvertAll(found, GameObject.Of);
        }
    }

    // The bytes of RaycastHit, as the table of C++ names them.
    internal struct Hit { }

    public sealed partial class Rigidbody
    {
        private Vector3 Speed(int what)
        {
            Guard.Check(this);
            unsafe
            {
                Vector3 value;
                Guard.Result(Host.native.get_body(entity, what, &value));
                return value;
            }
        }

        private void Speed(int what, Vector3 value)
        {
            Guard.Check(this);
            unsafe { Guard.Result(Host.native.set_body(entity, what, &value)); }
        }

        /// <summary>Units per second. What is written counts in the step of the physics of this frame.</summary>
        public Vector3 velocity { get => Speed(0); set => Speed(0, value); }

        /// <summary>The name of Unity 6 for velocity.</summary>
        public Vector3 linearVelocity { get => Speed(0); set => Speed(0, value); }

        /// <summary>Radians per second around each axis.</summary>
        public Vector3 angularVelocity { get => Speed(1); set => Speed(1, value); }

        // What ForceMode says, as a blow.
        private Vector3 Impulse(Vector3 force, ForceMode mode) => mode switch
        {
            ForceMode.Impulse => force,
            ForceMode.VelocityChange => force * mass,
            ForceMode.Acceleration => force * (mass * Time.fixedDeltaTime),
            _ => force * Time.fixedDeltaTime
        };

        /// <summary>Pushes it in the middle.</summary>
        public void AddForce(Vector3 force, ForceMode mode = ForceMode.Force)
        {
            Guard.Check(this);
            Vector3 impulse = Impulse(force, mode);
            unsafe { Guard.Result(Host.native.push(entity, &impulse, null)); }
        }

        /// <summary>Pushes it in the middle.</summary>
        public void AddForce(float x, float y, float z, ForceMode mode = ForceMode.Force) => AddForce(new Vector3(x, y, z), mode);

        /// <summary>Pushes it at a point of the world, which makes it turn.</summary>
        public void AddForceAtPosition(Vector3 force, Vector3 position, ForceMode mode = ForceMode.Force)
        {
            Guard.Check(this);
            Vector3 impulse = Impulse(force, mode);
            unsafe { Guard.Result(Host.native.push(entity, &impulse, &position)); }
        }

        /// <summary>Moves a kinematic body: the same as writing the position of its transform.</summary>
        public void MovePosition(Vector3 position) => transform.position = position;

        /// <summary>Turns a kinematic body.</summary>
        public void MoveRotation(Quaternion rotation) => transform.rotation = rotation;
    }
}
