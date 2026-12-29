// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System.Runtime.InteropServices;

namespace Genesis
{
    [StructLayout(LayoutKind.Sequential)]
    internal struct Mouse
    {
        public Vector2 position, delta, screen;
        public float wheel;
        public int menu, captured;
    }

    /// <summary>
    /// What the player does. Buttons are the actions of the input map of the project ("jump", "move"), as
    /// with the old Input of Unity; keys are told by their place on the keyboard.
    /// </summary>
    public static unsafe class Input
    {
        private static bool Action(string name, int what)
        {
            Guard.Check();
            byte[] bytes = Utf8.Of(name);
            fixed (byte* start = bytes) return Host.native.input_action(start, bytes.Length, what) != 0;
        }

        /// <summary>The action is held.</summary>
        public static bool GetButton(string actionName) => Action(actionName, 0);

        /// <summary>The action was pressed in this frame.</summary>
        public static bool GetButtonDown(string actionName) => Action(actionName, 1);

        /// <summary>The action was released in this frame.</summary>
        public static bool GetButtonUp(string actionName) => Action(actionName, 2);

        /// <summary>A direction action, such as "move": x to the right, y forwards, length 1 at most.</summary>
        public static Vector2 GetDirection(string actionName)
        {
            Guard.Check();
            byte[] bytes = Utf8.Of(actionName);
            Vector2 value;
            fixed (byte* start = bytes) Host.native.input_direction(start, bytes.Length, &value);
            return value;
        }

        /// <summary>
        /// "Horizontal" and "Vertical" read the direction "move"; "Mouse X" and "Mouse Y" the mouse; "Mouse
        /// ScrollWheel" the wheel; another name is an action, 0 or 1. There is no smoothing.
        /// </summary>
        public static float GetAxis(string axisName) => axisName switch
        {
            "Horizontal" => GetDirection("move").x,
            "Vertical" => GetDirection("move").y,
            "Mouse X" => State.delta.x * 0.1f,
            "Mouse Y" => State.delta.y * -0.1f,
            "Mouse ScrollWheel" => State.wheel * 0.1f,
            _ => Action(axisName, 0) ? 1f : 0f
        };

        /// <summary>The same as GetAxis.</summary>
        public static float GetAxisRaw(string axisName) => GetAxis(axisName);

        /// <summary>The key is held.</summary>
        public static bool GetKey(KeyCode key) { Guard.Check(); return Host.native.input_key((int)key, 0) != 0; }
        /// <summary>The key went down in this frame.</summary>
        public static bool GetKeyDown(KeyCode key) { Guard.Check(); return Host.native.input_key((int)key, 1) != 0; }
        /// <summary>The key went up in this frame.</summary>
        public static bool GetKeyUp(KeyCode key) { Guard.Check(); return Host.native.input_key((int)key, 2) != 0; }

        /// <summary>0 left, 1 right, 2 middle.</summary>
        public static bool GetMouseButton(int button) { Guard.Check(); return Host.native.input_button(button, 0) != 0; }
        /// <summary>The button went down in this frame.</summary>
        public static bool GetMouseButtonDown(int button) { Guard.Check(); return Host.native.input_button(button, 1) != 0; }
        /// <summary>The button went up in this frame.</summary>
        public static bool GetMouseButtonUp(int button) { Guard.Check(); return Host.native.input_button(button, 2) != 0; }

        internal static Mouse State
        {
            get
            {
                Guard.Check();
                Mouse mouse;
                Host.native.input_mouse(&mouse);
                return mouse;
            }
        }

        /// <summary>Pixels of the window, from its lower left corner as in Unity.</summary>
        public static Vector3 mousePosition { get { Mouse mouse = State; return new Vector3(mouse.position.x, mouse.screen.y - mouse.position.y, 0f); } }

        /// <summary>Movement of the mouse in this frame, in pixels, y upwards.</summary>
        public static Vector2 mouseDelta { get { Vector2 delta = State.delta; return new Vector2(delta.x, -delta.y); } }

        /// <summary>Steps of the wheel in this frame, in y.</summary>
        public static Vector2 mouseScrollDelta => new(0f, State.wheel);

        /// <summary>A menu of the game has the keyboard and the gamepad.</summary>
        public static bool isMenuOpen => State.menu != 0;

        /// <summary>Takes the mouse for the game: hidden and kept in the window.</summary>
        public static bool captureMouse
        {
            get => State.captured != 0;
            set { Guard.Check(); Host.native.capture_mouse(value ? 1 : 0); }
        }
    }

    /// <summary>The cursor, as in Unity.</summary>
    public static class Cursor
    {
        /// <summary>Locked takes the mouse for the game.</summary>
        public static CursorLockMode lockState
        {
            get => Input.captureMouse ? CursorLockMode.Locked : CursorLockMode.None;
            set => Input.captureMouse = value == CursorLockMode.Locked;
        }
    }

    /// <summary>What the cursor can do.</summary>
    public enum CursorLockMode
    {
        /// <summary>Free.</summary>
        None,
        /// <summary>Taken by the game.</summary>
        Locked,
        /// <summary>The engine does not keep a visible cursor inside: the same as None.</summary>
        Confined
    }

    /// <summary>The window.</summary>
    public static class Screen
    {
        /// <summary>Width in pixels.</summary>
        public static int width => (int)Input.State.screen.x;
        /// <summary>Height in pixels.</summary>
        public static int height => (int)Input.State.screen.y;
    }
}
